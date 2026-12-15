/* The look, the port's (controls.cfg's lookx, looky and lookback; the
   target view, pad_read.c): after the game has put the flight's camera where
   it follows the aircraft, in the cockpit (cam_mode 1) or behind it (2),
   it is turned. Only the view: the game plays as it would have (the look
   test, docs/testing.md). The kill camera (3) and the game's
   own (0) are left as they are. The HUD picks targets by what the camera
   sees: it is drawn from the game's camera, its boxes moved to where the
   turned view shows them (hud_init.c, hud_targets.c).

   The free look turns the view with the stick, as far as controls.cfg's
   lookside and lookupdown say (behind, and straight up and down, unless
   changed), and back as the stick comes back; lookback turns it half
   round. Both turn it about the aircraft, as the aircraft's own attitude
   turns (mat_rotate_local), so that behind it the camera circles it. The target view looks from the
   aircraft at the player's target, rolled as the aircraft is (look_roll); behind the aircraft, from
   behind it on the line to the target, as the game's kill camera does.
   The view turns to it and back over LOOK_BLEND frames, easing in and
   out: its direction along the shortest turn, its place along the line
   between, both following the aircraft. */
REPLACES(cam_follow)

#include "dat00/tgt.h"
#include "fine.h"
#include "../../../platform/input.h"
#include "controls.h"

extern int alphaville_target_view; /* pad_read.c */
/* flt_main.c (flt_draw): the camera already moved for this frame, or held
   where the game's last frame left it. */
int alphaville_camera_held;

/* The camera the game put, and the one turned for the view, while the
   look turns it this frame (until the HUD has been drawn): the HUD picks
   and keeps targets by what the camera sees, and does so from the game's
   (hud_init.c, hud_frame); only its boxes go where the turned view shows
   them (hud_targets.c). */
int alphaville_cam_turned;
CamObj alphaville_cam_game, alphaville_cam_view;
/* Whether the view is turned from the game's camera by the free look
   this frame (the target view's share may turn it on from there:
   alphaville_look_target_turn), and by which pitch and yaw (mat_rotate_local's, with
   the fractions the look has come to while the logic's steps are shorter
   than the game's: the game's camera takes them to the whole unit): the
   meshes' camera in floating point turns its own by them (flt_main.c),
   and the HUD's middle follows it (hud_init.c). In whole units, the view
   went on by a unit (a pixel and a half) on some frames and none on
   others as the look slowed toward the stick's. */
int alphaville_look_free;
double alphaville_look_turn[2];

/* From the game's camera's space into the turned view's, while the view
   is turned (flt_main.c, hud_init.c): m * v + t, v in the game's. With G and
   V the cameras' matrices (each the camera's axes in the world, as
   columns) and P and Q their places, a point v in the game's camera's
   space is G v + P in the world, and V^T (G v + P - Q) in the view's. The
   translation is in the world's units divided by 1024: the space the
   game draws the aircraft in behind it (cam_follow puts the camera
   part_ofs << 10 from it), the near models' scale. */
void alphaville_view_turn(MATRIX *turn)
{
    const MATRIX *g = &alphaville_cam_game.mat;
    const MATRIX *v = &alphaville_cam_view.mat;
    int d[3];
    int i, j;

    d[0] = (alphaville_cam_game.m.pos.vx - alphaville_cam_view.m.pos.vx) >> 10;
    d[1] = (alphaville_cam_game.m.pos.vy - alphaville_cam_view.m.pos.vy) >> 10;
    d[2] = (alphaville_cam_game.m.pos.vz - alphaville_cam_view.m.pos.vz) >> 10;
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
            turn->m[i][j] = (short)((v->m[0][i] * g->m[0][j] + v->m[1][i] * g->m[1][j] +
                                     v->m[2][i] * g->m[2][j]) >> 12);
        turn->t[i] = (v->m[0][i] * d[0] + v->m[1][i] * d[1] + v->m[2][i] * d[2]) >> 12;
    }
}

/* The free look's turn now, eased toward the stick's. */
static int look_pitch, look_yaw;

/* v = m * s, as the GTE's RotTrans without the translation. */
static void look_rotate(const MATRIX *m, const int s[3], int v[3])
{
    int i;

    for (i = 0; i < 3; i++)
        v[i] = (m->m[i][0] * s[0] + m->m[i][1] * s[1] + m->m[i][2] * s[2]) >> 12;
}

