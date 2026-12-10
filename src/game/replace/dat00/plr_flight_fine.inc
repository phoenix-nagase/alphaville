/* Amounts per step, by the logic's clock (docs/architecture.md, "Amounts
   per step"; src/game/fine.h). Part of the port's plr_flight.c.

   flt_update, the game's step, moves the gun's rounds and the missiles
   itself and calls fx_sprite_update and fx_debris_update (19078.c) for the
   smoke, the explosions and the debris: each by an amount per step
   (Bellissima's PERFRAME(step) tags there). Here those are stepped by the
   clock: in every logic step each thing moves by the step's share of its
   amount, in finer units than the game's records hold (src/game/fine.h),
   and the game's own step, which still decides what hits, ends and is
   made, runs at the whole time between two parts of a logic step:

   - a logic step that completes no game step (alphaville_fine_logic, from
     flt_main.c before its frame is drawn): each thing moves by dt of its
     amount;
   - one that does (flt_update here): the things move up to the whole
     time, the game's step runs, each thing is seated at the game's record
     with the amount of the step that begins, and moves on by what the
     logic step holds past the whole time.

   What moves so:

   - a round: its place, by its velocity, and its age; it stands in the
     step that removes it (its age at its life);
   - a debris piece: its place by its velocity, gravity a gain of the
     downward velocity (0x744 a step), its two angles by its spin, and
     the life it has left;
   - a sprite of smoke or of an explosion: its age (the picture shown and
     its end), its fade, and for smoke its drift and its growth;
   - a missile: its place by the velocity of the step that begins and its
     angles by that step's turn, both worked out ahead, as the game will,
     with the game's own functions on a copy (missile_step), and its age.

   The ages and the life are these things' own counts of steps
   (PERFRAME(timer)): each begins on a game step, so the times the game
   tests them at (a round's life and the steps it can hit for, a missile's
   life and the steps it homes for, a piece's end) are whole times, where
   the game's step tests them; between, the count goes on with the clock
   and keeps its fraction here.

   Whether a thing has arrived, at the whole time, exactly where the game's
   step then puts it is counted (alphaville_fine_landed_count and
   alphaville_fine_off_count; a development build's --trace-fine writes
   each step): the rounds, the debris and the sprites always do, their amounts
   being the same all through a step; a missile does unless the game's
   step changes what it homes on before moving it (its target shot down or
   brought back in the same step), and is then seated where the game put
   it.

   The game's records keep the game's values, whole units at whole steps:
   the game plays as with steps of 1, state for state. The frames are drawn
   from the fine values (alphaville_fine_place): while the camera is
   placed between its last two poses the picture is a game step behind the
   logic, and each thing is drawn where its own fine state was then, the
   record given that for the drawing and the game's put back after
   (alphaville_fine_put). A thing made in the last game step is drawn where
   it was made. With the console's logic and frames drawn between
   (framerate=display) the clock's steps are the game's, and the same
   code places the things between their last two game steps.

   The replay after a mission and the title's demo step the sprites and
   the debris with the same functions, a recorded frame each game step
   (alphaville_fine_replay); those two kinds are stepped and drawn there
   the same way. */
#include "clock.h"
#include "fine.h"

/* The player's aircraft, stepped by the clock beside these
   (plr_flight_player.inc). */
static void player_step(double h);
static void player_step_past(double h);
static void player_seat(void);
static int player_shown(void);
static void player_unplaced(void);
static int player_fine; /* the logic's steps are shorter than the game's */

enum
{
    FINE_ROUNDS,
    FINE_MISSILES,
    FINE_DEBRIS,
    FINE_SPRITES,
    FINE_KINDS
};

#define FINE_MOST 64

static const int fine_slots[FINE_KINDS] = { 64, 16, 64, 32 };
static AlphavilleFine fine_things[FINE_KINDS][FINE_MOST];
/* What tells a thing from another in its slot: a round's and a missile's
   age, a piece's life, a sprite's age. */
static int fine_key[FINE_KINDS][FINE_MOST];

/* Things that arrived where the game's step put them, and that did not;
   the furthest of those, in the game's units. */
unsigned int alphaville_fine_landed_count[FINE_KINDS], alphaville_fine_off_count[FINE_KINDS];
double alphaville_fine_off_most[FINE_KINDS];

