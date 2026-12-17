/* Amounts per step, by the logic's clock (docs/architecture.md, "Amounts
   per step"; src/game/fine.h). Part of the port's plr_flight.c.

   flt_update, the game's step, moves the gun's rounds and the missiles
   itself and calls fx_sprite_update and fx_debris_update (fx_spawn.c) for the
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
static int player_fine; /* the logic's steps are shorter than the game's, or the display's */
extern int alphaville_logic_short; /* flt_main.c */
/* The other actors' arrivals, counted apart: the place and the attitude. */
static void actor_landed(int i, const AlphavilleFine *q, const int *values);

enum
{
    FINE_ROUNDS,
    FINE_MISSILES,
    FINE_DEBRIS,
    FINE_SPRITES,
    FINE_ACTORS,
    FINE_KINDS
};

#define FINE_MOST 64

static const int fine_slots[FINE_KINDS] = { 64, 16, 64, 32, 64 };
AlphavilleFine alphaville_fine_things[FINE_KINDS][FINE_MOST]; /* one for every release (replace.h) */
/* What tells a thing from another in its slot: a round's and a missile's
   age, a piece's life, a sprite's age, an actor's model. */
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
static const char *const fine_names[FINE_KINDS] = { "round", "missile", "debris", "sprite", "actor" };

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
            const AlphavilleFine *q = &alphaville_fine_things[kind][i];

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
            alphaville_fine_move(&alphaville_fine_things[kind][i]);
    }
}

/* Seats a thing at the game's record after the game's step: counted as
   arrived or not when it is the thing it was. */
