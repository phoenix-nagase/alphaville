/* The movie player's loop on the port's own reader and screen.

   Why: Bellissima's mov_play is the SDK's movie sample: the drive streams
   the file into a ring buffer through the St calls and interrupts, plays
   the XA sound itself, and the MDEC decodes each frame in 24-bit slices
   that a callback uploads to a part of video memory the display is then
   pointed at in 24-bit mode. None of those exists on a host as such: there
   is no drive, PsyCross's decoder is done when asked, and its window shows
   what is drawn, not video memory.

   This one reads the movie from the image (../../movie.h), which queues
   its sound, and keeps the drive's clock: 150 sectors a second, five every
   two vertical blanks, so a frame is shown when the drive would have
   delivered it (30 a second here). A frame is decoded at once (DecDCTvlc,
   DecDCTin, DecDCTout: PsyCross's software MDEC), loaded
   into video memory where the movie's frames went, and drawn from there
   as a texture, centred as the original centred it.

   The same for the player: what ends the movie (its last frame, the
   watchdog's time limit in mov_watchdog_cb, the buttons of `mask`), the
   screen offset, and mov_frame_no for the watchdog. The pictures have 15
   bits of colour, dithered, for now, where the console showed 24.

   main is Bellissima's in the port's words, with nothing changed in what
   it does but the file's length handed over in sectors.

   sys_init_files reads the word at 0x80016800, which points to the
   programs' EXEC records in the file table the boot program read. It is a
   word: on a 64-bit host the low 32 bits of the address, which
   Bellissima's reads as a whole pointer. The address is found from them
   here (alphaville_ptr32, memory.h); on a 32-bit host they are the
   address. */
REPLACES(mov_play)
REPLACES(main)
REPLACES(sys_init_files)

/* The unit's headers declared Bellissima's, under their other names. */
void mov_play(intptr_t a, unsigned int end, short mask);

/* The movie file's sectors, from main. */
static int mov_port_sectors;

/* The frame in video memory: where the movie's 24-bit frames were (x 512
   on), which main keeps clear of what it saved. */
#define MOV_VRAM_X 512
#define MOV_VRAM_Y 0
#define MOV_MAX_W 320
#define MOV_MAX_H 240

/* Drawn by PsyCross from the port's data (its primitives' tags hold
   addresses near the executable's own): not on the stack. */
static POLY_FT4 mov_port_quads[2];
static OT_TAG mov_port_ot[2];
static unsigned char mov_port_slice[16 * MOV_MAX_H * 3];
static unsigned short mov_port_image[MOV_MAX_W * MOV_MAX_H];

/* Decodes a frame into video memory; its size in *w and *h. The decoder
   gives 24 bits a pixel, as the console showed; video memory here is drawn
   from at 15, so the rest is spread over the neighbouring pixels (ordered
   dither) instead of dropped. */
static void mov_port_decode(AlphavilleMovieFrame *frame, int *w, int *h)
{
    static const unsigned char dither[4][4] = {
        { 0, 4, 1, 5 }, { 6, 2, 7, 3 }, { 1, 5, 0, 4 }, { 7, 3, 6, 2 }
    };
    RECT rect;
    int rows, x, y, i, c;

    *w = frame->width > MOV_MAX_W ? MOV_MAX_W : frame->width;
    *h = frame->height > MOV_MAX_H ? MOV_MAX_H : frame->height;
    /* The decoder's blocks are 16 by 16, a column of them a slice. */
    rows = (*h + 15) & ~15;
    if (rows > MOV_MAX_H)
        rows = MOV_MAX_H;

    DecDCTvlc((u_int *)frame->bitstream, (u_int *)mov_vlcbuf0);
    DecDCTin((u_int *)mov_vlcbuf0, 1);
    for (x = 0; x < *w; x += 16) {
        DecDCTout((u_int *)mov_port_slice, 16 * rows * 3 / 4);
        for (y = 0; y < *h; y++) {
            for (i = 0; i < 16 && x + i < *w; i++) {
                const unsigned char *rgb = &mov_port_slice[(y * 16 + i) * 3];
                /* The top bit set: black is not the transparent colour. */
                unsigned int pixel = 0x8000;

                for (c = 0; c < 3; c++) {
                    unsigned int v = rgb[c] + dither[y & 3][(x + i) & 3];

                    pixel |= ((v > 255 ? 255 : v) >> 3) << (c * 5);
                }
                mov_port_image[y * *w + x + i] = (unsigned short)pixel;
            }
        }
    }

    rect.x = MOV_VRAM_X;
    rect.y = MOV_VRAM_Y;
    rect.w = *w;
    rect.h = *h;
    LoadImage(&rect, (u_long *)mov_port_image);
}

/* Draws the frame in video memory, centred in 320 by 240 on black, and
   shows it. Texture coordinates are bytes, so it is two halves, each from
   a texture page of its own. */
