/* The game's analog throttle and rudder from any game controller. The game
   reads them (pad_axes[0] and pad_axes[3], flagged in pad_axis_mask) only
   from an analog joystick, which few have now; the analog pad gives it the
   left stick alone. After the game's own reading, the controller's
   throttle and yaw (src/platform/input.h, controls.cfg) are put there while they
   are moved, so the buttons for both still work at rest.

   And the target view (controls.cfg's targethold): while the player
   flies, the game's next and previous target buttons (its pad bits 0x100
   and 0x200, whichever buttons KEY CONFIG gave them) are kept from it
   while held. Let go before the hold time, the game has the press then,
   and picks the target as it would have; held longer, the view turns to
   the player's target (fx_spawn.c) until the button is let go, and the
   target stays as it was. Paused, in the menus and the other phases, the
   buttons are the game's.

   And the reads between two of the game's steps (alphaville_pad_between;
   flt_main.c reads the controls for every logic step, docs/architecture.md,
   "The player on the clock"): what the game counts a read at a time stands
   in those, the vibration's pattern, the buttons' auto-repeat and the
   hold for the target view, which are counts of game steps. */
REPLACES(pad_read)

#include "dat00/flt.h"
#include "../../../platform/input.h"
#include "clock.h"
#include "controls.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

int alphaville_target_view; /* the view is turned to the target */
/* This read is of a logic step that runs no game step (flt_main.c). */
int alphaville_pad_between;

typedef struct
{
    int bit;
    int held;   /* held since it was pressed, while the player flies */
    int frames; /* the frames it has been */
    int view;   /* long enough: the target view */
} TargetHold;

static TargetHold target_holds[2] = { { 0x100 }, { 0x200 } };

static void target_hold(void)
{
    int ms = alphaville_input_target_hold();
    int flying = ms > 0 && flt_phase == 1 && !sys_paused;
    int i;

    alphaville_target_view = 0;
    for (i = 0; i < 2; i++)
    {
        TargetHold *h = &target_holds[i];

        if (!flying)
        {
            h->held = h->view = 0;
        }
        else if (pad_held & h->bit)
        {
            if (pad_pressed & h->bit)
            {
                h->held = 1;
                h->frames = 0;
            }
            if (h->held)
            {
                pad_held &= ~h->bit;
                pad_pressed &= ~h->bit;
                /* the game's frames, thirty a second (25 for PAL) */
                if (!alphaville_pad_between)
                    h->frames++;
                if (h->frames * 1000 >= ms * alphaville_clock_steps())
                    h->view = 1;
            }
        }
        else if (h->held)
        {
            if (!h->view)
                pad_pressed |= h->bit;
            h->held = h->view = 0;
        }
        alphaville_target_view |= h->view;
    }
}

void pad_read(void)
{
    int throttle;
    int yaw;

    if (alphaville_pad_between)
    {
        /* the game's counts of reads stand: the vibration's pattern (a
           bit a step), the raw buttons and their auto-repeat (the pause
           menu's), and the rumble's count of frames (src/platform/input.c) */
        int pattern = pad_vib_pattern, tick = pad_vib_tick;
        int raw = pad_raw, raw_pressed = pad_raw_pressed, raw_repeat = pad_raw_repeat;
        int timer = pad_repeat_timer;

        alphaville_input_between(1);
        BELLISSIMA(pad_read)();
        alphaville_input_between(0);
        pad_vib_pattern = pattern;
        pad_vib_tick = tick;
        pad_raw = raw;
        pad_raw_pressed = raw_pressed;
        pad_raw_repeat = raw_repeat;
        pad_repeat_timer = timer;
    }
    else
        BELLISSIMA(pad_read)();
#ifdef ALPHAVILLE_DEVELOPMENT
    /* a movie is the console's controller alone (develop.h) */
    if (alphaville_develop_movie_playing())
        return;
#endif
    target_hold();
    if (pad_type == 0)
        return;

    alphaville_input_flight(&throttle, &yaw);
    if (throttle != 0)
    {
        /* The joystick's lever: forward (negative) is more thrust, and at
           rest the cruising speed. */
        pad_axes[0] = -throttle;
        pad_axis_mask |= 1;
    }
    if (yaw != 0)
    {
        /* With the response curve KEY CONFIG chose, as for the sticks. */
        if (pad_opt_flags & 2)
            yaw = pad_resp_quick(yaw);
        else if (pad_opt_flags & 4)
            yaw = pad_resp_slow(yaw);
        pad_axes[3] = yaw;
        pad_axis_mask |= 8;
    }
}
