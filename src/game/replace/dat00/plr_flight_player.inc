/* The player's aircraft on the logic's clock (docs/architecture.md, "The
   player on the clock"; src/game/turn.h). Part of the port's plr_flight.c.

   The player's step is the one thing the game cannot work out ahead: it
   reads the controls. The game runs it in flt_update while the player
   flies (flt_phase 1): plr_update_attitude (the controls move the control
   rates, those give the turn and the speed of the step),
   plr_update_matrices (the attitude turns, the velocity follows it), the
   gun and the missiles leave, and plr_update_ground moves the place by
   the velocity and tests the ground. Before the player flies (the phase
   2) the step is the move alone.

   Here that step is run for every logic step (src/game/clock.h), with the
   controls as they are read then (flt_main.c reads them each logic step):
   the game's own two functions, on the record as the last game step left
   it, give what the game would do in a whole step with those controls,
   and the logic step takes its share of it, its length in game steps:
   that share of the change of each amount (the control rates, the speed
   word, the levels the nozzles are drawn from), of the turn (the same
   axis, that share of the angle: turn.h) and of the move. The record is
   put back, so between two game steps it holds what the last one left,
   as the records of everything else do, and the shares are kept beside
   it:

   - a logic step that completes no game step, and the part of one past a
     whole time (alphaville_fine_logic, fine_step_after): one share;
   - the game's step: the last share of the game step, with the controls
     of the logic step that runs it. The game's functions run in their
     place in flt_update, as on the console. If every share of the game
     step was the same (the controls did not change in it; and always
     with steps of 1, which are one share), what they leave is the step's
     result, bit for bit the console's. Otherwise the record is given the
     shares' sum: the amounts and the attitude each share's part of the
     way, the place moved by each share's velocity for its time; what is
     not an amount (the stall, the count of steps the rudder is held, the
     turn the record keeps for the next step) from the last share, the
     newest controls.

   So the game's state is the console's until the controls change within a
   game step, and then differs by what the timing of that change makes of
   one step's turn, speed and move: the console's step takes the controls
   it reads at its end for the whole step, this one for the time they were
   held. What cannot be shared is left to the game's step whole, as on the
   console (player_left counts them): a missile's hit, which kicks the
   control rates once; a game step whose shares were of two kinds (the
   stall begun or ended by a change of the controls; the phase changed);
   one in which an attitude kept as angles flipped over the vertical.

   The frames are drawn from the shares so far (alphaville_player_place):
   the player's record is given the aircraft as the logic has it now, the
   camera follows that (fx_spawn.c), and the game's own are put back after,
   as the poses are. The things stepped by the clock (plr_flight_fine.inc)
   are then drawn at the logic's time too, not a game step behind. */
#include "turn.h"

/* What the player's step writes of its record: the motion and the
   matrices (laid out as the camera, flt_main.c's pose), and the controls'
   amounts. */
typedef struct
{
    CamObj pose;
    int plr_flags, throttle, ctl_roll, ctl_pitch, ctl_yaw, yaw_hold;
    int brake, f140, roll_defl, pitch_defl, yaw_defl, burner;
} PlayerState;

_Static_assert(offsetof(PS, path_mat) - offsetof(PS, m) == offsetof(CamObj, path_mat),
               "the player's record from its motion laid out as the camera");

enum
{
    PLAYER_NONE,
    PLAYER_MOVE, /* the move alone (before the player flies) */
    PLAYER_FULL  /* the controls, the attitude and the move */
};

/* The amounts shared: each a sum of the shares' changes. */
enum
{
    AMOUNT_THROTTLE,
    AMOUNT_ROLL,
    AMOUNT_PITCH,
    AMOUNT_YAW,
    AMOUNT_BRAKE,
    AMOUNT_F140,
    AMOUNT_ROLL_DEFL,
    AMOUNT_PITCH_DEFL,
    AMOUNT_YAW_DEFL,
    AMOUNT_BURNER,
    AMOUNTS
};