static void mov_port_show(int w, int h)
{
    DRAWENV draw;
    DISPENV disp;
    int x0 = (320 - w) / 2;
    int y0 = (240 - h) / 2;
    int half = (w / 2 + 63) & ~63;
    int i;

    if (half > w)
        half = w;

    SetDefDrawEnv(&draw, 0, 0, 320, 240);
    draw.isbg = 1;
    setRGB0(&draw, 0, 0, 0);
    SetDefDispEnv(&disp, 0, 0, 320, 240);
    disp.screen.x = mov_screen_x;
    disp.screen.y = mov_screen_y;
    disp.screen.w = 0x100;
    disp.screen.h = 0xF0;

    ClearOTagR((u_long *)mov_port_ot, 2);
    for (i = 0; i < 2; i++) {
        POLY_FT4 *p = &mov_port_quads[i];
        int x = i == 0 ? 0 : half;
        int width = i == 0 ? half : w - half;

        if (width <= 0)
            continue;
        setPolyFT4(p);
        setShadeTex(p, 1);
        setXYWH(p, x0 + x, y0, width, h);
        /* The second page starts where the first half ends: half is a
           multiple of 64, as a page's place must be. */
        setUVWH(p, 0, MOV_VRAM_Y, width, h);
        p->tpage = getTPage(2, 0, MOV_VRAM_X + x, 0);
        AddPrim(mov_port_ot, p);
    }

    PutDrawEnv(&draw);
    DrawOTag((u_long *)&mov_port_ot[1]);
    DrawSync(0);
    PutDispEnv(&disp);
    SetDispMask(1);
}

/* Plays the movie at disc position a until its frame `end`, the watchdog
   (mov_end) or a press of all of mask's buttons ends it. */
void mov_play(intptr_t a, unsigned int end, short mask)
{
    AlphavilleMovieFrame frame;
    int start = VSync(-1);
    int w = 0, h = 0;

    mov_end_frame = end;
    mov_end = 0;
    alphaville_movie_open(CdPosToInt((CdlLOC *)a), mov_port_sectors);

    for (;;) {
        /* Where the drive would be: 150 sectors a second. */
        int upto = (VSync(-1) - start) * 5 / 2;
        int got = 0;

        /* Every frame due by now; a late player shows the last only. */
        while (alphaville_movie_read(upto, &frame)) {
            got = 1;
            mov_frame_no = frame.number;
            if ((unsigned int)frame.number >= mov_end_frame)
                mov_end = 1;
        }
        if (alphaville_movie_ended())
            mov_end = 1;
        if (got)
            mov_port_decode(&frame, &w, &h);

        if (mov_end == 1) {
            break;
        }
        if ((pad_buttons[0] & mask) == mask && (pad_buttons_new[0] & mask)) {
            break;
        }
        VSync(0);
        pad_decode_all();
        if (w > 0)
            mov_port_show(w, h);
    }

    alphaville_movie_close();
}

/* The movie player: plays movie file 0x40 + the game's ending number (0 is
   the intro), which a press of Start ends (any main button for the two
   ending movies not seen before), then runs the program whose EXEC record
   the game left. As Bellissima's main. */
void main(void)
{
    static const int ids[4] = { 0x40, 0x41, 0x42, 0x43 };
    unsigned int mode = (unsigned int)mov_game_data->ending;
    int mask = 8;
    FileEnt *file;
    DISPENV env;
    short vol;
    int len;

    if (mode >= 4)
        mode = 0;
    mov_screen_x = mov_game_data->sys.scr_x;
    mov_screen_y = mov_game_data->sys.scr_y;
    if (mode - 2 < 2 && !(mov_game_data->flags & 0x400))
        mask = 0x2F80;

    mov_vblanks = 0;
    mov_frame_no = 0;
    sys_init_hw();

    /* The movies after the intro are never quieter than this. */
    vol = (short)mov_game_data->sys.cd_volume;
    if (mode != 0 && vol < 0x4FFF)
        vol = 0x4FFF;
    snd_cd_setup(mov_game_data->sys.opt_mono, vol);
    mov_vram_save(0);

    /* The watchdog ends the movie when its time is up: the file's sectors
       at 150 a second, in vertical blanks; and when the frames stop coming
       (not looked for in the first and the last ten seconds). */
    file = (FileEnt *)filetab_entry(1, ids[mode]);
    len = file->len;
    mov_port_sectors = len;
    mov_vblank_limit = len * 6 / 15;
    mov_stall_from = mov_vblank_limit - 600;
    if (mov_stall_from < 600)
        mov_stall_from = 600;
    mov_vblank_limit = mov_vblank_limit - 6;
    VSyncCallback((void (*)(void))mov_watchdog_cb);

    mov_play((intptr_t)((int *)file + 1), len / 5, mask);

    snd_mute();
    SetDefDispEnv(&env, 0, 0, 0x140, 0x1E0);
    env.screen.w = 0x100;
    env.screen.h = 0xF0;
    env.isinter = 1;
    env.isrgb24 = 0;
    env.screen.x = mov_screen_x;
    env.screen.y = mov_screen_y;
    VSync(0);
    PutDispEnv(&env);
    mov_vram_save(1);
    sys_shutdown();
    sys_exec->s_addr = 0x801FFFF0;
    sys_exec->s_size = 0;
    FlushCache();
    EnterCriticalSection();
    Exec(sys_exec, 1, 0);
}

void sys_init_files(void)
{
    struct EXEC *p;

    filetab_set((void *)FIXED_RAM(0x80016804));
    cdld_init();

    p = (struct EXEC *)alphaville_ptr32(*(unsigned int *)FIXED_RAM(0x80016800));
    sys_exec = p;
    p[2] = p[0];
    sys_exec = sys_exec + 2;
}