/* Behind the aircraft (cam_mode 2): the camera's place for the attitude
   now in cam_obj, as cam_follow puts it. */
static void look_place_behind(void)
{
    Actor *q = obj_table[cam_target];
    int s[3], v[3];

    s[0] = 0;
    if (cam_target == 0)
    {
        s[1] = plr_actor->part_ofs[0][1] >> 1;
        s[2] = plr_actor->part_ofs[0][2] >> 1;
    }
    else
    {
        s[1] = 0x20;
        s[2] = 0x12C;
    }
    look_rotate(&cam_obj.mat, s, v);
    cam_obj.m.pos.vx = q->m.pos.vx - (v[0] << 11);
    cam_obj.m.pos.vy = q->m.pos.vy - (v[1] << 11);
    cam_obj.m.pos.vz = q->m.pos.vz - (v[2] << 11);
}

/* The camera's attitude from its angles, level. */
static void look_level(int pitch, int yaw)
{
    cam_obj.m.rot.pitch = pitch;
    cam_obj.m.rot.yaw = yaw;
    cam_obj.m.rot.roll = 0;
    mat_from_angles(&cam_obj.m.rot.pitch, (int *)&cam_obj.imat, (short *)&cam_obj.mat);
}

static void look_roll(void);

static void look_at_target(Actor *target)
{
    int level[4] = { 0, 0, 0, 0 }; /* the angles are taken from this attitude */
    short v[2];

    if (cam_mode == 2)
    {
        /* from behind the aircraft, on the line to the target: the kill
           camera's place */
        PS *p = plr_actor;
        int s[3] = { 0, 0, 0x180 };
        int w[3];

        vec_local_angles(level, &p->m.pos.vx, &target->m.pos.vx, v);
        look_level(v[0], v[1]);
        look_rotate(&cam_obj.mat, s, w);
        cam_obj.m.pos.vx = p->m.pos.vx - (w[0] << 11);
        cam_obj.m.pos.vy = p->m.pos.vy - ((w[1] + 0x32) << 11);
        cam_obj.m.pos.vz = p->m.pos.vz - (w[2] << 11);
    }
    vec_local_angles(level, &cam_obj.m.pos.vx, &target->m.pos.vx, v);
    look_level(v[0], v[1]);
    look_roll();
}

static void look_turned(void)
{
    alphaville_cam_view = cam_obj;
    alphaville_cam_turned = 1;
}

/* The target view's share of the view, 0 to 4096, and the frames it
   takes to come in whole (at 30 a second); the target view (its matrix,
   and its place from the aircraft's), as it was last while it was wanted */
#define LOOK_BLEND 12
static int look_target_share;
static MATRIX look_target_mat;
static int look_target_ofs[3];