static int fine_owed;      /* the game steps the logic step under way has yet to run */
static int fine_past_num, fine_past_den; /* its part past the last of them */
static int fine_stepped;   /* the game's step ran since the poses were last kept */
static int fine_stood = 1; /* the last frame of the game ran no step (paused) */
static double fine_seated; /* the fine time of the last game step */
/* The things are at a whole time whose game step has not run yet: a
   logic step that completes none came to it all the same (the display's
   steps are not all one length, and the clock's fraction is rounded when
   their parts change). They wait there for the game's step. */
static int fine_arrived;

#ifdef ALPHAVILLE_DEVELOPMENT
static const char *const fine_names[FINE_KINDS] = { "round", "missile", "debris", "sprite" };

static int fine_logged(void)
{
    return alphaville_develop_fine_traced;
}

/* --trace-fine: each thing as the logic step leaves it. */
static void fine_log_all(void)
{
    int kind, i;

    if (!fine_logged())
        return;
    for (kind = 0; kind < FINE_KINDS; kind++)
    {
        for (i = 0; i < fine_slots[kind]; i++)
        {
            const AlphavilleFine *q = &fine_things[kind][i];

            if (q->live)
                alphaville_develop_fine("at", alphaville_fine_time(), fine_names[kind], i, q->n, q->at,
                                        q->rate);
        }
    }
}
#endif

static void fine_move_all(double part)
{
    int kind, i;

    alphaville_fine_advance(part);
    for (kind = 0; kind < FINE_KINDS; kind++)
    {
        for (i = 0; i < fine_slots[kind]; i++)
            alphaville_fine_move(&fine_things[kind][i]);
    }
}

/* Seats a thing at the game's record after the game's step: counted as
   arrived or not when it is the thing it was. */
static void fine_seat(int kind, int i, int same, int key, int n, const AlphavilleFineSeat *v)
{
    AlphavilleFine *q = &fine_things[kind][i];
    int values[ALPHAVILLE_FINE_VALUES], k;

    same = same && q->live;
    for (k = 0; k < n; k++)
        values[k] = v[k].at;
    if (same)
    {
        double error;

        if (alphaville_fine_landed(q, values, &error))
            alphaville_fine_landed_count[kind]++;
        else
        {
            alphaville_fine_off_count[kind]++;
            if (error > alphaville_fine_off_most[kind])
                alphaville_fine_off_most[kind] = error;
        }
    }
#ifdef ALPHAVILLE_DEVELOPMENT
    if (fine_logged())
    {
        double at[ALPHAVILLE_FINE_VALUES], step[ALPHAVILLE_FINE_VALUES];

        if (same)
            alphaville_develop_fine("arrived", alphaville_fine_time(), fine_names[kind], i, q->n, q->at,
                                    q->rate);
        for (k = 0; k < n; k++)
        {
            at[k] = v[k].at;
            step[k] = v[k].step;
        }
        alphaville_develop_fine(same ? "seated" : "made", alphaville_fine_time(), fine_names[kind], i, n,
                                at, step);
    }
#endif
    alphaville_fine_seat(q, same, n, v);
    fine_key[kind][i] = key;
}

static AlphavilleFineSeat fine_value(int at, int step)
{
    AlphavilleFineSeat v = { 0 };

    v.at = at;
    v.step = step;
    return v;
}

static AlphavilleFineSeat fine_angle(int at, int step)
{
    AlphavilleFineSeat v = fine_value(at, step);

    v.wrap = 0x1000;
    return v;
}

static void rounds_seat(void)
{
    int i;

    for (i = 0; i < fine_slots[FINE_ROUNDS]; i++)
    {
        const Bullet *r = &((const Bullet *)wpn_bullets)[i];
        AlphavilleFineSeat v[4];
        /* at its life it stands a step, and the next removes it */
        int flies = r->age < r->life;

        if (!(r->flags & 0x100))
        {
            alphaville_fine_drop(&fine_things[FINE_ROUNDS][i]);
            continue;
        }
        v[0] = fine_value(r->x, flies ? r->vel_x : 0);
        v[1] = fine_value(r->y, flies ? r->vel_y : 0);
        v[2] = fine_value(r->z, flies ? r->vel_z : 0);
        v[3] = fine_value(r->age, flies);
        fine_seat(FINE_ROUNDS, i, r->age == fine_key[FINE_ROUNDS][i] + 1, r->age, 4, v);
    }
}

