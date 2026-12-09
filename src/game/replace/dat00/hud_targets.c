/* The target boxes, drawn wherever the view shows their targets.
   hud_update_targets picks the targets and places their boxes from the
   camera the game put, within the console's 4:3 screen; the game's
   targeting goes by that list alone, untouched. The boxes drawn are
   those of the view: while the look turns it (19078.c, 1CEC8.c), each box
   the game listed is put where the turned camera shows its target, the
   game's projection the same; and each target it would list that the
   game's camera does not show, or shows past the console's sides in the
   wide view (view.h), gets a box too, drawn only: never the lock's, whose
   timer the drawing steps. The boxes keep their place when the rest of the
   HUD moves with the aircraft's nose (1CEC8.c). */
REPLACES(hud_draw_markers)

#include "../../view.h"

extern int alphaville_cam_turned;
extern CamObj alphaville_cam_game, alphaville_cam_view;
void alphaville_hud_keep(const void *packet); /* 1CEC8.c */
int alphaville_poses_hud_newest(void);         /* flt_main.c */
void alphaville_poses_frame(int on);

/* The last drawing's boxes, for --log camera (src/game/develop/dat00/flt_main.c):
   the game listed, of those on the view's screen, and added. */
int alphaville_boxes_listed, alphaville_boxes_shown, alphaville_boxes_added;
/* The first box drawn, its target and its corner, -1 for none (a
   development build logs it each frame). */
int alphaville_box_first[3] = { -1 };

#define MARKERS_MAX 14 /* hud_marker_prims' */
#define MARKERS_EDGE 15 /* the console's: a box's middle this far in from the sides */

/* The game's projection (hud_update_targets) from camera c. */
static void markers_project(const CamObj *c)
{
    short ang[4];
    int mat[8];

    ang[0] = -c->m.rot.pitch;
    ang[1] = -c->m.rot.yaw;
    ang[2] = -c->m.rot.roll;
    ang[3] = 0;
    gte_matrix_yxz(ang, (Blk32 *)mat);
    SetRotMatrix((MATRIX *)mat);
    SetTransMatrix((MATRIX *)hud_targets_zero_trans_matrix);
}

/* Where the projection set shows actor o from camera c, its box's corner
   in x and y: 0 when it is behind or off the view's screen. */
static int markers_place(const Actor *o, const CamObj *c, short *x, short *y)
{
    short sv[4], sxy[2];
    long p, flag;
    int dx = (o->m.pos.vx - c->m.pos.vx) >> 11;
    int dy = (o->m.pos.vy - c->m.pos.vy) >> 11;
    int dz = (o->m.pos.vz - c->m.pos.vz) >> 11;

    if (abs(dx) > 0x7FFF || abs(dy) > 0x7FFF || abs(dz) > 0x7FFF)
    {
        dx >>= 2;
        dy >>= 2;
        dz >>= 2;
    }
    sv[0] = (short)dx;
    sv[1] = (short)dy;
    sv[2] = (short)dz;
    sv[3] = 0;
    if (RotTransPers((SVECTOR *)sv, (int *)sxy, &p, &flag) <= 0 ||
        sxy[0] <= alphaville_view_left + MARKERS_EDGE ||
        sxy[0] >= alphaville_view_right - MARKERS_EDGE ||
        sxy[1] <= alphaville_view_top + MARKERS_EDGE ||
        sxy[1] >= alphaville_view_bottom - MARKERS_EDGE)
        return 0;
    *x = sxy[0] - 7;
    *y = sxy[1] - 7;
    return 1;
}

/* Whether hud_update_targets would list actor k, were it on its screen. */
static int markers_listed(int k)
{
    int *o = (int *)obj_table[k];
    int f;

    if (!o)
        return 0;
    f = o[0];
    if ((f & 0x180) != 0x180 || o[6] <= 0)
        return 0;
    if ((f & 0x10020) == 0x20 && o[3] > tgt_detect_range)
        return 0;
    return o[3] <= 0x88B8;
}

