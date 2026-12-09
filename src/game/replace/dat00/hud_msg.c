/* The radio's messages and the banners (MISSION ACCOMPLISHED and the
   like) are the screen's, not the aircraft's: while the look turns the
   view (19078.c), the rest of the HUD's middle moves with the aircraft's
   nose, and these stay where the game puts them on the screen (1CEC8.c,
   alphaville_hud_keep). */
REPLACES(hud_msg_draw_box)
REPLACES(hud_banner_draw)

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