/* An angle's turn from a to b, the short way. */
static int fine_turn(int a, int b)
{
    return ((b - a + 0x800) & 0xFFF) - 0x800;
}

/* The missile's next step, as flt_update will take it from what the game
   step just run left: the turn toward its target while it homes (at most
   7 angle units on each axis), then the velocity along its nose from its
   speed. With the game's own functions, on a copy. */
static void missile_step(const Missile *b, AlphavilleFineSeat v[7])
{
    Missile m = *b;
    short sp[2];
    int k = m.target;

    if (m.age < m.life)
    {
        if (k >= 0 && obj_table[k]->hp > 0 && m.age >= m.guide_from && m.age < m.guide_until)
        {
            vec_local_angles(&m.rot.pitch, (int *)&m, &obj_table[k]->m.pos.vx, sp);
            m.rot_rate.pitch = sp[0] > 7 ? 7 : sp[0] < -7 ? -7 : sp[0];
            m.rot_rate.yaw = sp[1] > 7 ? 7 : sp[1] < -7 ? -7 : sp[1];
            m.rot_rate.roll = 0;
            obj_turn(&m.rot.pitch, &m.rot_rate.pitch);
        }
        obj_velocity_from_angles(&m);
    }
    else
        m.vel.vx = m.vel.vy = m.vel.vz = 0;
    v[0] = fine_value(b->pos.vx, m.vel.vx);
    v[1] = fine_value(b->pos.vy, m.vel.vy);
    v[2] = fine_value(b->pos.vz, m.vel.vz);
    v[3] = fine_angle(b->rot.pitch, fine_turn(b->rot.pitch, m.rot.pitch));
    v[4] = fine_angle(b->rot.yaw, fine_turn(b->rot.yaw, m.rot.yaw));
    v[5] = fine_angle(b->rot.roll, fine_turn(b->rot.roll, m.rot.roll));
    v[6] = fine_value(b->age, b->age < b->life);
}

static void missiles_seat(void)
{
    int i;

    for (i = 0; i < fine_slots[FINE_MISSILES]; i++)
    {
        const Missile *b = &wpn_missiles[i];
        AlphavilleFineSeat v[7];

        if (!(b->flags & 0x100))
        {
            alphaville_fine_drop(&fine_things[FINE_MISSILES][i]);
            continue;
        }
        missile_step(b, v);
        fine_seat(FINE_MISSILES, i, b->age == fine_key[FINE_MISSILES][i] + 1, b->age, 7, v);
    }
}

static void debris_seat(void)
{
    int i;

    for (i = 0; i < fine_slots[FINE_DEBRIS]; i++)
    {
        const FxDebris *d = &fx_debris[i];
        AlphavilleFineSeat v[6];
        int moves = !(d->flags & 0x40000000), spins = !(d->flags & 0x10000000);

        if (!(d->flags & 0x100))
        {
            alphaville_fine_drop(&fine_things[FINE_DEBRIS][i]);
            continue;
        }
        v[0] = fine_value(d->x, moves ? d->vx : 0);
        v[1] = fine_value(d->y, moves ? d->vy : 0);
        v[2] = fine_value(d->z, moves ? d->vz : 0);
        /* gravity: the game adds it to the velocity after moving by it */
        if (moves && !(d->flags & 0x20000000))
            v[1].gain = 0x744;
        v[3] = fine_angle(d->angle1, spins ? 0x20 + ((i & 3) << 5) : 0);
        v[4] = fine_angle(d->angle2, spins && (i & 1) ? 0x40 : 0);
        v[5] = fine_value(d->life, -d->rate);
        fine_seat(FINE_DEBRIS, i, d->life == fine_key[FINE_DEBRIS][i] - d->rate, d->life, 6, v);
    }
}

enum
{
    SPRITE_AGE = 3,
    SPRITE_FADE,
    SPRITE_RADIUS
};

