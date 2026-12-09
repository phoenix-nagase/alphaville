/* The radio's messages and the banners (MISSION ACCOMPLISHED and the
   like) are the screen's, not the aircraft's: while the look turns the
   view (19078.c), the rest of the HUD's middle moves with the aircraft's
   nose, and these stay where the game puts them on the screen (1CEC8.c,
   alphaville_hud_keep). */
REPLACES(hud_msg_draw_box)
REPLACES(hud_banner_draw)
REPLACES(hud_update_readouts)

extern int alphaville_cam_turned;
void alphaville_hud_keep(const void *packet); /* 1CEC8.c */

/* This frame's packets of the messages and banners kept, for --log
   camera (src/game/develop/dat00/flt_main.c); 1CEC8.c starts it at 0. */
int alphaville_msg_kept;

/* Every packet linked into hud_ot since its head was first, kept. */
static void msg_keep(void *first)
{
    void *q;
    int n = 0;

    for (q = nextPrim(hud_ot); q != first && n < 0x400; q = nextPrim(q), n++)
    {
        alphaville_hud_keep(q);
        alphaville_msg_kept++;
    }
}

void hud_msg_draw_box(int a0, int a1, unsigned short a2, int a3)
{
    void *first = nextPrim(hud_ot);

    BELLISSIMA(hud_msg_draw_box)(a0, a1, a2, a3);
    if (alphaville_cam_turned)
        msg_keep(first);
}

int hud_banner_draw(void)
{
    void *first = nextPrim(hud_ot);
    int r = BELLISSIMA(hud_banner_draw)();

    if (alphaville_cam_turned)
        msg_keep(first);
    return r;
}

/* --- The readouts between the game's frames (flt_main.c) ----------------

   hud_update_readouts works out, from the pose the HUD is given (the
   camera's or the player's place and angles), what the game reads (the
   height above the ground, for its warning) and what is only drawn: the
   heading, the pitch and the roll the ladder and the tapes show, the
   altitude's readout, the radar's turn. For an update's frame it runs with
   the newest poses; those only drawn are then worked out again from the
   frame's, as the game does, and the newest put back once the HUD is
   drawn (alphaville_hud_readouts_back, from hud_frame). */

int alphaville_poses_hud_newest(void); /* flt_main.c */
void alphaville_poses_frame(int on);

static int readouts_kept;
static int readouts[6];
/* The heading, pitch and roll the frame's HUD drew (a development build
   logs them). */
int alphaville_hud_angles[3];

void hud_update_readouts(int *arg)
{
    int *p = arg, *q = arg + 4;

    BELLISSIMA(hud_update_readouts)(arg);
    alphaville_hud_angles[0] = hud_data->f18;
    alphaville_hud_angles[1] = hud_data->f1C;
    alphaville_hud_angles[2] = hud_data->f20;
    if (!alphaville_poses_hud_newest())
        return;
    readouts[0] = hud_data->f18;
    readouts[1] = hud_data->f1C;
    readouts[2] = hud_data->f20;
    readouts[3] = hud_data->alt_readout;
    readouts[4] = hud_map_angle;
    readouts_kept = 1;
    alphaville_poses_frame(1);
    if (hud_flags >= 0)
        hud_data->alt_readout = (-p[1] >> 11) * 100;
    else
        hud_data->alt_readout = (-p[1] >> 9) * 3281 / 40;
    if (hud_data->alt_readout < 0)
        hud_data->alt_readout = 0;
    hud_data->f18 = q[1];
    hud_data->f1C = q[0];
    hud_data->f20 = q[2];
    hud_map_angle = q[1];
    alphaville_hud_angles[0] = hud_data->f18;
    alphaville_hud_angles[1] = hud_data->f1C;
    alphaville_hud_angles[2] = hud_data->f20;
    alphaville_poses_frame(0);
}

void alphaville_hud_readouts_back(void)
{
    if (!readouts_kept)
        return;
    readouts_kept = 0;
    hud_data->f18 = readouts[0];
    hud_data->f1C = readouts[1];
    hud_data->f20 = readouts[2];
    hud_data->alt_readout = readouts[3];
    hud_map_angle = readouts[4];
}