/* Actor k's box as hud_update_targets makes it, but the lock's mark. */
static void markers_record(int k, HudMarker *out)
{
    int *t = (int *)obj_table[k];

    out->type = *(short *)((char *)t + 0x90);
    out->icon = t[2];
    out->flags = 0;
    out->num = 0;
    if (t[0] & 0x10000)
        out->flags = 0x40;
    if (t[0] & 4)
    {
        out->flags |= 0x20;
        if (hud_data->gun_range * 0x6E / 100 >= t[3])
            out->flags |= 8;
    }
    else
    {
        int v;

        if (t[0] & 2)
        {
            out->flags |= 0x10;
            v = hud_data->fAC;
        }
        else
        {
            v = hud_data->fA8;
        }
        if (v * 0x78 / 100 >= t[3])
            out->flags |= 8;
    }
    if (t[0] & 0x800)
        out->flags |= 4;
    if (k == hud_target)
    {
        out->flags |= 2;
        out->num = t[3];
    }
}

void hud_draw_markers(HudMarker *r, int count)
{
    HudMarker list[MARKERS_MAX];
    const CamObj *c = alphaville_cam_turned ? &alphaville_cam_view : &cam_obj;
    /* with frames drawn between the game's (flt_main.c), an update's frame
       draws its boxes from the frame's poses, the HUD's game from the
       newest */
    int placed = alphaville_poses_hud_newest();
    int moved = alphaville_cam_turned || placed;
    int n = 0, added_from;
    int i, k;

    if (placed)
        alphaville_poses_frame(1);
    if (moved)
        markers_project(c);

    /* the game's boxes; turned, where the view shows them, and the lock's
       kept off the screen when it does not (the drawing steps its timer) */
    for (i = 0; i < count && n < MARKERS_MAX; i++)
    {
        Actor *o = obj_table[hud_target_nodes[1 + i].idx];

        list[n] = r[i];
        if (moved && !markers_place(o, c, &list[n].x, &list[n].y))
        {
            if (!(r[i].flags & 1))
                continue;
            list[n].x = -0x400;
            list[n].y = -0x400;
        }
        n++;
    }

    /* the targets the view shows that the game did not list */
    added_from = n;
    for (k = 2; k < (int)flt_placement_count + 1 && n < MARKERS_MAX; k++)
    {
        HudMarker *m = &list[n];

        for (i = 0; i < count; i++)
            if (hud_target_nodes[1 + i].idx == k)
                break;
        if (i < count || !markers_listed(k) || !markers_place(obj_table[k], c, &m->x, &m->y))
            continue;
        markers_record(k, m);
        n++;
    }

    alphaville_box_first[0] = -1;
    for (i = 0; i < n && i < count; i++)
    {
        if (list[i].x != -0x400)
        {
            alphaville_box_first[0] = hud_target_nodes[1 + i].idx;
            alphaville_box_first[1] = list[i].x;
            alphaville_box_first[2] = list[i].y;
            break;
        }
    }
    alphaville_boxes_listed = count;
    alphaville_boxes_shown = 0;
    for (i = 0; i < n; i++)
        alphaville_boxes_shown += list[i].x != -0x400;
    alphaville_boxes_added = n - added_from;

    if (alphaville_cam_turned)
    {
        /* the boxes, where the turned view shows them, stay there when the
           rest of the HUD follows the aircraft's nose (1CEC8.c) */
        void *before = nextPrim(hud_ot);
        void *q;
        int j = 0;

        BELLISSIMA(hud_draw_markers)(list, n);
        for (q = nextPrim(hud_ot); q != before && j < 0x400; q = nextPrim(q), j++)
            alphaville_hud_keep(q);
    }
    else
        BELLISSIMA(hud_draw_markers)(list, n);
    if (placed)
        alphaville_poses_frame(0);
    /* the rest of hud_update_targets projects from the game's camera */
    if (moved)
        markers_project(alphaville_cam_turned ? &alphaville_cam_game : &cam_obj);
}