/* v at length 4096; left as it is if it has none */
static void look_unit(int v[3])
{
    int n = SquareRoot0(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

    if (n > 0)
    {
        v[0] = v[0] * 4096 / n;
        v[1] = v[1] * 4096 / n;
        v[2] = v[2] * 4096 / n;
    }
}

static int look_dot(const int a[3], const int b[3])
{
    return (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) >> 12;
}

static void look_cross(const int a[3], const int b[3], int c[3])
{
    c[0] = (a[1] * b[2] - a[2] * b[1]) >> 12;
    c[1] = (a[2] * b[0] - a[0] * b[2]) >> 12;
    c[2] = (a[0] * b[1] - a[1] * b[0]) >> 12;
}

/* The direction w of the way (of 4096) from a to b along the shortest
   turn, both of length 4096. Turned all the way round, the way is through
   side, square to a. */
static void look_slerp(const int a[3], const int b[3], int w, const int side[3], int out[3])
{
    int c[3];
    int sn, angle, i;

    look_cross(a, b, c);
    sn = SquareRoot0(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
    angle = ratan2(sn, look_dot(a, b)); /* 0 to 2048, half a turn */
    if (angle < 16)
    {
        for (i = 0; i < 3; i++)
            out[i] = a[i] + (((b[i] - a[i]) * w) >> 12);
    }
    else if (sn < 64)
    {
        if (w < 2048)
            look_slerp(a, side, w * 2, side, out);
        else
            look_slerp(side, b, w * 2 - 4096, side, out);
        return;
    }
    else
    {
        int fa = rsin(((4096 - w) * angle) >> 12);
        int fb = rsin((w * angle) >> 12);
        int fs = rsin(angle);

        for (i = 0; i < 3; i++)
            out[i] = (fa * a[i] + fb * b[i]) / fs;
    }
    look_unit(out);
}

static void look_column(const MATRIX *m, int j, int v[3])
{
    v[0] = m->m[0][j];
    v[1] = m->m[1][j];
    v[2] = m->m[2][j];
}

/* The view in cam_obj, looking where it looks, rolled as the aircraft is:
   its up axis the aircraft's, square to the view. Where the view is near
   along the aircraft's up axis (a target overhead), which gives the roll
   no hold, it is leveled the nearer it is; turned all the way, level. */
static void look_roll(void)
{
    int f[3], up[3], lv[3], u[3], x[3];
    int i, d, n;

    look_column(&cam_obj.mat, 2, f);
    look_column(&cam_obj.mat, 1, lv);
    look_column(&plr_actor->mat, 1, up);
    d = look_dot(up, f);
    for (i = 0; i < 3; i++)
        u[i] = up[i] - ((d * f[i]) >> 12);
    n = SquareRoot0(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    if (n < 1024)
    {
        for (i = 0; i < 3; i++)
            u[i] += (lv[i] * (1024 - n)) >> 10;
        if (u[0] * u[0] + u[1] * u[1] + u[2] * u[2] < 64 * 64)
            return;
    }
    look_unit(u);
    look_cross(u, f, x);
    for (i = 0; i < 3; i++)
    {
        cam_obj.mat.m[i][0] = (short)x[i];
        cam_obj.mat.m[i][1] = (short)u[i];
    }
    for (i = 0; i < 9; i++)
        cam_obj.imat.f[i] = cam_obj.mat.m[i / 3][i % 3] << 2;
    mat_to_angles((short *)&cam_obj.mat, &cam_obj.m.rot.pitch);
}

/* The view in cam_obj turned and moved w of the way (of 4096) to the
   target view's: its forward axis along the shortest turn, its up axis
   after it, square to it */
static void look_blend(int w)
{
    const PS *p = plr_actor;
    int fa[3], fb[3], ua[3], ub[3], f[3], u[3], x[3];
    int i, d;

    look_column(&cam_obj.mat, 2, fa);
    look_column(&look_target_mat, 2, fb);
    look_column(&cam_obj.mat, 1, ua);
    look_column(&look_target_mat, 1, ub);
    look_slerp(fa, fb, w, ua, f);
    for (i = 0; i < 3; i++)
        u[i] = ua[i] + (((ub[i] - ua[i]) * w) >> 12);
    d = look_dot(u, f);
    for (i = 0; i < 3; i++)
        u[i] -= (d * f[i]) >> 12;
    if (u[0] * u[0] + u[1] * u[1] + u[2] * u[2] < 64 * 64)
    {
        d = look_dot(ub, f);
        for (i = 0; i < 3; i++)
            u[i] = ub[i] - ((d * f[i]) >> 12);
    }
    look_unit(u);
    look_cross(u, f, x);
    for (i = 0; i < 3; i++)
    {
        cam_obj.mat.m[i][0] = (short)x[i];
        cam_obj.mat.m[i][1] = (short)u[i];
        cam_obj.mat.m[i][2] = (short)f[i];
    }
    for (i = 0; i < 9; i++)
        cam_obj.imat.f[i] = cam_obj.mat.m[i / 3][i % 3] << 2;
    mat_to_angles((short *)&cam_obj.mat, &cam_obj.m.rot.pitch);

    cam_obj.m.pos.vx += (int)(((long long)(p->m.pos.vx + look_target_ofs[0] - cam_obj.m.pos.vx) * w) >> 12);
    cam_obj.m.pos.vy += (int)(((long long)(p->m.pos.vy + look_target_ofs[1] - cam_obj.m.pos.vy) * w) >> 12);
    cam_obj.m.pos.vz += (int)(((long long)(p->m.pos.vz + look_target_ofs[2] - cam_obj.m.pos.vz) * w) >> 12);
}

/* A third of the way to the goal each frame, and there when near. */
static int look_ease(int now, int goal)
{
    int step = (goal - now) / 3;

    return step ? now + step : goal;
}

/* The same over `step` of a frame (a logic step shorter than the game's):
   what is left of the way to the goal falls to two thirds in a frame, and
   it is there when nearer than the whole units' ease stops at. */
static double look_ease_part(double now, int goal, double keep)
{
    double left = (now - goal) * keep;

    return left > -1.5 && left < 1.5 ? goal : goal + left;
}

/* To the nearest whole unit. */
static int look_whole(double x)
{
    return (int)(x < 0 ? x - 0.5 : x + 0.5);
}

/* The look's turn with its fraction, while the logic's steps are shorter
   than the game's; the whole units above are these rounded. */
static double look_pitch_at, look_yaw_at, look_target_at;

/* flt_main.c: how much of a game step the look's turn goes on by in the
   next cam_follow: 1, the game's frame; less when the camera is moved for
   every logic step (the player's aircraft on the clock,
   plr_flight_player.inc). */
ALPHAVILLE_SHARED double alphaville_look_step = 1;
/* The camera follows the player's aircraft as placed for the frame
   (alphaville_camera_place): its matrices are the aircraft's, which hold a
   finer turn than the angles the game builds the camera's from. */
static int look_placed;

/* The look goes on by `step` of a game step (0: stays), toward the
   stick's; and the target view's share. */
static void look_advance(double step, int goal_pitch, int goal_yaw, int target_wanted)
{
    if (step <= 0)
        return;
    if (step >= 1)
    {
        look_yaw = look_ease(look_yaw, goal_yaw);
        look_pitch = look_ease(look_pitch, goal_pitch);
        look_yaw_at = look_yaw;
        look_pitch_at = look_pitch;
        if (target_wanted)
        {
            look_target_share += 4096 / LOOK_BLEND;
            if (look_target_share > 4096)
                look_target_share = 4096;
        }
        else if (look_target_share > 0)
        {
            look_target_share -= 4096 / LOOK_BLEND;
            if (look_target_share < 0)
                look_target_share = 0;
        }
        look_target_at = look_target_share;
    }
    else
    {
        double keep = alphaville_fine_eased(2.0 / 3.0, step);

        look_yaw_at = look_ease_part(look_yaw_at, goal_yaw, keep);
        look_pitch_at = look_ease_part(look_pitch_at, goal_pitch, keep);
        look_yaw = look_whole(look_yaw_at);
        look_pitch = look_whole(look_pitch_at);
        look_target_at += (target_wanted ? 1 : -1) * (4096 / LOOK_BLEND) * step;
        if (look_target_at > 4096)
            look_target_at = 4096;
        if (look_target_at < 0)
            look_target_at = 0;
        look_target_share = look_whole(look_target_at);
    }
}

/* --- The target view in floating point

   The target view is made of whole angles (vec_local_angles), turned and
   blended in whole numbers: as the aircraft flies, the view went on by an
   angle's unit (0.6 of a pixel) on some frames and none on others, the
   world and the HUD with it. The meshes' camera (flt_main.c) is given the
   same view in floating point: the direction to the target, rolled as the
   aircraft is, and blended in by the share the look has come to; the
   game's matrix is the whole numbers' as before. Each axis is a column,
   as the game's matrices have them, of length 1. */
double sqrt(double);
double alphaville_sin(double);
double alphaville_atan2(double, double);

static double look_target_f[3][3];
static int look_target_f_set;

static double lf_dot(const double a[3], const double b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void lf_cross(const double a[3], const double b[3], double c[3])
{
    c[0] = a[1] * b[2] - a[2] * b[1];
    c[1] = a[2] * b[0] - a[0] * b[2];
    c[2] = a[0] * b[1] - a[1] * b[0];
}

static void lf_unit(double v[3])
{
    double n = sqrt(lf_dot(v, v));

    if (n > 0)
    {
        v[0] /= n;
        v[1] /= n;
        v[2] /= n;
    }
}

/* look_slerp's, in floating point */
static void lf_slerp(const double a[3], const double b[3], double w, const double side[3], double out[3])
{
    const double unit = 6.283185307179586 / 4096.0;
    double c[3], sn, angle;
    int i;

    lf_cross(a, b, c);
    sn = sqrt(lf_dot(c, c));
    angle = alphaville_atan2(sn, lf_dot(a, b));
    if (angle < 16 * unit)
    {
        for (i = 0; i < 3; i++)
            out[i] = a[i] + (b[i] - a[i]) * w;
    }
    else if (sn < 64 / 4096.0)
    {
        if (w < 0.5)
            lf_slerp(a, side, w * 2, side, out);
        else
            lf_slerp(side, b, w * 2 - 1, side, out);
        return;
    }
    else
    {
        double fa = alphaville_sin((1 - w) * angle), fb = alphaville_sin(w * angle), fs = alphaville_sin(angle);

        for (i = 0; i < 3; i++)
            out[i] = (fa * a[i] + fb * b[i]) / fs;
    }
    lf_unit(out);
}

/* look_at_target's view (from the camera's place, or from behind the
   aircraft on the line to the target) and look_roll's roll, in floating
   point */
static void look_target_float(const Actor *target)
{
    const PS *p = plr_actor;
    double from[3], f[3], up[3], lv[3], u[3], x[3], cp, d, n;
    int i;

    for (i = 0; i < 3; i++)
        from[i] = (&cam_obj.m.pos.vx)[i];
    if (cam_mode == 2)
    {
        double d0[3];

        for (i = 0; i < 3; i++)
            d0[i] = (double)(&target->m.pos.vx)[i] - (&p->m.pos.vx)[i];
        lf_unit(d0);
        for (i = 0; i < 3; i++)
            from[i] = (&p->m.pos.vx)[i] - d0[i] * (0x180 * 2048.0);
        from[1] -= 0x32 * 2048.0;
    }
    for (i = 0; i < 3; i++)
        f[i] = (double)(&target->m.pos.vx)[i] - from[i];
    lf_unit(f);
    /* level: the up axis of the view with these pitch and yaw, no roll */
    cp = sqrt(f[0] * f[0] + f[2] * f[2]);
    if (cp < 1e-9)
        return;
    lv[0] = -f[0] * f[1] / cp;
    lv[1] = cp;
    lv[2] = -f[2] * f[1] / cp;
    /* rolled as the aircraft is (look_roll) */
    for (i = 0; i < 3; i++)
        up[i] = p->imat.f[i * 3 + 1] / 16384.0;
    d = lf_dot(up, f);
    for (i = 0; i < 3; i++)
        u[i] = up[i] - d * f[i];
    n = sqrt(lf_dot(u, u));
    if (n < 0.25)
    {
        for (i = 0; i < 3; i++)
            u[i] += lv[i] * (1 - 4 * n);
        if (lf_dot(u, u) < (64 / 4096.0) * (64 / 4096.0))
            for (i = 0; i < 3; i++)
                u[i] = lv[i];
    }
    lf_unit(u);
    lf_cross(u, f, x);
    for (i = 0; i < 3; i++)
    {
        look_target_f[i][0] = x[i];
        look_target_f[i][1] = u[i];
        look_target_f[i][2] = f[i];
    }
    look_target_f_set = 1;
}

/* For the meshes' camera (flt_main.c): the view turned base[] (the game's
   camera, turned by the free look's turn if it is) to the target view's
   by the share the look has come to, as look_blend turns the game's
   matrix; 0 when the target view has no share this frame. */
int alphaville_look_target_turn(const double base[3][3], double out[3][3])
{
    double fa[3], fb[3], ua[3], ub[3], f[3], u[3], x[3], s, w, d;
    int i;

    if (look_target_share <= 0 || !look_target_f_set)
        return 0;
    s = look_target_at / 4096.0;
    if (s > 1)
        s = 1;
    w = s * s * (3 - 2 * s);
    for (i = 0; i < 3; i++)
    {
        fa[i] = base[i][2];
        fb[i] = look_target_f[i][2];
        ua[i] = base[i][1];
        ub[i] = look_target_f[i][1];
    }
    lf_slerp(fa, fb, w, ua, f);
    for (i = 0; i < 3; i++)
        u[i] = ua[i] + (ub[i] - ua[i]) * w;
    d = lf_dot(u, f);
    for (i = 0; i < 3; i++)
        u[i] -= d * f[i];
    if (lf_dot(u, u) < (64 / 4096.0) * (64 / 4096.0))
    {
        d = lf_dot(ub, f);
        for (i = 0; i < 3; i++)
            u[i] = ub[i] - d * f[i];
    }
    lf_unit(u);
    lf_cross(u, f, x);
    for (i = 0; i < 3; i++)
    {
        out[i][0] = x[i];
        out[i][1] = u[i];
        out[i][2] = f[i];
    }
    return 1;
}

/* The camera where it follows the aircraft, then the look's turn; the
   look goes on by `step` of a game step first. */
static void look_follow(double step)
{
    int x, y, back;
    int side, updown;
    int goal_pitch, goal_yaw;
    int target = tgt_records ? tgt_records[0].target : -1;
    int target_wanted;
    int turned = 0;

    BELLISSIMA(cam_follow)();
    alphaville_cam_turned = 0;
    alphaville_look_free = 0;
    if (look_placed && cam_target == 0 && (cam_mode == 1 || cam_mode == 2))
    {
        /* the aircraft's own matrices, turned by less than an angle unit a
           logic step, and the place behind it from them */
        cam_obj.imat = plr_actor->imat;
        cam_obj.mat = plr_actor->mat;
        cam_obj.path_imat = cam_obj.imat;
        cam_obj.path_mat = cam_obj.mat;
        if (cam_mode == 2)
            look_place_behind();
    }
    if ((cam_mode != 1 && cam_mode != 2) || (flt_phase != 1 && flt_phase != 0x100))
    {
        look_pitch = look_yaw = 0;
        look_target_share = 0;
        look_pitch_at = look_yaw_at = look_target_at = 0;
        return;
    }
    alphaville_cam_game = cam_obj;

    alphaville_input_look(&x, &y, &back);
    alphaville_input_look_range(&side, &updown);
    goal_yaw = x * side / 4096;
    goal_pitch = -y * updown / 4096; /* the nose up is negative */
    target_wanted = alphaville_target_view && target > 0 && target < 64 && obj_table[target];
    look_advance(step, goal_pitch, goal_yaw, target_wanted);
    if (back)
        goal_yaw = 0x800 + look_yaw;
    else
        goal_yaw = look_yaw;
    if (goal_yaw != 0 || look_pitch != 0)
    {
        int a[4];

        a[0] = look_pitch;
        a[1] = goal_yaw;
        a[2] = 0;
        a[3] = 0;
        mat_rotate_local(a, (int *)&cam_obj.imat, (short *)&cam_obj.mat,
                         (intptr_t)&cam_obj.m.rot.pitch);
        if (cam_mode == 2)
            look_place_behind();
        turned = 1;
        alphaville_look_free = 1;
        alphaville_look_turn[0] = look_pitch_at;
        alphaville_look_turn[1] = back ? 0x800 + look_yaw_at : look_yaw_at;
    }

    if (target_wanted)
    {
        CamObj view = cam_obj;

        look_target_float(obj_table[target]);
        look_at_target(obj_table[target]);
        look_target_mat = cam_obj.mat;
        look_target_ofs[0] = cam_obj.m.pos.vx - plr_actor->m.pos.vx;
        look_target_ofs[1] = cam_obj.m.pos.vy - plr_actor->m.pos.vy;
        look_target_ofs[2] = cam_obj.m.pos.vz - plr_actor->m.pos.vz;
        cam_obj = view;
    }
    if (look_target_share > 0)
    {
        /* eased in and out: 3s^2 - 2s^3 */
        int s = look_target_share;
        int w = (s * s >> 12) * (3 * 4096 - 2 * s) >> 12;

        look_blend(w);
        turned = 1;
    }
    if (turned)
        look_turned();
}

void cam_follow(void)
{
    /* The camera moves with the game's frames, before each is drawn
       (src/game/replace/dat00/flt_main.c, flt_draw), and stays so for the
       game's own call as it draws and for the frames drawn between. */
    if (alphaville_camera_held)
        return;
    look_follow(alphaville_look_step);
}

/* For a frame drawn with the player's aircraft as the logic has it now
   (flt_main.c, poses_place; plr_flight_player.inc): the camera placed
   from the records as they are placed for the frame, the look gone on by
   `step` of a game step (0 for the frame of a logic step whose cam_follow
   moved it already). Returns whether the camera has the aircraft's own
   attitude, unturned: its angles then drop what the aircraft's do. */
int alphaville_camera_place(double step)
{
    look_placed = 1;
    look_follow(step);
    look_placed = 0;
    return !alphaville_cam_turned && cam_target == 0 && (cam_mode == 1 || cam_mode == 2);
}