static int player_on;           /* player_base is the record as the last game step left it */
static PlayerState player_base;
static int player_kind;         /* of the shares since */
static int player_shares;       /* how many */
static double player_part;      /* their lengths: the part of the game step stepped */
static PlayerState player_first, player_newest; /* what the first and the last of them gave */
static int player_alike;        /* all gave the same */
static int player_mixed;        /* shares of two kinds */
static int player_angled;       /* the attitude is kept as angles (stalled, or the simple controls) */
static int player_flipped;      /* an angle went most of a quarter turn in a step: over the vertical */
static double player_amounts[AMOUNTS];
static double player_moved[3];
static AlphavilleTurn player_path, player_rot; /* the turns from the base's attitudes */
static double player_angles[6]; /* the changes of rot and path, as angles */

/* In the game's step: plr_update_attitude ran for the player; a hit kicks
   the rates; the player's step was seen whole; the record holds the
   shares' sum, and the place the move is to come to. */
static int player_attitude, player_kicked, player_whole_seen, player_summed;
static int player_target[3];

/* Game steps that were the game's own (every share the same), that were
   the shares' sum, and that were left to the game's step though the
   shares differed. */
unsigned int alphaville_player_same, alphaville_player_summed, alphaville_player_left;
/* The mode's step count at the first game step that was not the game's
   own, in this flight; -1 for none. */
ALPHAVILLE_SHARED int alphaville_player_first = -1;
/* Shares stepped, and frames drawn from them. */
unsigned int alphaville_player_shares, alphaville_player_placed;

static void player_take(const PS *p, PlayerState *s)
{
    s->pose = *(const CamObj *)&p->m;
    s->plr_flags = p->plr_flags;
    s->throttle = p->throttle;
    s->ctl_roll = p->ctl_roll;
    s->ctl_pitch = p->ctl_pitch;
    s->ctl_yaw = p->ctl_yaw;
    s->yaw_hold = p->yaw_hold;
    s->brake = p->brake;
    s->f140 = p->f140;
    s->roll_defl = p->roll_defl;
    s->pitch_defl = p->pitch_defl;
    s->yaw_defl = p->yaw_defl;
    s->burner = p->burner;
}

static void player_put(PS *p, const PlayerState *s)
{
    *(CamObj *)&p->m = s->pose;
    p->plr_flags = s->plr_flags;
    p->throttle = s->throttle;
    p->ctl_roll = s->ctl_roll;
    p->ctl_pitch = s->ctl_pitch;
    p->ctl_yaw = s->ctl_yaw;
    p->yaw_hold = s->yaw_hold;
    p->brake = s->brake;
    p->f140 = s->f140;
    p->roll_defl = s->roll_defl;
    p->pitch_defl = s->pitch_defl;
    p->yaw_defl = s->yaw_defl;
    p->burner = s->burner;
}

/* Whether n bytes are the same. */
static int player_bytes(const void *a, const void *b, int n)
{
    const unsigned char *x = a, *y = b;

    while (n-- > 0)
    {
        if (*x++ != *y++)
            return 1;
    }
    return 0;
}

static int player_equal(const PlayerState *a, const PlayerState *b)
{
    return player_bytes(&a->pose.m, &b->pose.m, sizeof a->pose.m) == 0 &&
           player_bytes(&a->pose.imat, &b->pose.imat, sizeof a->pose.imat) == 0 &&
           player_bytes(&a->pose.path_imat, &b->pose.path_imat, sizeof a->pose.path_imat) == 0 &&
           player_bytes(a->pose.mat.m, b->pose.mat.m, sizeof a->pose.mat.m) == 0 &&
           player_bytes(a->pose.path_mat.m, b->pose.path_mat.m, sizeof a->pose.path_mat.m) == 0 &&
           player_bytes(&a->plr_flags, &b->plr_flags, sizeof *a - offsetof(PlayerState, plr_flags)) == 0;
}

