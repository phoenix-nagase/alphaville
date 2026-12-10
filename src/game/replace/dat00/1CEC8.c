/* The HUD with the look (19078.c): the HUD picks the player's targets, and
   keeps or drops them, by what the camera sees; while the look turns the
   camera, the HUD is drawn from the camera the game put, so that it picks
   as the game would. Its target boxes are moved to where the turned view
   shows them (hud_targets.c). The middle of the HUD, which the game draws
   about where the aircraft points (the heading, the speed and the
   altitude, the pitch lines, the sights), goes with the aircraft's nose:
   moved to where the turned view shows the way the game's camera looks,
   and not drawn when that is more than 60 degrees off. Its corners (the
   fuel, the radar, the damage, the missiles, the time: the ranges the
   wide view anchors) stay on the screen, as do the radio's messages and
   the banners (hud_msg.c) and, behind the aircraft, the speed and the
   altitude at the sides (2CF84.c).

   The packets the game's HUD adds to the ordering table this frame are
   found by the table before and after it, and PsyCross moves them when
   the table is drawn (PsyX_Moved_Begin). */
REPLACES(hud_frame)

#include "PsyX/PsyX_public.h"

extern int alphaville_cam_turned;
void alphaville_poses_newest(int on); /* flt_main.c */
void alphaville_hud_readouts_back(void); /* hud_msg.c */
extern CamObj alphaville_cam_game;
void alphaville_view_turn(MATRIX *turn); /* 19078.c */
extern int alphaville_msg_kept;          /* hud_msg.c */
extern int alphaville_gauges_kept;       /* 2CF84.c */

/* This frame's: whether the view was turned for the HUD, and the middle's
   shift and whether it is shown (the camera log, src/game/develop/). */
int alphaville_hud_turned, alphaville_hud_shown, alphaville_hud_dx, alphaville_hud_dy;

/* The game's HUD is running: what it does then is of the frame drawn, not
   of the game's step (a development build's --log events says which). */
int alphaville_hud_running;

/* The packets this frame that keep their place: the target boxes
   (hud_targets.c), the radio's messages and the banners (hud_msg.c). */
#define HUD_KEPT_MAX 0x400
static const void *hud_kept[HUD_KEPT_MAX];
static int hud_kept_count;

void alphaville_hud_keep(const void *packet)
{
    if (hud_kept_count < HUD_KEPT_MAX)
        hud_kept[hud_kept_count++] = packet;
}

static int hud_is_kept(const void *packet)
{
    int i;

    for (i = 0; i < hud_kept_count; i++)
    {
        if (hud_kept[i] == packet)
            return 1;
    }
    return 0;
}

/* Where the turned view shows the way the game's camera looks, from the
   screen's middle; 0 when more than 60 degrees off it. */
static int hud_nose(int *dx, int *dy)
{
    static const SVECTOR ahead = { 0, 0, 0x1000, 0 };
    MATRIX turn, saved, ident;
    short sxy[2], mid[2];
    long p, flag;
    int i, j;

    alphaville_view_turn(&turn);
    if (turn.m[2][2] < 0x800) /* cos 60 degrees */
        return 0;

    gte_ReadRotMatrix(&saved);
    for (i = 0; i < 3; i++)
    {
        turn.t[i] = 0;
        for (j = 0; j < 3; j++)
            ident.m[i][j] = i == j ? 0x1000 : 0;
        ident.t[i] = 0;
    }
    SetRotMatrix(&turn);
    SetTransMatrix(&turn);
    RotTransPers((SVECTOR *)&ahead, (int *)sxy, &p, &flag);
    SetRotMatrix(&ident);
    SetTransMatrix(&ident);
    RotTransPers((SVECTOR *)&ahead, (int *)mid, &p, &flag);
    SetRotMatrix(&saved);
    SetTransMatrix(&saved);

    *dx = sxy[0] - mid[0];
    *dy = sxy[1] - mid[1];
    return 1;
}

static void hud_frame_drawn(int *arg)
{
    static void *heads[0x1000];
    DispSlot *slot = (DispSlot *)disp_cur_slot;
    OT_TAG *ot = (OT_TAG *)slot->ot[disp_buf];
    int depth = slot->depth;
    CamObj turned;
    int dx = 0, dy = 0;
    int shown;
    int z, n;
    void *q;

    alphaville_hud_turned = alphaville_cam_turned;
    if (!alphaville_cam_turned)
    {
        BELLISSIMA(hud_frame)(arg);
        return;
    }
    if (depth > 0x1000)
        depth = 0x1000;
    for (z = 0; z < depth; z++)
        heads[z] = nextPrim(&ot[z]);
    hud_kept_count = 0;
    alphaville_msg_kept = 0;
    alphaville_gauges_kept = 0;

    turned = cam_obj;
    cam_obj = alphaville_cam_game;
    BELLISSIMA(hud_frame)(arg);
    cam_obj = turned;

    shown = hud_nose(&dx, &dy);
    alphaville_hud_shown = shown;
    alphaville_hud_dx = dx;
    alphaville_hud_dy = dy;
    PsyX_Moved_Begin(dx, dy, !shown);
    for (z = 0; z < depth; z++)
    {
        n = 0;
        for (q = nextPrim(&ot[z]); q != heads[z] && n < 0x1000; q = nextPrim(q), n++)
        {
            if (!hud_is_kept(q))
                PsyX_Moved_Add(q);
        }
    }
    alphaville_cam_turned = 0;
}

/* With frames drawn between the game's (flt_main.c), the HUD of an
   update's frame runs with the newest poses, as its picking and locking of
   targets is the game's; what it draws from the poses, from the frame's
   (hud_msg.c, hud_targets.c, hud_draw.c). */
void hud_frame(int *arg)
{
    alphaville_poses_newest(1);
    alphaville_hud_running = 1;
    hud_frame_drawn(arg);
    alphaville_hud_running = 0;
    alphaville_poses_newest(0);
    alphaville_hud_readouts_back();
}
