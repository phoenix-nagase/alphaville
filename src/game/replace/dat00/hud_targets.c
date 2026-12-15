/* The target boxes, drawn wherever the view shows their targets.
   hud_update_targets picks the targets and places their boxes from the
   camera the game put, within the screen: the console's 4:3, or in a wide
   view the console's share of it or its whole width and height
   (targets_wide, below); the game's
   targeting goes by that list alone. The boxes drawn are
   those of the view: while the look turns it (fx_spawn.c, hud_init.c), each box
   the game listed is put where the turned camera shows its target, the
   game's projection the same; and each target it would list that the
   game's camera does not show gets a box too, drawn only: never the
   lock's, whose timer the drawing steps. The boxes keep their place when the rest of the
   HUD moves with the aircraft's nose (hud_init.c).

   A box is a mark at the whole pixel its target's place lands on, while
   the target under it is drawn between pixels (as a mesh, or found again
   by PsyCross): at four times the console's resolution the box stepped
   four pixels about an aircraft that glides. With vertices=native or
   precise each box, with its icon, its label and the range's digits, is
   drawn the part of a pixel further that the same projection gives
   without the rounding (PsyX_Nudge_Add): the offset with its fraction,
   turned by the camera's matrix as the scene is (the game turns it by a
   matrix made from the camera's whole angles, a step of which is 0.6 of a
   pixel), the division not cut to a pixel. The game's packets and what it reads
   of them are untouched. */
REPLACES(hud_draw_markers)

#include "../../view.h"

/* (math.h's inline functions, in the game's C dialect, are defined once,
   in flt_main.c) */
double fabs(double);
double floor(double);

extern int alphaville_cam_turned;
extern CamObj alphaville_cam_game, alphaville_cam_view;
void alphaville_hud_keep(const void *packet); /* hud_init.c */
int alphaville_poses_hud_newest(void);         /* flt_main.c */
void alphaville_poses_frame(int on);
void alphaville_camera_fix(const CamObj *c, double v[3], double per); /* flt_main.c */

/* The last drawing's boxes, for --log camera (src/game/develop/dat00/flt_main.c):
   the game listed, of those on the view's screen, and added. */
int alphaville_boxes_listed, alphaville_boxes_shown, alphaville_boxes_added;
/* The first box drawn, its target and its corner, -1 for none (a
   development build logs it each frame). */
ALPHAVILLE_SHARED int alphaville_box_first[3] = { -1 };

/* The first box's corner with its part of a pixel, in 256ths (the log). */
int alphaville_box_first_at[2];

extern int alphaville_vertices_between; /* src/game/config.c */
void PsyX_Nudge_Add(const void *packet, float dx, float dy);      /* PsyCross */

#define MARKERS_MAX 14 /* hud_marker_prims' */
#define TARGETS_EDGE 15 /* the console's: 0xA0 - 0x91, 0x78 - 0x69 */

extern int alphaville_retarget_original; /* config.c */

/* Whether a target projected at (sx, sy) is on the targets' screen, where
   hud_update_targets lists it: the game's is within 0x91 of the console's
   middle across and 0x69 up or down, 145/160 of its half-width and 105/120
   of its half-height, 15 pixels in from its sides. In a wide view
   (targets_wide, below), retarget=original keeps those shares of the
   view's: a target is dropped as far from the edge, in proportion, as on
   the console; auto and manual take the whole view but the same 15 pixels
   at each side. In the console's 4:3 the two are the game's. */
static int targets_inside(int sx, int sy)
{
    const int l = alphaville_view_left, r = alphaville_view_right;
    const int t = alphaville_view_top, b = alphaville_view_bottom;

    if (alphaville_retarget_original)
        return abs(2 * sx - (l + r)) * 160 < (r - l) * 145 && abs(2 * sy - (t + b)) * 120 < (b - t) * 105;
    return sx > l + TARGETS_EDGE && sx < r - TARGETS_EDGE && sy > t + TARGETS_EDGE && sy < b - TARGETS_EDGE;
}

/* ... the same as the distances from the middle the screen's limits are
   at, across and up or down (the console's: 0x91 and 0x69) */
static void targets_limits(double *across, double *up)
{
    const int w = alphaville_view_right - alphaville_view_left, h = alphaville_view_bottom - alphaville_view_top;

    *across = alphaville_retarget_original ? w * 145.0 / 320.0 : w / 2.0 - TARGETS_EDGE;
    *up = alphaville_retarget_original ? h * 105.0 / 240.0 : h / 2.0 - TARGETS_EDGE;
}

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
    if (RotTransPers((SVECTOR *)sv, (int *)sxy, &p, &flag) <= 0 || !targets_inside(sxy[0], sxy[1]))
        return 0;
    *x = sxy[0] - 7;
    *y = sxy[1] - 7;
    return 1;
}

/* The part of a pixel between where camera c shows actor o, by the game's
   projection without its roundings, and the box's corner at (x, y), which the game or
   markers_place put at the whole pixel: 0 when the two are not the same
   projection (more than a pixel and a half apart: the lock's box kept off
   the screen, a box held at the screen's side). placed: the box is the
   game's projection of the target from this camera's whole angles
   (markers_place put it there, or the game did and markers_place puts it
   there again), so it is the same projection whatever the two's
   distance: the whole angles can turn the view by more than a pixel and
   a half from the scene's (mission 1 with half steps: 1.9 pixels, in
   frames between), where the box would drop to its whole pixel. */