static const int *player_amount(const PlayerState *s, int k)
{
    switch (k)
    {
    case AMOUNT_THROTTLE:
        return &s->throttle;
    case AMOUNT_ROLL:
        return &s->ctl_roll;
    case AMOUNT_PITCH:
        return &s->ctl_pitch;
    case AMOUNT_YAW:
        return &s->ctl_yaw;
    case AMOUNT_BRAKE:
        return &s->brake;
    case AMOUNT_F140:
        return &s->f140;
    case AMOUNT_ROLL_DEFL:
        return &s->roll_defl;
    case AMOUNT_PITCH_DEFL:
        return &s->pitch_defl;
    case AMOUNT_YAW_DEFL:
        return &s->yaw_defl;
    default:
        return &s->burner;
    }
}

/* The six angles the record keeps: the attitude's, then the path's. */
static int *player_angle(PlayerState *s, int k)
{
    Angles *a = k < 3 ? &s->pose.m.rot : &s->pose.m.path;

    return &a->pitch + k % 3;
}

/* What the game's step does for the player now: by the flight's phase, as
   flt_update picks it. */
static int player_kind_now(void)
{
    /* paused (1); a frame between is drawn as when paused, with 2
       (flt_main.c, flight_between) */
    if (!plr_actor || sys_paused == 1)
        return PLAYER_NONE;
    if (flt_phase == 2)
        return PLAYER_MOVE;
    if (flt_phase == 1)
        return PLAYER_FULL;
    return PLAYER_NONE;
}

static void player_shares_none(void)
{
    int k;

    player_shares = 0;
    player_part = 0;
    player_alike = 1;
    player_mixed = player_flipped = player_angled = 0;
    for (k = 0; k < AMOUNTS; k++)
        player_amounts[k] = 0;
    for (k = 0; k < 6; k++)
        player_angles[k] = 0;
    player_moved[0] = player_moved[1] = player_moved[2] = 0;
    player_path = player_rot = alphaville_turn_none();
}

/* A share: what the game's step gave from the base, *e, for the part h of
   the game step. */
static void player_share(const PlayerState *e, int kind, double h)
{
    /* as plr_update_matrices picks: the attitude from its angles */
    int angled = kind == PLAYER_FULL && (game_state->expert_ctrl == 1 || (e->plr_flags & 1));
    const PlayerState *b = &player_base;
    int k;

    if (player_shares == 0)
    {
        player_first = *e;
        player_kind = kind;
        player_angled = angled;
    }
    else
    {
        if (kind != player_kind || angled != player_angled)
            player_mixed = 1;
        if (!player_equal(e, &player_first))
            player_alike = 0;
    }
    player_newest = *e;
    player_shares++;
    player_part += h;
    alphaville_player_shares++;

    for (k = 0; k < AMOUNTS; k++)
        player_amounts[k] += h * (*player_amount(e, k) - *player_amount(b, k));
    player_moved[0] += h * e->pose.m.vel.vx;
    player_moved[1] += h * e->pose.m.vel.vy;
    player_moved[2] += h * e->pose.m.vel.vz;
    player_path = alphaville_turn_then(
        player_path, alphaville_turn_part(alphaville_turn_step(alphaville_turn_from_ints(b->pose.path_imat.f, 0x4000),
                                                               alphaville_turn_from_ints(e->pose.path_imat.f, 0x4000)),
                                          h));
    player_rot = alphaville_turn_then(
        player_rot, alphaville_turn_part(alphaville_turn_step(alphaville_turn_from_ints(b->pose.imat.f, 0x4000),
                                                              alphaville_turn_from_ints(e->pose.imat.f, 0x4000)),
                                         h));
    for (k = 0; k < 6; k++)
    {
        int d = fine_turn(*player_angle((PlayerState *)b, k), *player_angle((PlayerState *)e, k));

        if (d >= 0x300 || d <= -0x300)
            player_flipped = 1;
        player_angles[k] += h * d;
    }
}