static void sprites_seat(void)
{
    int i;

    for (i = 0; i < fine_slots[FINE_SPRITES]; i++)
    {
        const FxSprite *s = &((const FxSprite *)fx_sprites)[i];
        AlphavilleFineSeat v[6];
        int smoke = (s->flags & 0xF) == 1;
        int drifts = smoke && (s->mode & 0x100);

        /* the player's shadow (3) is put under the aircraft each frame */
        if (!(s->flags & 0x100) || (s->flags & 0xF) == 3)
        {
            alphaville_fine_drop(&fine_things[FINE_SPRITES][i]);
            continue;
        }
        v[0] = fine_value(s->x, drifts ? 0x2000 : 0);
        v[1] = fine_value(s->y, drifts ? -0x8000 : 0);
        v[2] = fine_value(s->z, drifts ? 0x2000 : 0);
        v[SPRITE_AGE] = fine_value(s->age, s->age_step);
        /* the fade goes down to 0 and stays */
        v[SPRITE_FADE] = fine_value(s->fade, -s->fade_step);
        v[SPRITE_FADE].limited = s->fade_step != 0;
        v[SPRITE_FADE].limit = 0;
        v[SPRITE_RADIUS] = fine_value(s->radius, smoke && (s->mode & 0x200) ? s->grow : 0);
        fine_seat(FINE_SPRITES, i, s->age_step && s->age == fine_key[FINE_SPRITES][i] + s->age_step,
                  s->age, 6, v);
    }
}

/* --- The logic's steps */

/* A logic step has begun (flt_main.c, after alphaville_clock_begin, which
   returned `whole`). One that completes no game step moves the things by
   its length; one that does leaves it to flt_update, around the game's
   step. Not while the game stands (paused). */
void alphaville_fine_logic(int whole)
{
    int num, den;

    alphaville_clock_dt(&num, &den);
    player_fine = num < den;
    fine_owed = whole;
    alphaville_clock_past(&fine_past_num, &fine_past_den);
    if (whole || fine_stood || sys_paused || fine_arrived)
        return;
    {
        double part = (double)num / den, left = alphaville_fine_left();

        if (part > left - 1e-9)
        {
            fine_arrived = 1;
            part = left;
        }
        fine_move_all(part);
        player_step(part);
    }
#ifdef ALPHAVILLE_DEVELOPMENT
    fine_log_all();
#endif
}

void alphaville_fine_put(int placed);

/* Before the game's step: the things move up to the whole time. */
static void fine_step_before(void)
{
    /* the game steps its own records */
    alphaville_fine_put(0);
    if (!fine_arrived)
        fine_move_all(alphaville_fine_left());
    fine_arrived = 0;
}

/* After it, the things seated: they move on by what the logic step holds
   past the whole time. */
static void fine_step_after(void)
{
    fine_seated = alphaville_fine_time();
    fine_stepped = 1;
    if (fine_owed > 0)
        fine_owed--;
    if (fine_owed == 0 && fine_past_num > 0)
    {
        /* the logic step goes on past the whole time */
        fine_move_all((double)fine_past_num / fine_past_den);
        player_step_past((double)fine_past_num / fine_past_den);
        fine_past_num = 0;
#ifdef ALPHAVILLE_DEVELOPMENT
        fine_log_all();
#endif
    }
}

int flt_update(void)
{
    fine_step_before();
    BELLISSIMA(flt_update)();
    rounds_seat();
    missiles_seat();
    debris_seat();
    sprites_seat();
    player_seat();
    fine_step_after();
    return 0;
}

/* A recording's frame (demo_replay.c, demo_replay_load_frame: the replay
   after a mission and the title's demo): the game steps the sprites and
   the debris there as in the flight, and makes those the frame recorded;
   the rounds and the missiles it loads from the recording, their places
   alone (flt_main.c finds them in the frame before). */
void alphaville_fine_replay(void (*load)(void))
{
    int i;

    fine_step_before();
    load();
    for (i = 0; i < fine_slots[FINE_ROUNDS]; i++)
        alphaville_fine_drop(&fine_things[FINE_ROUNDS][i]);
    for (i = 0; i < fine_slots[FINE_MISSILES]; i++)
        alphaville_fine_drop(&fine_things[FINE_MISSILES][i]);
    debris_seat();
    sprites_seat();
    fine_step_after();
}

/* A frame of the game is drawn, and its poses kept (flt_main.c): whether
   the game's step ran for it. */
void alphaville_fine_kept(void)
{
    fine_stood = !fine_stepped;
    fine_stepped = 0;
}

/* --- The drawing */

typedef struct
{
    int pos[3];
    int more[3]; /* a missile's angles; a piece's two; a sprite's age, fade and radius */
} FinePlace;

