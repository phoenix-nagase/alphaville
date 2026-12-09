/* The look, the port's (controls.cfg's lookx, looky and lookback; the
   target view, 47220.c): after the game has put the flight's camera where
   it follows the aircraft, in the cockpit (cam_mode 1) or behind it (2),
   it is turned. Only the view: the game plays as it would have (the look
   test, docs/testing.md). The kill camera (3) and the game's
   own (0) are left as they are. The HUD picks targets by what the camera
   sees: it is drawn from the game's camera, its boxes moved to where the
   turned view shows them (1CEC8.c, hud_targets.c).

   The free look turns the view with the stick, as far as controls.cfg's
   lookside and lookupdown say (behind, and straight up and down, unless
   changed), and back as the stick comes back; lookback turns it half
   round. Both turn it about the aircraft, as the aircraft's own attitude
   turns (mat_rotate_local), so that behind it the camera circles it. The target view looks from the
   aircraft at the player's target, level; behind the aircraft, from
   behind it on the line to the target, as the game's kill camera does. */
REPLACES(cam_follow)

#include "dat00/tgt.h"
#include "../../../input.h"

extern int alphaville_target_view; /* 47220.c */

/* The camera the game put, and the one turned for the view, while the
   look turns it this frame (until the HUD has been drawn): the HUD picks
   and keeps targets by what the camera sees, and does so from the game's
   (1CEC8.c, hud_frame); only its boxes go where the turned view shows
   them (hud_targets.c). */
int alphaville_cam_turned;
CamObj alphaville_cam_game, alphaville_cam_view;

/* From the game's camera's space into the turned view's, while the view
   is turned (flt_main.c, 1CEC8.c): m * v + t, v in the game's. With G and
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
}

static void look_turned(void)
{
    alphaville_cam_view = cam_obj;
    alphaville_cam_turned = 1;
}

/* A third of the way to the goal each frame, and there when near. */
static int look_ease(int now, int goal)
{
    int step = (goal - now) / 3;

    return step ? now + step : goal;
}

void cam_follow(void)
{
    int x, y, back;
    int side, updown;
    int goal_pitch, goal_yaw;
    int target = tgt_records ? tgt_records[0].target : -1;

    BELLISSIMA(cam_follow)();
    alphaville_cam_turned = 0;
    if ((cam_mode != 1 && cam_mode != 2) || (flt_phase != 1 && flt_phase != 0x100))
    {
        look_pitch = look_yaw = 0;
        return;
    }
    alphaville_cam_game = cam_obj;

    if (alphaville_target_view && target > 0 && target < 64 && obj_table[target])
    {
        look_at_target(obj_table[target]);
        look_pitch = look_yaw = 0;
        look_turned();
        return;
    }

    alphaville_input_look(&x, &y, &back);
    alphaville_input_look_range(&side, &updown);
    goal_yaw = x * side / 4096;
    goal_pitch = -y * updown / 4096; /* the nose up is negative */
    look_yaw = look_ease(look_yaw, goal_yaw);
    look_pitch = look_ease(look_pitch, goal_pitch);
    if (back)
        goal_yaw = 0x800 + look_yaw;
    else
        goal_yaw = look_yaw;
    if (goal_yaw == 0 && look_pitch == 0)
        return;

    {
        int a[4];

        a[0] = look_pitch;
        a[1] = goal_yaw;
        a[2] = 0;
        a[3] = 0;
        mat_rotate_local(a, (int *)&cam_obj.imat, (short *)&cam_obj.mat,
                         (intptr_t)&cam_obj.m.rot.pitch);
    }
    if (cam_mode == 2)
        look_place_behind();
    look_turned();
}