static int player_round(double x)
{
    return fine_whole(x + 0.5);
}

/* What the game's step gives from the base with the controls as they
   are, into *e: the game's own functions on the record, which is left as
   it was. Not a hit's kick, which the game's step gives once. */
static void player_evaluate(PS *p, int kind, PlayerState *e)
{
    PlayerState now;
    int kick = p->flags & 0x1000;

    *e = player_base;
    if (kind != PLAYER_FULL)
        return;
    player_take(p, &now);
    player_put(p, &player_base);
    p->flags &= ~0x1000;
    BELLISSIMA(plr_update_attitude)(p);
    BELLISSIMA(plr_update_matrices)(p);
    p->flags |= kick;
    player_take(p, e);
    player_put(p, &now);
}

/* The part of a logic step past a whole time belongs to the game step
   that begins, but is stepped with what the logic step had: the controls
   read before the whole time, and, the game's frame's HUD not having run
   yet, the last game step's distance of the target from the sight
   (hud_target_screen_dist: plr_steer_2axis eases the controls by it).
   When the next share finds either changed, that part is stepped again
   with what it finds: every share of a game step has controls read
   within it and the HUD's last, as the game's step has, and a change of
   the controls that falls on a game step is the same in all of them. */
static int player_past, player_past_dist;
static double player_past_length;
static int player_past_held, player_past_mask, player_past_axes[4];

static void player_past_again(PS *p)
{
    PlayerState e;
    int k, same = hud_target_screen_dist == player_past_dist && pad_held == player_past_held &&
                  pad_axis_mask == player_past_mask;

    if (!player_past)
        return;
    player_past = 0;
    for (k = 0; k < 4; k++)
        same = same && pad_axes[k] == player_past_axes[k];
    if (player_shares != 1 || same || player_kind != PLAYER_FULL || player_kind_now() != PLAYER_FULL)
        return;
    player_evaluate(p, PLAYER_FULL, &e);
    player_shares_none();
    player_share(&e, PLAYER_FULL, player_past_length);
}

/* A logic step's share that the game's step does not run (one that
   completes no game step, or the part past a whole time). */
static void player_step(double h)
{
    PS *p = plr_actor;
    PlayerState now, e;
    int kind = player_kind_now();

    if (!player_on || !player_fine || h <= 0)
        return;
    player_take(p, &now);
    if (kind == PLAYER_NONE || !player_equal(&now, &player_base))
    {
        /* the phase changed, or the record is not what the game's step
           left: nothing is shared until its next step */
        player_on = 0;
        return;
    }
    player_past_again(p);
    player_evaluate(p, kind, &e);
    player_share(&e, kind, h);
}

/* The part past a whole time, after the game's step (fine_step_after). */
static void player_step_past(double h)
{
    int k;

    player_step(h);
    if (player_shares != 1)
        return;
    player_past = 1;
    player_past_dist = hud_target_screen_dist;
    player_past_length = h;
    player_past_held = pad_held;
    player_past_mask = pad_axis_mask;
    for (k = 0; k < 4; k++)
        player_past_axes[k] = pad_axes[k];
}

/* A step left to the game's turns the aircraft in the game's step at
   once, as on the console (a hit's kick, plr_update_attitude; the controls
   handed to the player at the flight's start): the aim it carries, the
   gun's lead mark and the target boxes, jumps with it (tests/aim.py). */
static void player_left_logged(void)
{
#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_log & ALPHAVILLE_LOG_AIM)
        printf("alphaville: aim: step %d: the player's aircraft %s\n", sys_frame_count,
               player_kicked ? "kicked by a hit" : "left to the game's step");
#endif
}

static void player_other(void)
{
    if (alphaville_player_first < 0)
        alphaville_player_first = sys_frame_count;
}

/* In the game's step, when its own functions have run for the player (the
   last share, in the record): the step's result. kind: what the game's
   step ran. */
