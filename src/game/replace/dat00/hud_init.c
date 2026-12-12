/* The HUD with the look (fx_spawn.c): the HUD picks the player's targets, and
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
   altitude at the sides (flt_init.c).

   The packets the game's HUD adds to the ordering table this frame are
   found by the table before and after it, and PsyCross moves them when
   the table is drawn (PsyX_Moved_Begin). */
REPLACES(hud_frame)

#include "PsyX/PsyX_public.h"

extern int alphaville_cam_turned;
void alphaville_poses_newest(int on); /* flt_main.c */
void alphaville_hud_readouts_back(void); /* hud_msg.c */
extern CamObj alphaville_cam_game;
void alphaville_view_turn(MATRIX *turn); /* fx_spawn.c */
extern int alphaville_msg_kept;          /* hud_msg.c */
extern int alphaville_gauges_kept;       /* flt_init.c */
void alphaville_poses_frame(int on);      /* flt_main.c */
int alphaville_camera_view_turn(double m[3][3]);
extern int alphaville_vertices_between; /* src/game/config.c */
double floor(double);

#define HUD_PROJECTION 384.0 /* the flight's distance to the screen (SetGeomScreen) */

#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"

void PsyX_Packet_Offset(const void *packet, float *dx, float *dy, int *hidden); /* PsyCross */
const char *alphaville_hud_part_draw(const void *q, int *index);    /* hud_draw.c */
const char *alphaville_hud_part_targets(const void *q, int *index); /* hud_targets.c */
const char *alphaville_hud_part_gauges(const void *q, int *index);  /* 2CF84.c */

const char *alphaville_hud_field(const void *base, const AlphavilleHudField *fields, int n, const void *q,
                                 int *index)
{
    const char *p = (const char *)q, *b = (const char *)base;
    int i;

    if (!b || p < b)
        return NULL;
    for (i = 0; i < n; i++)
    {
        if (p >= b + fields[i].at && p < b + fields[i].at + fields[i].size)
        {
            *index = (int)((p - b - fields[i].at) / fields[i].each);
            return fields[i].name;
        }
    }
    return NULL;
}

/* --log hud: this frame's HUD packets, each where it is drawn (its first
   corner, or a drawing area's top left, with what PsyCross moves it by;
   src/game/develop/dat00/flt_main.c prints them) */
AlphavilleHudPart alphaville_hud_parts[ALPHAVILLE_HUD_PARTS];
int alphaville_hud_part_count;

static void hud_parts_take(void **heads, OT_TAG *ot, int depth)
{
    int z, n;
    void *q;

    alphaville_hud_part_count = 0;
    for (z = 0; z < depth; z++)
    {
        n = 0;
        for (q = nextPrim(&ot[z]); q != heads[z] && n < 0x1000; q = nextPrim(q), n++)
        {
            AlphavilleHudPart *part;
            const char *name;
            int index = 0, code = getcode(q), x, y, hidden;
            float dx, dy;

            if (alphaville_hud_part_count >= ALPHAVILLE_HUD_PARTS)
                return;
            if (code == 0xE3)
            {
                /* a drawing area: its top left, in the display's rows */
                unsigned int w = ((DR_AREA *)q)->code[0];

                x = w & 0x3FF;
                y = ((w >> 10) & 0x3FF) - (disp_buf ? 240 : 0);
            }
            else if (code >= 0x20 && code < 0x80)
            {
                x = ((LINE_F2 *)q)->x0;
                y = ((LINE_F2 *)q)->y0;
            }
            else
                continue;
            if (!(name = alphaville_hud_part_draw(q, &index)) && !(name = alphaville_hud_part_targets(q, &index)) &&
                !(name = alphaville_hud_part_gauges(q, &index)))
            {
                name = "other";
                index = code;
            }
            PsyX_Packet_Offset(q, &dx, &dy, &hidden);
            if (hidden)
                continue;
            part = &alphaville_hud_parts[alphaville_hud_part_count++];
            part->name = name;
            part->index = index;
            part->x = x + dx;
            part->y = y + dy;
        }
    }
}
#endif