static FinePlace fine_game[FINE_KINDS][FINE_MOST], fine_drawn[FINE_KINDS][FINE_MOST];
static SVECTOR fine_corners[2][32][8]; /* a sprite's, the game's and the frame's */
static unsigned char fine_placed[FINE_KINDS][FINE_MOST];
static int fine_placed_any; /* some are placed for the frame being drawn */
static int fine_in_records; /* the records hold the frame's values */

/* The record's values, into *p; or *p's into the record. */
static void fine_record(int kind, int i, FinePlace *p, SVECTOR *corners, int put)
{
#define VALUE(field, v) \
    do \
    { \
        if (put) \
            (field) = (v); \
        else \
            (v) = (field); \
    } while (0)
    int k;

    switch (kind)
    {
    case FINE_ROUNDS:
    {
        Bullet *r = &((Bullet *)wpn_bullets)[i];

        VALUE(r->x, p->pos[0]);
        VALUE(r->y, p->pos[1]);
        VALUE(r->z, p->pos[2]);
        break;
    }
    case FINE_MISSILES:
    {
        Missile *b = &wpn_missiles[i];

        VALUE(b->pos.vx, p->pos[0]);
        VALUE(b->pos.vy, p->pos[1]);
        VALUE(b->pos.vz, p->pos[2]);
        VALUE(b->rot.pitch, p->more[0]);
        VALUE(b->rot.yaw, p->more[1]);
        VALUE(b->rot.roll, p->more[2]);
        break;
    }
    case FINE_DEBRIS:
    {
        FxDebris *d = &fx_debris[i];

        VALUE(d->x, p->pos[0]);
        VALUE(d->y, p->pos[1]);
        VALUE(d->z, p->pos[2]);
        VALUE(d->angle1, p->more[0]);
        VALUE(d->angle2, p->more[1]);
        break;
    }
    default:
    {
        FxSprite *s = &((FxSprite *)fx_sprites)[i];

        VALUE(s->x, p->pos[0]);
        VALUE(s->y, p->pos[1]);
        VALUE(s->z, p->pos[2]);
        VALUE(s->age, p->more[0]);
        VALUE(s->fade, p->more[1]);
        VALUE(s->radius, p->more[2]);
        for (k = 0; k < 8; k++)
            VALUE(s->v[k], corners[k]);
        break;
    }
    }
#undef VALUE
}

/* A smoke sprite's corners from its age and its radius, as
   fx_sprite_update leaves them each step: turned with the age (mode
   0x400), or grown with the radius (0x200). */
static void sprite_corners(const FxSprite *p, int age, int radius, SVECTOR *v)
{
    if (p->mode & 0x400)
    {
        int s = rcos(age << 4) * radius, co = rsin(age << 4) * radius;
        short a = s >> 20, b = s >> 18, e = co >> 20, g = co >> 18;

        v[1].vy = v[0].vx = -a;
        v[2].vy = v[3].vx = a;
        v[5].vy = v[4].vx = -b;
        v[6].vy = v[7].vx = b;
        v[2].vx = v[0].vy = -e;
        v[1].vx = v[3].vy = e;
        v[6].vx = v[4].vy = -g;
        v[5].vx = v[7].vy = g;
    }
    else if (p->mode & 0x200)
    {
        short a = -(radius >> 8), b = (unsigned)radius >> 8;
        short c = (unsigned)radius >> 6, d = -(radius >> 6);

        v[1].vy = v[0].vy = v[2].vx = v[0].vx = a;
        v[3].vy = v[2].vy = v[3].vx = v[1].vx = b;
        v[7].vy = v[6].vy = v[7].vx = v[5].vx = c;
        v[5].vy = v[4].vy = v[6].vx = v[4].vx = d;
    }
}

/* A value in the game's whole units, rounded down as its shifts do. */
static int fine_whole(double x)
{
    int i = (int)x;

    return i > x ? i - 1 : i;
}

/* An angle as the game keeps a missile's: -0x800 to 0x800. */
static int fine_angle_of(double a)
{
    int v = fine_whole(a);

    return ((v + 0x800) & 0xFFF) - 0x800;
}

/* A new frame is drawn: nothing is placed for it yet. */
static void fine_unplaced(void)
{
    alphaville_fine_put(0);
    fine_placed_any = 0;
}