static void player_whole(PS *p, int kind, const PlayerState *from)
{
    PlayerState e, s;
    double h = 1 - player_part;
    int k;

    player_whole_seen = 1;
    player_summed = 0;
    if (!player_on || player_shares == 0)
        return; /* one share: the game's step */
    player_take(p, &e);
    if (player_equal(from, &player_base))
        player_past_again(p);
    if (!player_equal(from, &player_base) || kind != player_kind || player_mixed || player_kicked)
    {
        alphaville_player_left++;
        player_left_logged();
        return;
    }
    if (player_alike && player_equal(&e, &player_first))
    {
        alphaville_player_same++;
        return;
    }
    player_share(&e, kind, h > 0 ? h : 0);
    if (player_mixed || (player_angled && player_flipped))
    {
        alphaville_player_left++;
        player_left_logged();
        player_other();
        return;
    }

    /* The shares' sum: what is no amount from the last share. */
    s = e;
    s.throttle = player_base.throttle + player_round(player_amounts[AMOUNT_THROTTLE]);
    s.ctl_roll = player_base.ctl_roll + player_round(player_amounts[AMOUNT_ROLL]);
    s.ctl_pitch = player_base.ctl_pitch + player_round(player_amounts[AMOUNT_PITCH]);
    s.ctl_yaw = player_base.ctl_yaw + player_round(player_amounts[AMOUNT_YAW]);
    s.brake = player_base.brake + player_round(player_amounts[AMOUNT_BRAKE]);
    s.f140 = player_base.f140 + player_round(player_amounts[AMOUNT_F140]);
    s.roll_defl = player_base.roll_defl + player_round(player_amounts[AMOUNT_ROLL_DEFL]);
    s.pitch_defl = player_base.pitch_defl + player_round(player_amounts[AMOUNT_PITCH_DEFL]);
    s.yaw_defl = player_base.yaw_defl + player_round(player_amounts[AMOUNT_YAW_DEFL]);
    s.burner = player_base.burner + player_round(player_amounts[AMOUNT_BURNER]);
    if (kind == PLAYER_FULL)
        s.pose.m.speed = s.throttle >> 9;
    player_put(p, &s);
    if (kind == PLAYER_FULL)
    {
        Motion *q = &p->m;

        if (player_angled)
        {
            /* the angles, and the matrices from them, as the game makes
               them (plr_update_matrices) */
            for (k = 0; k < 6; k++)
            {
                int *a = k < 3 ? &q->rot.pitch + k : &q->path.pitch + k - 3;

                *a = *player_angle(&player_base, k) + player_round(player_angles[k]);
                if (*a > 0x800)
                    *a -= 0x1000;
                else if (*a < -0x800)
                    *a += 0x1000;
            }
            mat_from_angles((int *)&q->rot, (int *)&p->imat, (short *)&p->mat);
            mat_from_angles((int *)&q->path, (int *)&p->path_imat, (short *)&p->path_mat);
        }
        else
        {
            /* the matrix turned, and its angles read back from it, as
               mat_rotate_local leaves them */
            alphaville_turn_to_ints(alphaville_turn_then(alphaville_turn_from_ints(player_base.pose.path_imat.f, 0x4000),
                                                         player_path),
                                    p->path_imat.f, 0x4000);
            mat_to_short(p->path_imat.f, (short *)&p->path_mat);
            mat_to_angles((short *)&p->path_mat, (int *)&q->path);
            p->imat = p->path_imat;
            p->mat = p->path_mat;
            q->rot = q->path;
        }
        obj_velocity_from_matrix(&p->path_mat, &q->vel.vx, q->speed);
    }
    /* the place stays where the step began, for the gun and the missiles;
       plr_update_ground moves it to where the shares' moves come to */
    player_target[0] = player_base.pose.m.pos.vx + player_round(player_moved[0]);
    player_target[1] = player_base.pose.m.pos.vy + player_round(player_moved[1]);
    player_target[2] = player_base.pose.m.pos.vz + player_round(player_moved[2]);
    player_summed = 1;
    alphaville_player_summed++;
    player_other();
}