static void fine_seat(int kind, int i, int same, int key, int n, const AlphavilleFineSeat *v)
{
    AlphavilleFine *q = &alphaville_fine_things[kind][i];
    int values[ALPHAVILLE_FINE_VALUES], k;

    same = same && q->live;
    for (k = 0; k < n; k++)
        values[k] = v[k].at;
    if (same && kind == FINE_ACTORS)
        actor_landed(i, q, values);
    else if (same)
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
            alphaville_fine_drop(&alphaville_fine_things[FINE_ROUNDS][i]);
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
   speed. With the game's own functions, on a copy.

   A step that will hit (the game's test, before the move: the target
   nearer than the missile flies in a step, and dead ahead) ends with the
   missile gone and an explosion where the target was as the step began
   (the missiles are stepped before the actors move): the missile is
   stepped toward that place, so the frames between draw it closing in on
   its target to meet it there, rather than flying on past it for the
   rest of the step, as its velocity would take it (mission 25, half
   steps: drawn 0.94 of the step's closing from its target, past it, half
   a step before the explosion). */
unsigned int alphaville_missile_hits; /* steps of a missile that hits, counted */

static void missile_step(const Missile *b, AlphavilleFineSeat v[7])
{
    Missile m = *b;
    short sp[2];
    int k = m.target, hits = 0;

    if (m.age < m.life)
    {
        if (k >= 0 && obj_table[k]->hp > 0 && m.age >= m.guide_from && m.age < m.guide_until)
        {
            int r = vec_local_angles(&m.rot.pitch, (int *)&m, &obj_table[k]->m.pos.vx, sp);

            m.rot_rate.pitch = sp[0] > 7 ? 7 : sp[0] < -7 ? -7 : sp[0];
            m.rot_rate.yaw = sp[1] > 7 ? 7 : sp[1] < -7 ? -7 : sp[1];
            m.rot_rate.roll = 0;
            hits = r < (m.speed >> 11) && abs(m.rot_rate.pitch) < 0x24 && abs(m.rot_rate.yaw) < 0x24;
            obj_turn(&m.rot.pitch, &m.rot_rate.pitch);
        }
        obj_velocity_from_angles(&m);
        if (hits)
        {
            m.vel.vx = obj_table[k]->m.pos.vx - b->pos.vx;
            m.vel.vy = obj_table[k]->m.pos.vy - b->pos.vy;
            m.vel.vz = obj_table[k]->m.pos.vz - b->pos.vz;
            alphaville_missile_hits++;
        }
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
            alphaville_fine_drop(&alphaville_fine_things[FINE_MISSILES][i]);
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
            alphaville_fine_drop(&alphaville_fine_things[FINE_DEBRIS][i]);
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
            alphaville_fine_drop(&alphaville_fine_things[FINE_SPRITES][i]);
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

/* --- The other actors (obj_table, from 1): the other aircraft, the
   ground's units and the ships

   The game's step decides for each (ai_update, ai_steer.c: ai_air_update or
   ai_surface_update, ai_air.c), on the game's steps: its state, its
   maneuver and the turn it makes, what it fires, from the state the step
   before left, the others' places and the BIOS's random numbers, on the
   periods its count picks (the bearing to the player one step in 16, the
   target looked at again every 10th or 20th). That stays the game's. What
   it moves by is an amount per step, shared among the logic steps here:

   - its place: an aircraft's step begins with the move by the velocity
     the step before left (obj_move: PERFRAME(step)), so from a whole time
     to the next it moves by the record's velocity, and arrives where the
     game's step puts it; a unit on the ground or the water by its own
     (obj_move_xz, its speed not 0), one attached to another (a ship's
     part, parent) by that one's. An actor asleep (no AI, or too far from
     the player: ai_update) stands;
   - its attitude: the turn of a step is the decision of that step (the
     rates the maneuver sets and the angles it moves), which comes only
     with the game's step at the next whole time. It is taken to be the
     turn of the step before, the same rates going on: an aircraft's
     maneuver moves its rates by 2 angle units a step, mostly. At the
     whole time the logic has the attitude a step's change of the turn
     from the record (counted: alphaville_actor_turn_landed, _off); the
     frames draw it from there and give the difference back over the game
     step that begins (actor_catch), so that the picture does not jump by
     it. A place that does not arrive (another move of the game's: a
     respawn, a scripted placement, a unit put on the ground) is given
     back the same way, and one off by more than ACTOR_CUT (and an
     attitude by more than an eighth of a turn) is a cut: drawn where the
     record is. */

/* Further off than this, an actor's place at a whole time is a cut (some
   eight steps of an aircraft's flight at its cruise). */
#define ACTOR_CUT 0x100000
#define ACTOR_TURN_CUT 0x200

static int actor_rot[FINE_MOST][3], actor_pos[FINE_MOST][3]; /* the record's at the last seat */
static int actor_vel[FINE_MOST][3]; /* an aircraft's velocity there, which its next step moves it by */
static unsigned char actor_was[FINE_MOST];
static double actor_catch[FINE_MOST][6]; /* the logic's values at the whole time less the record's */
/* Arrivals of the actors' places and attitudes where the game's step put
   them, and those off (the furthest, in the game's units). */
unsigned int alphaville_actor_place_landed, alphaville_actor_place_off;
unsigned int alphaville_actor_turn_landed, alphaville_actor_turn_off;
double alphaville_actor_place_most, alphaville_actor_turn_most;
/* Frames' actors drawn from the logic, and the map's objects placed on
   them. */
unsigned int alphaville_actors_drawn, alphaville_mapobjs_drawn;

/* (No <math.h> here: its inline functions are flt_main.c's, the game's
   units being built with the old inline rules.) */
static double fine_abs(double d)
{
    return d < 0 ? -d : d;
}

/* A difference of two values the short way round, for one kept modulo
   wrap. */
static double fine_short(double d, int wrap)
{
    while (wrap && d > wrap / 2.0)
        d -= wrap;
    while (wrap && d < -wrap / 2.0)
        d += wrap;
    return d;
}

static void actor_landed(int i, const AlphavilleFine *q, const int *values)
{
    double place = 0, turn = 0;
    int k;

    for (k = 0; k < 6; k++)
    {
        double d = fine_abs(fine_short(q->at[k] - values[k], q->wrap[k]));

        if (k < 3 && d > place)
            place = d;
        if (k >= 3 && d > turn)
            turn = d;
    }
    if (place < 0.5)
        alphaville_actor_place_landed++;
    else
    {
        alphaville_actor_place_off++;
        if (place > alphaville_actor_place_most)
            alphaville_actor_place_most = place;
    }
    if (turn < 0.5)
        alphaville_actor_turn_landed++;
    else
    {
        alphaville_actor_turn_off++;
        if (turn > alphaville_actor_turn_most)
            alphaville_actor_turn_most = turn;
    }
    if (place < 0.5 && turn < 0.5)
        alphaville_fine_landed_count[FINE_ACTORS]++;
    else
    {
        alphaville_fine_off_count[FINE_ACTORS]++;
        if (place > alphaville_fine_off_most[FINE_ACTORS])
            alphaville_fine_off_most[FINE_ACTORS] = place;
    }
    (void)i;
}

/* Whether the game's next step runs the actor's own (ai_update): it is
   awake, with an AI that does not put it to sleep for its distance. */
static int actor_moves(const Actor *o)
{
    if (flt_phase == 0x40 || (o->flags & 0x300) != 0x300 || o->c88 == 0)
        return 0;
    if ((o->c88 == 1 && o->plr_dist > 0xFFFF) || (o->c88 == 3 && o->plr_dist > 0x88B8))
        return 0;
    return 1;
}

/* Its place's move in the game step that begins. */
static void actor_move(int i, int depth, int out[3])
{
    const Actor *o = obj_table[i];
    int k;

    out[0] = out[1] = out[2] = 0;
    if (!actor_moves(o))
        return;
    if (o->flags & 1)
    {
        /* obj_move, first in ai_air_update; and what else the step before
           moved it by goes on (a script's: mission 27's aircraft that
           rise with no velocity) */
        out[0] = o->m.vel.vx;
        out[1] = o->m.vel.vy;
        out[2] = o->m.vel.vz;
        if (actor_was[i])
        {
            int more[3];

            for (k = 0; k < 3; k++)
                more[k] = (&o->m.pos.vx)[k] - actor_pos[i][k] - actor_vel[i][k];
            if (abs(more[0]) <= ACTOR_CUT && abs(more[1]) <= ACTOR_CUT && abs(more[2]) <= ACTOR_CUT)
                for (k = 0; k < 3; k++)
                    out[k] += more[k];
        }
        return;
    }
    if (o->parent != 0)
    {
        /* placed from the one it is attached to (its velocity is the
           offset from it) */
        int p = o->parent;

        if (depth < 4 && p > 0 && p < 0x40 && obj_table[p])
        {
            actor_move(p, depth + 1, out);
            /* and its own move from it in the step before goes on (a
               part that rises from its parent: mission 27's) */
            if (actor_was[i] && actor_was[p])
            {
                int rel[3];

                for (k = 0; k < 3; k++)
                    rel[k] = ((&o->m.pos.vx)[k] - actor_pos[i][k]) - ((&obj_table[p]->m.pos.vx)[k] - actor_pos[p][k]);
                if (abs(rel[0]) <= ACTOR_CUT && abs(rel[1]) <= ACTOR_CUT && abs(rel[2]) <= ACTOR_CUT)
                    for (k = 0; k < 3; k++)
                        out[k] += rel[k];
            }
        }
        return;
    }
    /* what the step before moved it by goes on (its script's moves, a
       height put on the ground), but for obj_move_xz's, by its velocity */
    if (actor_was[i])
    {
        for (k = 0; k < 3; k++)
            out[k] = (&o->m.pos.vx)[k] - actor_pos[i][k];
        if (abs(out[0]) > ACTOR_CUT || abs(out[1]) > ACTOR_CUT || abs(out[2]) > ACTOR_CUT)
            out[0] = out[1] = out[2] = 0;
    }
    if (o->m.speed != 0)
    {
        out[0] = o->m.vel.vx;
        out[2] = o->m.vel.vz;
    }
}

static void actors_seat(void)
{
    static int moved[FINE_MOST][3];
    int i, k;

    /* the moves first: an attached one's from its parent's last place */
    for (i = 1; i < fine_slots[FINE_ACTORS]; i++)
    {
        if (obj_table[i] && (obj_table[i]->flags & 0x500) == 0x500)
            actor_move(i, 0, moved[i]);
    }
    for (i = 1; i < fine_slots[FINE_ACTORS]; i++)
    {
        const Actor *o = obj_table[i];
        AlphavilleFine *q = &alphaville_fine_things[FINE_ACTORS][i];
        AlphavilleFineSeat v[6];
        int rot[3], *move = moved[i], same, moves;

        if (!o || (o->flags & 0x500) != 0x500)
        {
            alphaville_fine_drop(q);
            actor_was[i] = 0;
            continue;
        }
        rot[0] = o->m.rot.pitch;
        rot[1] = o->m.rot.yaw;
        rot[2] = o->m.rot.roll;
        moves = actor_moves(o);
        same = actor_was[i] && q->live && fine_key[FINE_ACTORS][i] == o->model;
        for (k = 0; k < 6 && same; k++)
        {
            double d = fine_short(q->at[k] - (k < 3 ? (&o->m.pos.vx)[k] : rot[k - 3]), k < 3 ? 0 : 0x1000);

            if (fine_abs(d) > (k < 3 ? ACTOR_CUT : ACTOR_TURN_CUT))
                same = 0;
            actor_catch[i][k] = d;
        }
        if (!same)
        {
            for (k = 0; k < 6; k++)
                actor_catch[i][k] = 0;
        }
        for (k = 0; k < 3; k++)
        {
            v[k] = fine_value((&o->m.pos.vx)[k], move[k]);
            /* the turn of the step before goes on */
            v[3 + k] = fine_angle(rot[k], moves && same ? fine_turn(actor_rot[i][k], rot[k]) : 0);
        }
        for (k = 0; k < 3; k++)
        {
            actor_rot[i][k] = rot[k];
            actor_pos[i][k] = (&o->m.pos.vx)[k];
            actor_vel[i][k] = (&o->m.vel.vx)[k];
        }
        fine_seat(FINE_ACTORS, i, same, o->model, 6, v);
        actor_was[i] = 1;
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
    player_fine = alphaville_logic_short;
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
    int pressed = pad_pressed;
    int unlimited = flt_phase == 1 && alphaville_cheats.missiles;
    int stock = 0;

    fine_step_before();
    protected_hp = flt_phase == 1 && (alphaville_cheats.health || alphaville_cheats.never_fail)
                       ? plr_actor->hp : 0;
    flying_missiles = 0;
    if (unlimited)
    {
        /* Keep at least one full set of rails, even if enabled at zero. */
        if (plr_actor->missiles < plr_actor->missile_rails)
            plr_actor->missiles = plr_actor->missile_rails;
        stock = plr_actor->missiles;
    }
    BELLISSIMA(flt_update)();
    if (unlimited)
        plr_actor->missiles = stock;
    if (flying_missiles)
        plr_actor->missiles_out += flying_missiles;
    if (alphaville_cheats.rapid)
        pad_pressed = (pad_pressed & ~0x800) | (pressed & 0x800);
    rounds_seat();
    missiles_seat();
    debris_seat();
    sprites_seat();
    actors_seat();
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
        alphaville_fine_drop(&alphaville_fine_things[FINE_ROUNDS][i]);
    for (i = 0; i < fine_slots[FINE_MISSILES]; i++)
        alphaville_fine_drop(&alphaville_fine_things[FINE_MISSILES][i]);
    for (i = 0; i < fine_slots[FINE_ACTORS]; i++)
    {
        alphaville_fine_drop(&alphaville_fine_things[FINE_ACTORS][i]);
        actor_was[i] = 0;
    }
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
    case FINE_ACTORS:
    {
        Actor *o = obj_table[i];

        VALUE(o->m.pos.vx, p->pos[0]);
        VALUE(o->m.pos.vy, p->pos[1]);
        VALUE(o->m.pos.vz, p->pos[2]);
        VALUE(o->m.rot.pitch, p->more[0]);
        VALUE(o->m.rot.yaw, p->more[1]);
        VALUE(o->m.rot.roll, p->more[2]);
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

/* The map's objects placed on the actors for the frame (mapobjs_place):
   which, and their values, the game's and the frame's. */
#define MAPOBJS_MOST 128
static int mapobjs_which[MAPOBJS_MOST], mapobjs_kept[2][MAPOBJS_MOST][6];
static int mapobjs_placed;

/* A new frame is drawn: nothing is placed for it yet. */
static void fine_unplaced(void)
{
    alphaville_fine_put(0);
    fine_placed_any = 0;
    mapobjs_placed = 0;
}

void alphaville_fine_unplaced(void)
{
    fine_unplaced();
    player_unplaced();
}

/* The map's objects placed on an actor (a ship's superstructure: their
   flags' low byte its slot), which flt_update puts where the actor is
   after the game's step: for a frame, where the actor is drawn, and the
   game's back after (alphaville_fine_put). */

static void mapobjs_place(void)
{
    int i, n = 0;

    mapobjs_placed = 0;
    for (i = 0; map_objs && i < map_obj_count && n < MAPOBJS_MOST; i++)
    {
        MapObj *t = &map_objs[i];
        int k = t->flags & 0x3F, d[3], j;
        const FinePlace *a, *b;

        if (!(t->flags & 0x100) || !(t->flags & 0xFF) || !fine_placed[FINE_ACTORS][k])
            continue;
        a = &fine_game[FINE_ACTORS][k];
        b = &fine_drawn[FINE_ACTORS][k];
        for (j = 0; j < 3; j++)
            d[j] = b->pos[j] - a->pos[j];
        mapobjs_which[n] = i;
        mapobjs_kept[0][n][0] = t->x;
        mapobjs_kept[0][n][1] = t->y;
        mapobjs_kept[0][n][2] = t->z;
        mapobjs_kept[0][n][3] = t->y_max;
        mapobjs_kept[0][n][4] = t->y_min;
        mapobjs_kept[0][n][5] = t->rot_y;
        mapobjs_kept[1][n][0] = t->x + d[0];
        mapobjs_kept[1][n][1] = t->y + d[1];
        mapobjs_kept[1][n][2] = t->z + d[2];
        mapobjs_kept[1][n][3] = t->y_max + d[1];
        mapobjs_kept[1][n][4] = t->y_min + d[1];
        mapobjs_kept[1][n][5] = t->rot_y + fine_turn(a->more[1], b->more[1]);
        n++;
    }
    mapobjs_placed = n;
    alphaville_mapobjs_drawn += n;
}

/* Whether the frame is drawn at the time the logic has come to: the
   things stepped here, and the other actors, drawn from their state now
   (else a game step behind, as the camera placed between two poses). */
extern int alphaville_poses_ahead;    /* flt_main.c */
extern int alphaville_poses_recorded; /* flt_main.c: a recording toward its next frame */

int alphaville_fine_actors_now(void)
{
    return player_shown() || alphaville_poses_ahead || alphaville_poses_recorded;
}

/* Whether the last frame of the game ran no step (paused). */
int alphaville_fine_stood(void)
{
    return fine_stood;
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
    int actors_now = alphaville_fine_actors_now();
    int kind, i;

    /* with the player's aircraft, and the camera that follows it, drawn as
       the logic has them now: these too, and the other actors (else
       placed between their last two poses, flt_main.c) */
    if (actors_now)
        time = alphaville_fine_time();
    fine_unplaced();
    if (fine_stood || !wpn_bullets || !wpn_missiles || !fx_debris || !fx_sprites)
        return;
    for (kind = 0; kind < FINE_KINDS; kind++)
    {
        for (i = 0; i < fine_slots[kind]; i++)
        {
            const AlphavilleFine *q = &alphaville_fine_things[kind][i];
            FinePlace *p = &fine_drawn[kind][i];
            double v[ALPHAVILLE_FINE_VALUES];
            int k, kept;

            fine_placed[kind][i] = 0;
            if (!q->live || (kind == FINE_ACTORS && !actors_now))
                continue;
            kept = alphaville_fine_at(q, time, v);
            if (kind == FINE_ACTORS)
            {
                /* what the logic had at the whole time, less the record,
                   given back over the game step */
                double since = time - fine_seated;
                double rest = since < 0 ? 1 : since > 1 ? 0 : 1 - since;

                for (k = 0; k < 6; k++)
                    v[k] += actor_catch[i][k] * rest;
                alphaville_actors_drawn++;
            }
            else if (kind <= FINE_MISSILES)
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
            case FINE_ACTORS:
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
    if (actors_now)
        mapobjs_place();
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
    for (i = 0; i < mapobjs_placed; i++)
    {
        MapObj *t = &map_objs[mapobjs_which[i]];
        const int *v = mapobjs_kept[placed][i];

        t->x = v[0];
        t->y = v[1];
        t->z = v[2];
        t->y_max = v[3];
        t->y_min = v[4];
        t->rot_y = (short)v[5];
    }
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
