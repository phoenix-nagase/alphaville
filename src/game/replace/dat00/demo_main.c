/* The title's demo at the display's rate (framerate=interpolation,
   docs/refresh-rate.md): demo_frame is the demo's counterpart of the
   flight's flt_frame, demo_draw of its flt_draw, and the port draws frames
   between its updates as it does the flight's (flt_main.c,
   alphaville_demo_frames and alphaville_poses_draw), with the camera, the
   player and the other things placed between the recording's frames.

   A frame between is the demo's frame with its update left out, as when
   paused (sys_paused, which demo_frame heeds), and with what its drawing
   changes that the demo reads put back: the BIOS's random numbers, the
   storms' timers (sky_draw counts them in frames drawn) and the count of
   the buttons pressed towards the flight's credits (demo_input_seq, which
   demo_draw steps from the buttons pressed this update). */
REPLACES(demo_frame)
REPLACES(demo_draw)

void alphaville_demo_frames(void (*frame)(void), void (*between)(void)); /* flt_main.c */
void alphaville_poses_draw(void (*draw)(void));                          /* flt_main.c */

extern int sky_flash_timer, sky_thunder_timer; /* flt_main.c */

static void demo_between(void)
{
    int paused = sys_paused;
    unsigned int seed = psx_rand_seed();
    int flash = sky_flash_timer, thunder = sky_thunder_timer;
    int seq = demo_input_seq;

    if (paused == 0)
        sys_paused = 2;
    BELLISSIMA(demo_frame)();
    sys_paused = paused;
    psx_srand(seed);
    sky_flash_timer = flash;
    sky_thunder_timer = thunder;
    demo_input_seq = seq;
}

void demo_frame(void)
{
    alphaville_demo_frames(BELLISSIMA(demo_frame), demo_between);
}

void demo_draw(void)
{
    alphaville_poses_draw(BELLISSIMA(demo_draw));
}