static PlayerState player_entry; /* the record as the game's step found it */

void plr_update_attitude(PS *p)
{
    if (p == plr_actor)
    {
        /* Gunfire and missiles have landed. Terrain is tested later. */
        if (protected_hp > 0)
            p->hp = protected_hp;
        player_attitude = 1;
        player_kicked = (p->flags & 0x1000) != 0;
        player_take(p, &player_entry);
    }
    BELLISSIMA(plr_update_attitude)(p);
}

void plr_update_matrices(PS *p)
{
    BELLISSIMA(plr_update_matrices)(p);
    if (p == plr_actor && flt_phase == 1 && alphaville_cheats.rapid && ((pad_held | pad_pressed) & 0x800))
    {
        /* Both the launcher and its transform test the number in flight.
           Ignore the rail limit for this shot, preserving the real count
           for when each missile expires. Never fire into a full pool. */
        int i;

        for (i = 0; i < 16 && (wpn_missiles[i].flags & 0x100); i++)
            ;
        if (i < 16)
        {
            flying_missiles = p->missiles_out;
            p->missiles_out = 0;
            pad_pressed |= 0x800;
        }
        else
            pad_pressed &= ~0x800;
    }
    if (p == plr_actor && player_attitude)
    {
        player_attitude = 0;
        player_whole(p, PLAYER_FULL, &player_entry);
    }
}

/* Keep the player inside hud_phase_events' horizontal limits even if
   they keep flying straight after the boundary warning. */
static int flight_bound(int position)
{
    const int limit = 0x95000 << 11;

    return position > limit ? limit : position < -limit ? -limit : position;
}

void plr_update_ground(Actor *a, Motion *m)
{
    PS *p = (PS *)a;

    if (p == plr_actor)
    {
        if (!player_whole_seen)
        {
            /* the move alone */
            player_take(p, &player_entry);
            player_whole(p, PLAYER_MOVE, &player_entry);
        }
        if (player_summed)
        {
            p->m.pos.vx = player_target[0] - p->m.vel.vx;
            p->m.pos.vy = player_target[1] - p->m.vel.vy;
            p->m.pos.vz = player_target[2] - p->m.vel.vz;
            player_summed = 0;
        }
    }
    if (p == plr_actor && flt_phase == 1 && (alphaville_cheats.ground || alphaville_cheats.never_fail) && a->hp > 0)
    {
        int hp = a->hp, accel = a->accel;
        int flags = flt_mission_flags;

        /* Only the ground step uses this bit to kill the player above
           the ceiling or fail mission 16 on crossing its entry line. */
        if (alphaville_cheats.never_fail)
            flt_mission_flags &= ~0x400;
        BELLISSIMA(plr_update_ground)(a, m);
        flt_mission_flags = flags;
        if (alphaville_cheats.never_fail)
        {
            m->pos.vx = flight_bound(m->pos.vx);
            m->pos.vz = flight_bound(m->pos.vz);
        }
        if (a->hp == -1 && (a->accel & 4))
        {
            a->hp = hp;
            a->accel = accel;
            if (m->pos.vy >= a->ground_y)
                m->pos.vy = a->ground_y - 0x20000;
        }
    }
    else
        BELLISSIMA(plr_update_ground)(a, m);
}

/* The game's step has run (flt_update): the record it left is the base of
   the next game step's shares, when it ran the player's step and will
   again. */
static void player_seat(void)
{
    player_on = player_whole_seen && player_kind_now() != PLAYER_NONE;
    if (player_on)
        player_take(plr_actor, &player_base);
    player_shares_none();
    player_whole_seen = player_attitude = player_kicked = player_summed = player_past = 0;
}

int alphaville_player_shown(void)
{
    return player_shown();
}