static int markers_part(const Actor *o, const CamObj *c, int x, int y, int placed, float *px, float *py)
{
    const MATRIX *r = &c->mat;
    double d[3], v[3], fx, fy;
    int i;
    int dx = (o->m.pos.vx - c->m.pos.vx) >> 11;
    int dy = (o->m.pos.vy - c->m.pos.vy) >> 11;
    int dz = (o->m.pos.vz - c->m.pos.vz) >> 11;
    /* the game's units: half units, or two units for a target far off */
    const double unit = abs(dx) > 0x7FFF || abs(dy) > 0x7FFF || abs(dz) > 0x7FFF ? 8192.0 : 2048.0;

    d[0] = ((double)o->m.pos.vx - c->m.pos.vx) / unit;
    d[1] = ((double)o->m.pos.vy - c->m.pos.vy) / unit;
    d[2] = ((double)o->m.pos.vz - c->m.pos.vz) / unit;
    /* the camera's matrix, as the scene is drawn with (obj_draw_all), not
       the one the game makes here from the camera's whole angles: a step
       of an angle is 0.6 of a pixel */
    for (i = 0; i < 3; i++)
        v[i] = (r->m[0][i] * d[0] + r->m[1][i] * d[1] + r->m[2][i] * d[2]) / 4096.0;
    /* and into the camera's rotation in floating point, as the meshes are
       (vertices=native: flt_main.c) */
    alphaville_camera_fix(c, v, 4096.0 / unit);
    if (!(v[2] >= 1.0))
        return 0;
    /* the flight's projection (flt_init_gfx) */
    fx = 160.0 + v[0] * 384.0 / v[2] - 7 - x;
    fy = 120.0 + v[1] * 384.0 / v[2] - 7 - y;
    if (!placed && (fabs(fx) > 1.5 || fabs(fy) > 1.5))
        return 0;
    if (fabs(fx) > 8 || fabs(fy) > 8)
        return 0;
    *px = (float)fx;
    *py = (float)fy;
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
    /* each box's target, for its part of a pixel */
    const Actor *of[MARKERS_MAX];
    const int parts = alphaville_vertices_between;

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
        of[n] = o;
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
        of[n] = obj_table[k];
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
    alphaville_box_first_at[0] = alphaville_box_first[1] * 256;
    alphaville_box_first_at[1] = alphaville_box_first[2] * 256;
    if (parts && (hud_data->flags & 2))
    {
        /* the packets hud_draw_markers links for the box i (its own
           arrays' i-th; the range's digits are the selected target's) */
        HudMarkerPrims *base = hud_marker_prims[disp_buf];
        int first = 1;

        for (i = 0; i < n; i++)
        {
            float px, py;

            int same = moved;

            if (list[i].x == -0x400)
                continue;
            if (!same)
            {
                /* the game's own box: its projection of the target from
                   the camera's whole angles, or held elsewhere */
                short gx, gy;

                PushMatrix();
                markers_project(c);
                same = markers_place(of[i], c, &gx, &gy) && abs(gx - list[i].x) <= 1 && abs(gy - list[i].y) <= 1;
                PopMatrix();
            }
            if (markers_part(of[i], c, list[i].x, list[i].y, same, &px, &py))
            {
                PsyX_Nudge_Add(&base->marker[i], px, py);
                PsyX_Nudge_Add(&base->icon[i], px, py);
                PsyX_Nudge_Add(&base->label[i], px, py);
                if (list[i].flags & 2)
                    for (k = 0; k < 4; k++)
                        PsyX_Nudge_Add(&base->range[k], px, py);
                if (first && i < count)
                {
                    alphaville_box_first_at[0] += (int)floor(px * 256.0f + 0.5f);
                    alphaville_box_first_at[1] += (int)floor(py * 256.0f + 0.5f);
                }
            }
            if (i < count)
                first = 0;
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
           rest of the HUD follows the aircraft's nose (hud_init.c) */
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

/* --- The arrow and the ring's pointer between the pixels

   hud_draw_target_arrow points from the sight's ring toward a target off
   the screen, by the bearing from the camera (vec_bearing), and
   hud_draw_ring_pointer shows on the ring which way the target heads
   against the player's aircraft (tgt_records' hdg_diff, which
   tgt_update_player worked out after the HUD's frame before: hud_frame
   clears the player's target before hud_update_targets draws, the HUD's
   own being hud_target): each turned by a whole angle, each corner to the
   whole pixel, and in a game step's frame from the newest poses, the ring's middle moving evenly the while (with
   the look, 1CEC8.c): the arrow went off by up to two pixels and back at
   the game steps' frames, the pointer by one. With vertices=native or
   precise each corner is drawn where the same rule puts it from the frame:
   the arrow by the target's direction in the camera's rotation in floating
   point, as the boxes are (markers_part), the pointer by the attitudes'
   difference with the player's fractions (hud_msg.c, alphaville_hud_fine),
   each turned in floating point (PsyX_Nudge_Corner). */
REPLACES(hud_draw_target_arrow)
REPLACES(hud_draw_ring_pointer)

void PsyX_Nudge_Corner(const void *packet, const void *corner, float dx, float dy); /* PsyCross */
int alphaville_camera_view_turn(double m[3][3]);                                     /* flt_main.c */
extern double alphaville_hud_fine[5];                                                /* hud_msg.c */
double alphaville_cos(double);
double alphaville_sin(double);
double sqrt(double);
double alphaville_atan2(double, double);
double fmod(double, double);

#define TURNED_MOST 4.0 /* pixels: further is not the same drawing */
#define TURN_UNIT (6.283185307179586 / 4096.0)

/* The shape at (x, y) turned by the angle whose cosine and sine are c and
   s, each corner drawn there: the packet's corners nudged from where the
   game put them */
static void turned_corners(void *packet, short *const corners[], const short *shape, int count, double x, double y,
                           double c, double s)
{
    float d[2 * 4];
    int k;

    for (k = 0; k < count; k++)
    {
        double ex = x + shape[k * 2] * c - shape[k * 2 + 1] * s;
        double ey = y + shape[k * 2] * s + shape[k * 2 + 1] * c;

        d[k * 2] = (float)(ex - corners[k][0]);
        d[k * 2 + 1] = (float)(ey - corners[k][1]);
        if (fabs(d[k * 2]) > TURNED_MOST || fabs(d[k * 2 + 1]) > TURNED_MOST)
            return;
    }
    for (k = 0; k < count; k++)
        PsyX_Nudge_Corner(packet, corners[k], d[k * 2], d[k * 2 + 1]);
}

/* The target the bearing a1 is to from the camera (hud_update_targets
   gives hud_target's, or else the nearest enemy's), by the same bearing;
   -1 for none */
static int arrow_target(const int *a1)
{
    int k, w[5];

    for (k = hud_target >= 0 ? -1 : 2; k < (int)flt_placement_count + 1; k++)
    {
        int t = k < 0 ? hud_target : k;

        if (t < 2 || !obj_table[t] || (k >= 0 && t == hud_target))
            continue;
        vec_bearing(&cam_obj.m.pos.vx, &obj_table[t]->m.pos.vx, w);
        if (w[0] == a1[0] && w[1] == a1[1] && w[2] == a1[2])
            return t;
    }
    return -1;
}

static int targets_wide_view(void); /* below */

/* The arrow is left out while the target's bearing, as the game scales
   it (a1[1] and -a1[0] times 0.618, near enough a pixel each), is within
   0x8D across and 0x5B up or down of the middle: a few pixels inside the
   console's screen, whose sides are at 0x91 and 0x69 (atan(0x91 / 384),
   the flight's projection, is 7 angle units past 0x8D / 0.618). In a wide
   view (targets_wide, below) the box is as far inside the targets'
   screen's limits by angle (targets_limits): a target there, too far for
   a box (0x88B8), is in sight and has none. */
static int arrow_in_sight(const int *a1)
{
    const double scale = 0.618 * 4096.0 / 6.283185307179586;
    double lx, ly;
    int across, up;
    short v[2];

    targets_limits(&lx, &ly);
    across = 0x8D + (int)floor(scale * (alphaville_atan2(lx, 384.0) - alphaville_atan2(0x91, 384.0)) + 0.5);
    up = 0x5B + (int)floor(scale * (alphaville_atan2(ly, 384.0) - alphaville_atan2(0x69, 384.0)) + 0.5);

    v[0] = a1[1] * 618 / 1000;
    v[1] = -a1[0] * 618 / 1000;
    return abs(v[0]) < across && abs(v[1]) < up;
}

void hud_draw_target_arrow(int *a1)
{
    HudMarkerPrims *obj = hud_marker_prims[disp_buf];
    int placed = alphaville_poses_hud_newest(), t, k;
    const CamObj *c = alphaville_cam_turned ? &alphaville_cam_view : &cam_obj;
    double d[3], v[3], r, a;

    if (targets_wide_view() && arrow_in_sight(a1))
        return;
    BELLISSIMA(hud_draw_target_arrow)(a1);
    if (!alphaville_vertices_between || !(hud_data->flags & 2))
        return;
    PushMatrix();
    t = arrow_target(a1);
    PopMatrix();
    if (t < 0)
        return;
    if (placed)
        alphaville_poses_frame(1);
    /* the target's direction in the view's camera, as the boxes' (markers_part) */
    for (k = 0; k < 3; k++)
        d[k] = ((double)(&obj_table[t]->m.pos.vx)[k] - (&c->m.pos.vx)[k]) / 2048.0;
    for (k = 0; k < 3; k++)
        v[k] = (c->mat.m[0][k] * d[0] + c->mat.m[1][k] * d[1] + c->mat.m[2][k] * d[2]) / 4096.0;
    alphaville_camera_fix(c, v, 2.0);
    if (alphaville_cam_turned)
    {
        /* and back into the game's camera's, the HUD's middle's */
        double m[3][3], u[3];

        if (alphaville_camera_view_turn(m))
        {
            for (k = 0; k < 3; k++)
                u[k] = m[0][k] * v[0] + m[1][k] * v[1] + m[2][k] * v[2];
            for (k = 0; k < 3; k++)
                v[k] = u[k];
        }
    }
    if (placed)
        alphaville_poses_frame(0);
    if (v[0] == 0 && v[1] == 0)
        return;
    /* -ratan2(dy, dx) + 0x400 with dx = v[0], dy = -v[1] */
    a = alphaville_atan2(v[1], v[0]) + 6.283185307179586 / 4;
    r = hud_data->circle_r + 10;
    {
        double cs = alphaville_cos(a), sn = alphaville_sin(a), x = hud_center_x + r * sn, y = hud_center_y - r * cs;

        for (k = 0; k < 3; k++)
        {
            short *const corners[3] = { &obj->arrow[k].x0, &obj->arrow[k].x1, &obj->arrow[k].x2 };

            turned_corners(&obj->arrow[k], corners, &hud_arrow_shape[k * 6], 3, x, y, cs, sn);
        }
    }
}

/* tgt_update_player's hdg_diff of the attitudes, in floating point */
static double ring_diff(double tp, double ty, double pp, double py)
{
    double dy = tp - pp, dx = ty - py, t, z;

    if (dx >= 0x800)
        dx -= 0x1000;
    else if (dx < -0x800)
        dx += 0x1000;
    t = fmod(dy + 0x1000, 0x1000);
    if (t > 0x800)
        t = 0x1000 - t;
    if (t > 0x400)
        t = 0x800 - t;
    dy = dy * t / 1024;
    dy = dy * dy;
    t = fmod(dx + 0x1000, 0x1000);
    if (t > 0x800)
        t = 0x1000 - t;
    if (fabs(dx) < 0x400)
        dy = -dy;
    z = fabs(t * t + dy);
    return dx < 0 ? -sqrt(z) : sqrt(z);
}

void hud_draw_ring_pointer(int a0)
{
    HudMarkerPrims *obj = hud_marker_prims[disp_buf];
    int placed = alphaville_poses_hud_newest(), t = hud_target;
    double pp, py, diff, a;

    BELLISSIMA(hud_draw_ring_pointer)(a0);
    if (!alphaville_vertices_between || t < 2 || !obj_table[t])
        return;
    if (placed)
        alphaville_poses_frame(1);
    /* the player's attitude with its fractions, when the HUD's are its */
    pp = obj_table[0]->m.rot.pitch;
    py = obj_table[0]->m.rot.yaw;
    if (fabs(alphaville_hud_fine[0] - pp) < 1 && fabs(fmod(alphaville_hud_fine[1] - py + 0x1800, 0x1000) - 0x800) < 1)
    {
        pp = alphaville_hud_fine[0];
        py += fmod(alphaville_hud_fine[1] - py + 0x1800, 0x1000) - 0x800;
    }
    diff = ring_diff(obj_table[t]->m.rot.pitch, obj_table[t]->m.rot.yaw, pp, py);
    if (placed)
        alphaville_poses_frame(0);
    a = (diff + 0x800) * TURN_UNIT;
    {
        double cs = alphaville_cos(a), sn = alphaville_sin(a), x = -(hud_data->circle_r + 1);
        short *const corners[3] = { &obj->ring_ptr.x0, &obj->ring_ptr.x1, &obj->ring_ptr.x2 };

        turned_corners(&obj->ring_ptr, corners, hud_ring_ptr_shape, 3, hud_center_x - x * sn, hud_center_y + x * cs,
                       cs, sn);
    }
}

/* --- retarget: how the target changes without a press

   hud_update_targets keeps the player's target, hud_target, from one
   frame to the next, and changes it by itself (mode 0, no press) in three
   ways (docs/settings.md):

   - gone: the target is no longer one the HUD can take (its flags lack
     0x10 the player's to pick, 0x40, 0x80 shown or 0x100 in use, it is of
     no enemy or third side, or its hit points are spent: destroyed, or a
     leaving aircraft out of the table) and is not on the screen: dropped
     at once.
   - lost: the target can still be taken but is not among those on the
     screen (behind, past the sides, past 0x88B8 away, or hidden past
     tgt_detect_range), and an enemy (flags 0x20040) is on it: after 0x1F
     frames of that, counted while not paused (hud_target_lost_timer,
     which a frame with the target on the screen sets to 0), it is
     dropped.
   - picked: with no target (the flight's start, or one just dropped) and
     an enemy on the screen, the nearest on the screen the player may pick
     is taken, as a press of the next target button takes it.

   The screen is the console's 4:3, or in a wide view the console's share
   of it with retarget=original, the whole of it with auto and manual
   (targets_inside, targets_wide, below).

   retarget=manual (config.c) holds the timer at 0 while the target can be
   taken and the HUD shows it, on the screen or by its arrow, so that it is
   never lost: it stays until the player presses the button or it is gone,
   after which the game picks as it does. A target hidden past the
   detection range (flag 0x20), for which the HUD draws no arrow, goes by
   the game's rule. Everything else the function does (the lock, the
   presses, the boxes, the radio's calls) is the game's. */
REPLACES(hud_update_targets)

extern int alphaville_retarget_manual; /* config.c */
extern int alphaville_drawing_between; /* flt_main.c */

/* Whether actor i is still a target the HUD can take: the function's own
   test for keeping one off the screen. */
static int retarget_takes(int i)
{
    const Actor *t = obj_table[i];

    return (t->flags & 0x1D0) == 0x1D0 && (t->flags & 0x60000) && t->hp > 0;
}

/* ... and the HUD shows it: not hidden past the detection range. */
static int retarget_shown(int i)
{
    const Actor *t = obj_table[i];

    return retarget_takes(i) && !((t->flags & 0x10020) == 0x20 && t->plr_dist > tgt_detect_range);
}

#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

/* --- The target list over the wide view

   hud_update_targets lists a target when its projection is ahead and
   within 0x91 pixels of the screen's middle across and 0x69 up or down:
   more than 15 pixels in from each side of the console's 320 by 240. In
   a wide view (widescreen=on in a window that is not 4:3, view.h) the
   screen is wider, or taller, and a target drawn in the margins was no
   target: no box of the game's, the player's own taken away after 0x1F
   frames as off the screen, the nearest picked among those in the 4:3
   middle alone. targets_wide is the function with the screen's limits
   the wide view's (targets_inside, above): with retarget=original the
   same shares of its half-width and half-height as the console's, nearly
   the console's own at 16:9 and more so wider; with auto and manual the
   same 15 pixels in from its sides. Either way:

   - the list: the boxes drawn, the targets the button goes through (as
     many as the console's, 14 in all);
   - lost: a target in the margins is on the screen, so its timer stays at
     0; and the enemy on the screen that lets the timer count may be there;
   - picked: the nearest of the list, the margins' included;
   - what follows from the target being on the screen or not: no arrow to
     it (hud_draw_target_arrow, below, for one past 0x88B8 away), the "in
     range" message, the radio's calls of where it is, the radio's
     messages for enemies seen and not.

   One use is kept the console's: hud_target_screen_dist, the first
   enemy's distance from the screen's middle, which eases the player's
   steering while an enemy is near the sight (plr_flight.c), is measured
   over the 4:3 middle alone, so that the aircraft answers its controls as
   on the console whatever the window's shape (unless the margins hold
   enough targets to fill the list of 14 first, where the console's would
   have looked at further ones).

   With the console's screen (4:3, or widescreen=off) the game's own
   function runs, untouched, whichever the retarget setting.
   targets_wide is Bellissima's hud_update_targets as it compiles for a
   host but for the screen's limits and that measure. */

/* Whether the screen is wider or taller than the console's. */
static int targets_wide_view(void)
{
    return alphaville_view_left < 0 || alphaville_view_right > 320 || alphaville_view_top < 0 ||
           alphaville_view_bottom > 240;
}

static int targets_wide(int mode, int *outIdx, int *outFlag)
{
    short ang[4];
    int mat[8];
    HudTargetProj a;
    HudTargetProj b;
    short sv[4];
    short sxy[2];
    long pf[2];
    short r[2];
    HudWarnMsgs tbl;
    int nOther;
    int lock;
    int minD;
    int best;
    int alt;
    int found;
    int side;
    int side2;
    int n118;
    int n120;
    int n128;
    int best2;
    int dx;
    int dy;
    int min2;
    int n;
    int i;
    int *o;
    HudTargetNode *sel;
    HudTargetNode *nd;
    HudTargetNode *pv;
    HudTargetNode *nx;
    HudMarker *out;
    SPRT *p;
    int x, y, z;

    n = 0;
    minD = 0x7FFFFFFF;
    best = -1;
    alt = -1;
    side = 1;
    side2 = 1;
    sel = hud_target_nodes;
    nOther = 0;
    lock = 0;
    found = 0;
    n118 = 0;
    n120 = 0;
    n128 = 0;
    best2 = -1;
    dx = 0;
    dy = 0;
    min2 = 0x7FFFFFFF;
    hud_seek_tone = 0;
    sel->prev = sel;
    sel->next = sel;
    sel->key = 0;
    sel->idx = -1;
    ang[2] = -cam_obj.m.rot.roll;
    ang[0] = -cam_obj.m.rot.pitch;
    ang[1] = -cam_obj.m.rot.yaw;
    gte_matrix_yxz(ang, (Blk32 *)mat);
    SetRotMatrix((MATRIX *)mat);
    nd = sel + 1;
    SetTransMatrix((MATRIX *)hud_targets_zero_trans_matrix);

    for (i = 2; i < flt_placement_count + 1; i++)
    {
        int f;
        int d;
        int rr;

        if (n + nOther >= 0xE)
            break;
        o = (int *)obj_table[i];
        f = o[0];
        if ((f & 0x180) != 0x180)
            continue;
        if (o[6] <= 0)
            continue;
        if ((f & 0x10020) == 0x20 && o[3] > tgt_detect_range)
            continue;
        if ((f & 0x40) && (f & 0x60000))
        {
            if (o[3] < minD && !(f & 0x20))
            {
                if (f & 0x10)
                {
                    minD = o[3];
                    best = i;
                    side2 = f & 1;
                }
                else
                {
                    alt = i;
                }
            }
            if (o[3] <= 0xFFFF && (o[0] & 0x20021) == 0x20001)
                n118++;
        }
        d = o[3];
        if (d > 0x88B8)
            continue;
        x = (o[9] - cam_obj.m.pos.vx) >> 11;
        y = (o[10] - cam_obj.m.pos.vy) >> 11;
        z = (o[11] - cam_obj_pos_z[0]) >> 11;
        if (cam_mode == 1 || cam_mode == 5)
            rr = d;
        else if (abs(x) + abs(y) + abs(z) <= 0xAFFF)
            rr = SquareRoot0(x * x + y * y + z * z);
        else
            rr = 0x100000;
        if (rr > 0x7FFF)
        {
            sv[0] = x >> 2;
            sv[1] = y >> 2;
            sv[2] = z >> 2;
        }
        else
        {
            sv[0] = x;
            sv[1] = y;
            sv[2] = z;
        }
        if (RotTransPers((SVECTOR *)sv, (int *)sxy, &pf[0], &pf[1]) <= 0)
            continue;
        /* the wide view's screen, where the game has
           ABS(sxy[0] - 0xA0) >= 0x91 and ABS(sxy[1] - 0x78) >= 0x69 */
        if (!targets_inside(sxy[0], sxy[1]))
            continue;
        f = o[0];
        if (f & 0x10)
        {
            int k;

            if ((f & 0x20040) == 0x20040)
                lock = 1;
            if (i == hud_target)
            {
                found = 1;
                sel = nd;
                hud_target_lost_timer = 0;
            }
            pv = hud_target_nodes;
            nx = pv->next;
            for (k = 0; k < n; k++)
            {
                if (nx->key >= o[3])
                    break;
                pv = nx;
                nx = nx->next;
            }
            nd->prev = pv;
            nd->next = nx;
            pv->next = nd;
            nx->prev = nd;
            nd->key = o[3];
            nd->idx = i;
            nd->sx = sxy[0] - 7;
            nd->sy = sxy[1] - 7;
            nd++;
            n++;
        }
        else
        {
            nd->key = o[3];
            nd->idx = i;
            nd->sx = sxy[0] - 7;
            nd->sy = sxy[1] - 7;
            nd++;
            nOther++;
        }
        if (o[0] & 0x20000)
        {
            int ex = sxy[0] - 0xA0;
            int ey = sxy[1] - 0x78;
            int s = abs(dx) + abs(dy);

            /* the steering's measure over the console's screen alone */
            if (s < min2 && abs(ex) < 0xA0 - TARGETS_EDGE && abs(ey) < 0x78 - TARGETS_EDGE)
            {
                min2 = s;
                best2 = i;
                dx = ex;
                dy = ey;
            }
            n120++;
            if (o[0] & 1)
                n128++;
        }
    }

    if (mode == 0 && hud_target >= 0 && found == 0)
    {
        int *t = (int *)obj_table[hud_target];
        int f = t[0];

        if ((f & 0x1D0) == 0x1D0 && (f & 0x60000) && t[6] > 0)
        {
            sel = hud_target_nodes;
            sel->key = t[3];
            sel->idx = hud_target;
            if (lock != 0 && sys_paused == 0)
                hud_target_lost_timer++;
            if (hud_target_lost_timer >= 0x1F)
            {
                hud_target = -1;
                hud_lock_target = -1;
                hud_seeker.x = 0;
                hud_seeker.y = 0;
                hud_target_lost_timer = 0;
            }
        }
        else
        {
            hud_target = -1;
            hud_lock_target = -1;
            hud_seeker.x = 0;
            hud_seeker.y = 0;
        }
    }

    if (n != 0)
    {
        HudTargetNode *h = hud_target_nodes;

        if (h->idx < 0)
        {
            nx = h->next;
            pv = h->prev;
            nx->prev = pv;
            pv->next = nx;
        }
        if (mode == 0 && hud_target < 0 && lock != 0)
            mode = 1;
        switch (mode)
        {
        case 1:
            nx = sel->next;
            hud_target = nx->idx;
            found = 1;
            tgt_records->flags &= ~1;
            if (hud_target != hud_lock_target)
                hud_lock_target = -1;
            break;
        case 2:
            pv = sel->prev;
            hud_target = pv->idx;
            found = 1;
            tgt_records->flags &= ~1;
            if (hud_target != hud_lock_target)
                hud_lock_target = -1;
            break;
        }
        if (n >= 2 && mode != 0)
        {
            hud_seeker.x = 0;
            hud_seeker.y = 0;
        }
    }
    else if (hud_target >= 0 && hud_target != best && mode == 1)
    {
        hud_target = best;
        hud_seeker.x = 0;
        hud_seeker.y = 0;
    }
    if (hud_target >= 0)
        side = obj_table[hud_target]->flags & 1;

    out = hud_markers;
    nx = hud_target_nodes + 1;
    for (i = 0; i < n + nOther; i++, out++, nx++)
    {
        int k = nx->idx;
        int *t = (int *)obj_table[k];

        out->x = nx->sx;
        out->y = nx->sy;
        out->type = *(short *)((char *)t + 0x90);
        out->icon = t[2];
        out->flags = 0;
        if (t[0] & 0x10000)
            out->flags = 0x40;
        if (t[0] & 4)
        {
            int g = out->flags;

            out->flags = g | 0x20;
            if (hud_data->gun_range * 0x6E / 100 >= t[3])
                out->flags = g | 0x28;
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
        if (k == hud_lock_target)
            out->flags |= 1;
        if (t[0] & 0x800)
            out->flags |= 4;
        if (k == hud_target)
        {
            out->flags |= 2;
            out->num = t[3];
        }
    }
    hud_draw_markers(hud_markers, n + nOther);

    if (hud_target >= 0)
    {
        int *pl = (int *)obj_table[0];
        int *t = (int *)obj_table[hud_target];
        int lim;
        int *q;

        if (side != 0)
            lim = hud_data->fA8;
        else
            lim = hud_data->fAC;
        q = t + 9;
        vec_bearing(&obj_table[0]->m.pos.vx, q, &a);
        if (cam_mode == 1 || cam_mode == 5)
            b = a;
        else
            vec_bearing(&cam_obj.m.pos.vx, q, &b);
        if (side != 0 && (cam_mode == 1 || cam_mode == 5))
        {
            int dd = t[3];

            if (dd <= 0xFFFF && (hud_data->flags & 2) && (tgt_records->flags & 1) &&
                (!(t[0] & 0x20) || dd < tgt_detect_range))
                hud_draw_ring_pointer(tgt_records->hdg_diff);
        }
        if (found == 0 && side != 0)
        {
            int dd = t[3];

            if (dd <= 0xFFFE && (hud_data->flags & 2) && (!(t[0] & 0x20) || dd < tgt_detect_range))
                hud_draw_target_arrow(b.w);
        }
        if (hud_lock_target < 0)
        {
            int lm = hud_data->seeker_half;
            int ok = a.w[4] >= 0xB && a.w[4] < lim && abs(a.w[0]) < lm && abs(a.w[1]) < lm;

            if (ok != 0 && pl[0x138 / 4] != 0 && !(t[0] & 4))
            {
                if (hud_draw_seeker(hud_target, a.w, (intptr_t)(b.w), hud_data->f78, side) != 0)
                {
                    hud_lock_timer = 0x14;
                    hud_lock_target = hud_target;
                }
            }
            else
            {
                hud_seeker.x = 0;
                hud_seeker.y = 0;
            }
        }
        else
        {
            hud_seeker.x = 0;
            hud_seeker.y = 0;
        }
        if (hud_lock_target >= 0)
        {
            int ok = a.w[4] >= 0xB && a.w[4] < lim && abs(a.w[0]) < 0xF0 && abs(a.w[1]) < 0xF0;

            if (ok == 0)
            {
                hud_lock_target = -1;
                hud_seeker.x = 0;
                hud_seeker.y = 0;
            }
            else
            {
                r[0] = a.w[1] * 0x26A / 1000;
                r[1] = -a.w[0] * 0x26A / 1000;
                hud_seeker.x = r[0] * 16;
                hud_seeker.y = r[1] * 16;
            }
        }
    }
    else if (best >= 0 && n == 0 && side2 != 0)
    {
        int *t = (int *)obj_table[best];
        int *q;

        if (t[3] <= 0xFFFE)
        {
            q = t + 9;
            vec_bearing(&obj_table[0]->m.pos.vx, q, &a);
            if (cam_mode == 1 || cam_mode == 5)
                b = a;
            else
                vec_bearing(&cam_obj.m.pos.vx, q, &b);
            if (hud_data->flags & 2)
                hud_draw_target_arrow(b.w);
        }
    }

    plr_actor->target = hud_lock_target;
    if (best >= 0)
    {
        *outIdx = best;
        *outFlag = side;
    }
    else
    {
        *outIdx = alt;
        /* i as the game leaves it: the list's length */
        *outFlag = obj_table[i]->flags & 1;
    }

    if (cam_mode != 2 && (hud_data->flags & 2))
    {
        HudMarkerPrims *s = hud_marker_prims[disp_buf];

        if (hud_alert_mask & 0x400)
        {
            p = &s->msg[1];
            p->clut = 0x7900;
            *(int *)&s->msg[1].x0 = ((hud_center_x + 0x29) & 0xFFFF) | ((hud_center_y + 0x49) << 16);
            addPrim(hud_ot, p);
        }
        else if (hud_alert_mask & 0x800)
        {
            p = &s->msg[2];
            p->clut = 0x7900;
            *(int *)&s->msg[2].x0 = ((hud_center_x + 0x29) & 0xFFFF) | ((hud_center_y + 0x49) << 16);
            addPrim(hud_ot, p);
        }
        else if (hud_lock_target >= 0 && (obj_table[hud_lock_target]->flags & 0x20000) && (sys_frame_count & 2))
        {
            int c = 0x78C0;

            *(int *)&s->msg[0].x0 = ((hud_center_x + 0x29) & 0xFFFF) | ((hud_center_y + 0x49) << 16);
            p = &s->msg[0];
            if (hud_flags & 0x20000000)
                c = 0x7907;
            s->msg[0].clut = c;
            addPrim(hud_ot, p);
        }
        if (found != 0 && hud_target >= 0)
        {
            int *t = (int *)obj_table[hud_target];

            if (tgt_range_band(t[3]) < 2 && !(t[0] & 4))
            {
                int c;

                p = &s->msg[3];
                *(int *)&s->msg[3].x0 = ((hud_center_x + 0x29) & 0xFFFF) | ((hud_center_y + 0x41) << 16);
                c = 0x7900;
                if (hud_flags & 0x20000000)
                    c = 0x7908;
                s->msg[3].clut = c;
                addPrim(hud_ot, p);
            }
        }
    }

    if (sys_paused == 0)
    {
        if (hud_seek_tone == 1)
        {
            if (obj_table[0]->missiles_out == 0)
            {
                if (*(short *)((char *)obj_table[hud_target] + 0x90) == 3)
                {
                    if (hud_seek_frames[0] == 5)
                        hud_banner_post(0xB);
                }
                else
                {
                    if (hud_seek_frames[0] == 0x14 && hud_seek_msg_target[0] != hud_target)
                    {
                        hud_msg_post(0xB);
                        hud_seek_msg_target[0] = hud_target;
                    }
                    if (hud_seek_frames[0] == 0x6E && (obj_table[hud_target]->flags & 1))
                        hud_msg_post(0xC);
                }
            }
            hud_seek_frames[0]++;
        }
        else
        {
            hud_seek_frames[0] = 0;
            if (hud_call_timer[0] == 0)
            {
                if (side != 0 && found == 0 && hud_target >= 0)
                {
                    int *t = (int *)obj_table[hud_target];
                    int dd = t[3];
                    int bits = 0;

                    if (!(t[0] & 0x20) && dd <= 0xD2EF)
                    {
                        int ra = abs(obj_table[0]->m.rot.roll);
                        int p1 = tgt_records->to_tgt.pitch;
                        int p2 = tgt_records->to_tgt.yaw;
                        int rb;

                        if (ra < 0xE3 && ra < 0xAA)
                        {
                            if (p1 >= 0x2AA)
                                bits = 0x20;
                            else if (p1 < -0x2A9)
                                bits = 0x40;
                        }
                        rb = abs(p2);
                        if (rb < 0xAB)
                        {
                            if (dd >= 0x7530)
                                bits |= 2;
                            else
                                bits |= 1;
                        }
                        else if ((unsigned)(rb - 0x355) < 0x156)
                        {
                            if (p2 > 0)
                                bits |= 8;
                            else
                                bits |= 4;
                        }
                        else if (rb >= 0x755)
                        {
                            bits |= 0x10;
                        }
                        if (bits != 0 && hud_call_bits[0] != bits)
                        {
                            int snd = 0;
                            int m;

                            tbl = hud_warn_msg_ids;
                            for (i = 0; i < 7; i++)
                            {
                                m = 1 << i;
                                if (bits & m)
                                {
                                    snd = tbl.w[i];
                                    break;
                                }
                            }
                            hud_msg_post(snd);
                            hud_call_bits[0] = bits;
                            hud_call_timer[0] = 0x32;
                        }
                    }
                }
            }
            if (hud_call_timer[0] != 0 && --hud_call_timer[0] == 0 && (hud_call_bits[0] & 0x1F))
            {
                if (hud_call_bits[0] & 0x20)
                    hud_msg_post(0x1C);
                if (hud_call_bits[0] & 0x40)
                    hud_msg_post(0x1D);
            }
        }
        if (n118 == 0)
        {
            hud_msg7_frames[0]++;
        }
        else
        {
            if (hud_msg7_frames[0] >= 0x1C3)
                hud_msg_post(7);
            hud_msg7_frames[0] = 0;
        }
        if (n120 == 0)
        {
            hud_msg9_frames[0] = 0;
            hud_msg8_frames[0]++;
        }
        else
        {
            if (hud_msg8_frames[0] >= 0x97)
                hud_msg_post(8);
            hud_msg8_frames[0] = 0;
            if ((hud_data->event_flags & 2) && flt_phase_time >= 0x3D)
            {
                hud_banner_post(4);
                hud_data->event_flags &= ~2;
            }
            if (n128 != 0 && abs(tgt_records->hdg_diff) < 0x31C)
            {
                if (++hud_msg9_frames[0] == 0x5A)
                    hud_msg_post(9);
                if (hud_msg9_frames[0] == 0xD2)
                    hud_msg_post(0xA);
            }
        }
    }

    if (flt_phase != 1)
        hud_seek_tone = 0;
    switch ((unsigned int)hud_seek_tone)
    {
    case 0:
        if (hud_seek_tone_prev != 0)
            snd_stop(0x23);
        break;
    case 1:
        if (hud_seek_tone_prev != 1)
            snd_play(0x23, 0x5C, 0x5C);
        break;
    case 2:
        if (hud_seek_tone_prev != 2)
            hud_seek_tone_timer = 1;
        if (hud_seek_tone_timer == 1)
            snd_play(0x23, 0x48, 0x48);
        if (hud_seek_tone_timer == 0)
            snd_stop(0x23);
        if (sys_paused == 0)
        {
            if (--hud_seek_tone_timer < 0)
                hud_seek_tone_timer = 1;
        }
        break;
    case 3:
        if (hud_seek_tone_prev != 3)
            hud_seek_tone_timer = 4;
        if (hud_seek_tone_timer == 4)
            snd_play(0x23, 0x30, 0x30);
        if (hud_seek_tone_timer == 2)
            snd_stop(0x23);
        if (sys_paused == 0)
        {
            if (--hud_seek_tone_timer < 0)
                hud_seek_tone_timer = 4;
        }
        break;
    }
    hud_seek_tone_prev = hud_seek_tone;
    if (best2 >= 0)
        hud_target_screen_dist = SquareRoot0(dx * dx + dy * dy);
    else
        hud_target_screen_dist = 0x400;
    return hud_target;
}

int hud_update_targets(int mode, int *outIdx, int *outFlag)
{
    int before = hud_target;
    int r;

    if (alphaville_retarget_manual && mode == 0 && hud_target >= 0 && retarget_shown(hud_target))
        hud_target_lost_timer = 0;
    r = targets_wide_view() ? targets_wide(mode, outIdx, outFlag)
                            : BELLISSIMA(hud_update_targets)(mode, outIdx, outFlag);
#ifdef ALPHAVILLE_DEVELOPMENT
    /* --log target: each change and each press, in a game step's frame */
    if (!alphaville_drawing_between && (r != before || mode != 0))
    {
        const char *why = mode == 1 ? "next" : mode == 2 ? "previous" : "picked";

        if (mode == 0 && before >= 0)
            why = retarget_takes(before) ? (r >= 0 ? "lost,picked" : "lost") : (r >= 0 ? "gone,picked" : "gone");
        alphaville_develop_target(sys_frame_count, before, r, why);
    }
    /* ... and where the target's box is, each game step's frame */
    if (!alphaville_drawing_between && r >= 0)
    {
        int i;

        for (i = 0; i < alphaville_boxes_listed && !(hud_markers[i].flags & 2); i++)
            ;
        if (i < alphaville_boxes_listed)
            alphaville_develop_target_box(sys_frame_count, r, 1, hud_markers[i].x + 7, hud_markers[i].y + 7);
        else
            alphaville_develop_target_box(sys_frame_count, r, 0, 0, 0);
    }
#endif
    return r;
}

/* --- The lock in the frames between (flt_main.c, flight_between)

   The seeker (hud_draw_seeker) moves toward the target by its weapon's
   amount in each frame drawn while not paused, sys_paused != 1, and locks
   when it arrives: the time a lock takes is counted in frames drawn. A
   frame between, drawn as paused with sys_paused 2, moved it too, so that
   with frames drawn between (framerate=interpolation, the logic at the
   display's rate) the lock came sooner, at 144 a second in a fifth of the
   time; and the lock is the player's target (plr_actor->target), which
   the other aircraft read in the game's step: the game went otherwise
   than the console's. A frame between puts the lock's state back, so the
   lock is taken in the game steps' frames, as on the console. */
static struct
{
    short seeker[2];
    int lost, target, lock, lock_timer, tone, tone_prev, tone_timer, player_target;
} lock_kept;

void alphaville_hud_lock_keep(int put)
{
    if (!put)
    {
        lock_kept.seeker[0] = hud_seeker.x;
        lock_kept.seeker[1] = hud_seeker.y;
        lock_kept.lost = hud_target_lost_timer;
        lock_kept.target = hud_target;
        lock_kept.lock = hud_lock_target;
        lock_kept.lock_timer = hud_lock_timer;
        lock_kept.tone = hud_seek_tone;
        lock_kept.tone_prev = hud_seek_tone_prev;
        lock_kept.tone_timer = hud_seek_tone_timer;
        lock_kept.player_target = plr_actor ? plr_actor->target : -1;
        return;
    }
    hud_seeker.x = lock_kept.seeker[0];
    hud_seeker.y = lock_kept.seeker[1];
    hud_target_lost_timer = lock_kept.lost;
    hud_target = lock_kept.target;
    hud_lock_target = lock_kept.lock;
    hud_lock_timer = lock_kept.lock_timer;
    hud_seek_tone = lock_kept.tone;
    hud_seek_tone_prev = lock_kept.tone_prev;
    hud_seek_tone_timer = lock_kept.tone_timer;
    if (plr_actor)
        plr_actor->target = lock_kept.player_target;
}

/* The HUD's target, the actor its arrow and box point at, or -1 (a
   development build's script steers toward it: src/game/develop/dat00/flt_main.c). */
int alphaville_hud_target(void)
{
    return hud_target;
}

/* The actor the missiles are locked on, or -1. */
int alphaville_hud_locked(void)
{
    return hud_lock_target;
}

#ifdef ALPHAVILLE_DEVELOPMENT
/* --log hud (1CEC8.c): which of the target display's packets q is */
#include "develop.h"
#define MARKER_FIELD(f, E) { #f, (unsigned long)&((HudMarkerPrims *)0)->f, sizeof(((HudMarkerPrims *)0)->f), sizeof(E) }

const char *alphaville_hud_part_targets(const void *q, int *index)
{
    static const AlphavilleHudField fields[] = {
        MARKER_FIELD(seeker, SPRT), MARKER_FIELD(marker, SPRT), MARKER_FIELD(icon, SPRT),
        MARKER_FIELD(label, SPRT),  MARKER_FIELD(range, SPRT),  MARKER_FIELD(msg, SPRT),
        MARKER_FIELD(arrow, POLY_F3), MARKER_FIELD(ring_ptr, LINE_F3), MARKER_FIELD(lock, LINE_F3),
    };

    return alphaville_hud_field(hud_marker_prims[disp_buf], fields, sizeof(fields) / sizeof(fields[0]), q, index);
}
#endif
