/* The analog throttle (pad_read.c gives the game the controller's): pulled
   part way, the game sets the speed to reach by the pull, from the
   cruising speed to the aircraft's top speed, but goes there as fast as
   the button would, so that any pull feels the same. Here it goes there
   as fast as the pull: the game's step for the speed now (plr_speed_up,
   plr_speed_down, from the aircraft's plr_ac_specs), times the share of
   the pull, faster forward and slower back. Coming back to the pull's
   speed from past it, and pulled all the way, the game's own; never
   faster, the speeds the same. The buttons, and the throttle at rest, are
   the game's. */
REPLACES(plr_throttle)
/* The game's step, around which the things stepped by the logic's clock
   move (plr_flight_fine.inc). */
REPLACES(flt_update)
/* The player's step, shared among the logic steps of a game step
   (plr_flight_player.inc). */
REPLACES(plr_update_attitude)
REPLACES(plr_update_matrices)
REPLACES(plr_update_ground)

#include <stddef.h>
#include "cheats.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

/* The step the game took, from before, times the pull's share of g (of
   4096 either way). */
static void throttle_share(PS *o, int before, int g)
{
    long long step = (long long)(o->throttle - before) * (g < 0 ? -g : g) / 0x1000;

    o->throttle = before + (int)step;
}

void plr_throttle(PS *o)
{
    int mode = 0;
    int g, a2, s0, x;

    if (!(pad_axis_mask & 1) || pad_axes[0] == 0)
    {
        BELLISSIMA(plr_throttle)(o);
        return;
    }
    g = pad_axes[0];
    a2 = (g < 0 ? -g * (o->throttle_max - 0x30) + 0x30000 : (0x1000 - g) * 3 * 16) >> 1;
    s0 = a2 << 9;
    x = o->throttle;
    if (x < s0)
    {
        plr_speed_up(o);
        if (g < 0)
            throttle_share(o, x, g);
        if (s0 < o->throttle)
            o->throttle = s0;
        if (g < 0)
            mode = 1;
    }
    else if (!(o->plr_flags & 1) && s0 < x)
    {
        plr_speed_down(o);
        if (g > 0)
            throttle_share(o, x, g);
        if (o->throttle < s0)
            o->throttle = s0;
        if (g > 0)
            mode = 2;
    }
    if (mode == 0)
        plr_thrust_idle(o);
    else if (mode == 1)
        plr_thrust_accel(o);
    else
        plr_thrust_brake(o);
}

/* A game step resolves weapons before it moves the player. These values
   survive just that part of the step, never a frame drawn between steps. */
static int protected_hp, flying_missiles;

#include "plr_flight_fine.inc"
#include "plr_flight_player.inc"