/* Whether the frames are drawn with the player's aircraft as the logic
   has it now: the shares are being stepped. */
static int player_shown(void)
{
    return player_on && player_fine && !fine_stood && player_kind_now() != PLAYER_NONE;
}

/* --- The drawing */

static PlayerState player_drawn; /* the frame's */
static int player_drawn_any, player_in_record;
static double player_drawn_parts[6], player_drawn_place[3];

/* An angle in the game's whole units, -0x800 to 0x800, and what that
   drops of it. */
static int player_angle_whole(double a, double *part)
{
    int v = fine_whole(a);

    *part = a - v;
    return ((v + 0x800) & 0xFFF) - 0x800;
}

static void player_matrices(AlphavilleTurn q, S36 *wide, MATRIX *m, Angles *angles, double *parts)
{
    int f[9], k;
    double pitch, yaw, roll;

    alphaville_turn_to_ints(q, wide->f, 0x4000);
    alphaville_turn_to_ints(q, f, 0x1000);
    for (k = 0; k < 9; k++)
        m->m[k / 3][k % 3] = (short)f[k];
    alphaville_turn_angles(q, &pitch, &yaw, &roll);
    angles->pitch = player_angle_whole(pitch, &parts[0]);
    angles->yaw = player_angle_whole(yaw, &parts[1]);
    angles->roll = player_angle_whole(roll, &parts[2]);
}

/* For a frame (flt_main.c, poses_place): the player's record given the
   aircraft as the logic has it now, the shares so far from what the last
   game step left. Returns 0 when the player is not stepped so (the frame
   places it between its last two poses). parts, if given: what the
   attitude's whole angles drop (pitch, yaw, roll), for what is drawn from
   the angles. */
int alphaville_player_place(double *parts)
{
    PS *p = plr_actor;
    PlayerState *v = &player_drawn;
    int k;

    player_drawn_any = 0;
    if (parts)
        parts[0] = parts[1] = parts[2] = 0;
    if (!player_shown())
        return 0;
    if (player_shares == 0)
        return 1; /* at the whole time: the record itself */
    *v = player_newest;
    v->throttle = player_base.throttle + player_round(player_amounts[AMOUNT_THROTTLE]);
    v->ctl_roll = player_base.ctl_roll + player_round(player_amounts[AMOUNT_ROLL]);
    v->ctl_pitch = player_base.ctl_pitch + player_round(player_amounts[AMOUNT_PITCH]);
    v->ctl_yaw = player_base.ctl_yaw + player_round(player_amounts[AMOUNT_YAW]);
    v->brake = player_base.brake + player_round(player_amounts[AMOUNT_BRAKE]);
    v->f140 = player_base.f140 + player_round(player_amounts[AMOUNT_F140]);
    v->roll_defl = player_base.roll_defl + player_round(player_amounts[AMOUNT_ROLL_DEFL]);
    v->pitch_defl = player_base.pitch_defl + player_round(player_amounts[AMOUNT_PITCH_DEFL]);
    v->yaw_defl = player_base.yaw_defl + player_round(player_amounts[AMOUNT_YAW_DEFL]);
    v->burner = player_base.burner + player_round(player_amounts[AMOUNT_BURNER]);
    if (player_kind == PLAYER_FULL)
        v->pose.m.speed = v->throttle >> 9;
    for (k = 0; k < 3; k++)
    {
        player_drawn_place[k] = (&player_base.pose.m.pos.vx)[k] + player_moved[k];
        (&v->pose.m.pos.vx)[k] = fine_whole(player_drawn_place[k]);
    }
    if (player_kind == PLAYER_FULL)
    {
        player_matrices(alphaville_turn_then(alphaville_turn_from_ints(player_base.pose.imat.f, 0x4000), player_rot),
                        &v->pose.imat, &v->pose.mat, &v->pose.m.rot, &player_drawn_parts[0]);
        player_matrices(alphaville_turn_then(alphaville_turn_from_ints(player_base.pose.path_imat.f, 0x4000),
                                             player_path),
                        &v->pose.path_imat, &v->pose.path_mat, &v->pose.m.path, &player_drawn_parts[3]);
        if (parts)
        {
            parts[0] = player_drawn_parts[0];
            parts[1] = player_drawn_parts[1];
            parts[2] = player_drawn_parts[2];
        }
    }
    else
    {
        v->pose.imat = player_base.pose.imat;
        v->pose.path_imat = player_base.pose.path_imat;
        v->pose.mat = player_base.pose.mat;
        v->pose.path_mat = player_base.pose.path_mat;
        v->pose.m.rot = player_base.pose.m.rot;
        v->pose.m.path = player_base.pose.m.path;
    }
    player_put(p, v);
    player_drawn_any = player_in_record = 1;
    alphaville_player_placed++;
    return 1;
}