void alphaville_fine_unplaced(void)
{
    fine_unplaced();
    player_unplaced();
}

/* For a frame drawn share (of 4096) of the way from the game step before
   the last to the last (flt_main.c, things_place): each thing where its
   fine state was a game step before the time the logic has come to. The
   rounds and the missiles are counted, as placed (between) or drawn where
   the game has them (newest: made in the last step), and the debris and
   the sprites as the effects. In a recording's
   frames (things_place_replayed) the sprites and the debris alone are
   here. */
void alphaville_fine_place(int share, unsigned int *between, unsigned int *newest,
                           unsigned int *effects_between, unsigned int *effects_newest)
{
    double past = alphaville_fine_time() - fine_seated;
    double time = fine_seated - 1.0 + (past > share / 4096.0 ? past : share / 4096.0);
    int kind, i;

    /* with the player's aircraft, and the camera that follows it, drawn as
       the logic has them now: these too */
    if (player_shown())
        time = alphaville_fine_time();
    fine_unplaced();
    if (fine_stood || !wpn_bullets || !wpn_missiles || !fx_debris || !fx_sprites)
        return;
    for (kind = 0; kind < FINE_KINDS; kind++)
    {
        for (i = 0; i < fine_slots[kind]; i++)
        {
            const AlphavilleFine *q = &fine_things[kind][i];
            FinePlace *p = &fine_drawn[kind][i];
            double v[ALPHAVILLE_FINE_VALUES];
            int k, kept;

            fine_placed[kind][i] = 0;
            if (!q->live)
                continue;
            kept = alphaville_fine_at(q, time, v);
            if (kind <= FINE_MISSILES)
                ++*(kept ? between : newest);
            else
                ++*(kept ? effects_between : effects_newest);
#ifdef ALPHAVILLE_DEVELOPMENT
            if (fine_logged() && (alphaville_develop_log & ALPHAVILLE_LOG_PLACED))
                alphaville_develop_fine(kept ? "drawn" : "drawn-new", time, fine_names[kind], i, q->n, v,
                                        q->rate);
#endif
            fine_record(kind, i, &fine_game[kind][i], kind == FINE_SPRITES ? fine_corners[0][i] : NULL, 0);
            for (k = 0; k < 3; k++)
                p->pos[k] = fine_whole(v[k]);
            switch (kind)
            {
            case FINE_MISSILES:
                for (k = 0; k < 3; k++)
                    p->more[k] = fine_angle_of(v[3 + k]);
                break;
            case FINE_DEBRIS:
                /* as the game wraps them: under 0x1000 */
                for (k = 0; k < 2; k++)
                {
                    p->more[k] = fine_whole(v[3 + k]);
                    while (p->more[k] >= 0x1000)
                        p->more[k] -= 0x1000;
                }
                break;
            case FINE_SPRITES:
            {
                const FxSprite *s = &((const FxSprite *)fx_sprites)[i];

                for (k = 0; k < 3; k++)
                    p->more[k] = fine_whole(v[3 + k]);
                /* never past its last picture */
                if (s->lifetime && p->more[0] >= s->lifetime)
                    p->more[0] = s->lifetime - 1;
                for (k = 0; k < 8; k++)
                    fine_corners[1][i][k] = s->v[k];
                if ((s->flags & 0xF) == 1)
                    sprite_corners(s, p->more[0], p->more[2], fine_corners[1][i]);
                break;
            }
            }
            fine_placed[kind][i] = 1;
            fine_placed_any = 1;
        }
    }
    alphaville_fine_put(1);
}

/* The frame's values in the records (1), or the game's back (0): around
   what runs with the game's newest while a frame is drawn (the HUD), and
   after the drawing (flt_main.c, poses_put). */
void alphaville_fine_put(int placed)
{
    int kind, i;

    if (!fine_placed_any || placed == fine_in_records)
        return;
    for (kind = 0; kind < FINE_KINDS; kind++)
    {
        for (i = 0; i < fine_slots[kind]; i++)
        {
            if (fine_placed[kind][i])
                fine_record(kind, i, placed ? &fine_drawn[kind][i] : &fine_game[kind][i],
                            kind == FINE_SPRITES ? fine_corners[placed][i] : NULL, 1);
        }
    }
    fine_in_records = placed;
}