/* This frame's: whether the view was turned for the HUD, and the middle's
   shift and whether it is shown (the camera log, src/game/develop/): to
   the whole pixel, and with its fraction (the drawn log). */
int alphaville_hud_turned, alphaville_hud_shown, alphaville_hud_dx, alphaville_hud_dy;
double alphaville_hud_shift[2];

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
   screen's middle, in pixels with their fractions; 0 when more than 60
   degrees off it. The frame's: the turn its world is drawn with, the
   cameras' rotations in floating point (flt_main.c), or else their
   matrices, the frame's (an update's frame runs its HUD with the newest
   poses). Of a game step's camera, the middle moved at the game's steps
   while the view turned at the frames', and at whole pixels it moved
   unevenly, a pixel more now and then. */
static int hud_nose(double *dx, double *dy)
{
    double m[3][3];
    MATRIX turn;
    int i, j;

    if (!alphaville_camera_view_turn(m))
    {
        alphaville_poses_frame(1);
        alphaville_view_turn(&turn);
        alphaville_poses_frame(0);
        for (i = 0; i < 3; i++)
            for (j = 0; j < 3; j++)
                m[i][j] = turn.m[i][j] / 4096.0;
    }
    if (!(m[2][2] >= 0.5)) /* cos 60 degrees */
        return 0;
    /* the flight's projection (flt_init_gfx) */
    *dx = HUD_PROJECTION * m[0][2] / m[2][2];
    *dy = HUD_PROJECTION * m[1][2] / m[2][2];
    return 1;
}

static void hud_frame_drawn(int *arg)
{
    static void *heads[0x1000];
    DispSlot *slot = (DispSlot *)disp_cur_slot;
    OT_TAG *ot = (OT_TAG *)slot->ot[disp_buf];
    int depth = slot->depth;
    CamObj turned;
    double fx = 0, fy = 0;
    int dx = 0, dy = 0;
    int shown;
    int z, n;
    void *q;

    alphaville_hud_turned = alphaville_cam_turned;
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_hud_part_count = 0;
    if (!alphaville_cam_turned && (alphaville_develop_log & ALPHAVILLE_LOG_HUD))
    {
        if (depth > 0x1000)
            depth = 0x1000;
        for (z = 0; z < depth; z++)
            heads[z] = nextPrim(&ot[z]);
        BELLISSIMA(hud_frame)(arg);
        hud_parts_take(heads, ot, depth);
        return;
    }
#endif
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

    shown = hud_nose(&fx, &fy);
    if (!alphaville_vertices_between)
    {
        /* at the console's pixels */
        fx = floor(fx + 0.5);
        fy = floor(fy + 0.5);
    }
    dx = (int)floor(fx + 0.5);
    dy = (int)floor(fy + 0.5);
    alphaville_hud_shown = shown;
    alphaville_hud_dx = dx;
    alphaville_hud_dy = dy;
    alphaville_hud_shift[0] = shown ? fx : 0;
    alphaville_hud_shift[1] = shown ? fy : 0;
    /* moved by the pixels with their parts, the drawing areas too (the
       tapes' and the ladder's ends), but the corners (PsyCross's anchors:
       the fuel, the radar, the map, the damage), which stay where they are
       in the screen. The part of a pixel was each packet's nudge before,
       the corners' as well: they went on by it as the view turned and
       back by a pixel each time the middle's shift came to the next whole
       pixel; and the areas moved by the whole pixels alone, the ends of
       the tapes and the ladder cut up to half a pixel off from the rest. */
    PsyX_Moved_Begin(shown ? (float)fx : 0.0f, shown ? (float)fy : 0.0f, !shown);
    for (z = 0; z < depth; z++)
    {
        n = 0;
        for (q = nextPrim(&ot[z]); q != heads[z] && n < 0x1000; q = nextPrim(q), n++)
        {
            if (!hud_is_kept(q))
                PsyX_Moved_Add(q);
        }
    }
#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_log & ALPHAVILLE_LOG_HUD)
        hud_parts_take(heads, ot, depth);
#endif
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