/* The frame's values in the record (1), or the game's back (0), as
   alphaville_fine_put for the things. */
void alphaville_player_put(int placed)
{
    if (!player_drawn_any || placed == player_in_record)
        return;
    player_put(plr_actor, placed ? &player_drawn : &player_base);
    player_in_record = placed;
}

/* A new frame: nothing is placed for it yet. */
static void player_unplaced(void)
{
    alphaville_player_put(0);
    player_drawn_any = 0;
}

/* For the HUD (hud_msg.c): the attitude's whole angles (pitch, yaw, roll)
   the frame's ladder, tapes and radar are drawn from, by one rule for
   every frame while the aircraft is on the clock: the logic's attitude,
   each angle to its nearest unit. A frame between is given those
   (alphaville_player_place); a game step's frame at its whole time draws
   the record itself, whose angles the game reads from its matrix, cut
   toward zero, and which differ from those by up to a unit for the same
   attitude: the ladder and the heading went a unit off and back at each
   game step, the ladder's lines a pixel. There the angles are the
   attitude the shares start from, its matrix in 16384ths, to the nearest.
   0 when the aircraft is not on the clock, or keeps its attitude as
   angles (the game's in every frame). fine[], the same with their
   fractions, each within half a unit of out[]'s: what the ladder and the
   tapes are placed by between the pixels (hud_draw.c). */
int alphaville_player_hud_angles(int out[3], double fine[3])
{
    double a[3], part;
    int k;

    if (!player_shown() || player_kind != PLAYER_FULL)
        return 0;
    if (player_drawn_any && player_in_record)
    {
        out[0] = plr_actor->m.rot.pitch;
        out[1] = plr_actor->m.rot.yaw;
        out[2] = plr_actor->m.rot.roll;
        for (k = 0; k < 3; k++)
            fine[k] = out[k] + (player_kind == PLAYER_FULL ? player_drawn_parts[k] : 0);
        return 1;
    }
    alphaville_turn_angles(alphaville_turn_from_ints(plr_actor->imat.f, 0x4000), &a[0], &a[1], &a[2]);
    for (k = 0; k < 3; k++)
    {
        out[k] = player_angle_whole(a[k], &part);
        fine[k] = out[k] + part;
    }
    return 1;
}

/* For a development build's log and the tests: the logic's time the
   player is drawn at, as the part of a game step past the last whole
   time (0 when the record itself is drawn); and the place with its
   fraction, and its attitude's angles with theirs. */
double alphaville_player_time(double place[3], double turn[3])
{
    const Angles *rot = &plr_actor->m.rot;
    int k;

    for (k = 0; k < 3; k++)
    {
        place[k] = player_drawn_any && player_in_record ? player_drawn_place[k]
                                                        : (double)(&plr_actor->m.pos.vx)[k];
        turn[k] = (&rot->pitch)[k] +
                  (player_drawn_any && player_in_record && player_kind == PLAYER_FULL ? player_drawn_parts[k] : 0);
    }
    return player_drawn_any && player_in_record ? player_part : 0;
}
