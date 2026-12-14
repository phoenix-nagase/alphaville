/* The logic's clock (docs/architecture.md, "The clock").

   The game's logic has no time in it: it runs one step at a time, a 30th of
   a second (a 25th in the PAL releases, Europe, France and Germany: their
   steps are the 50 Hz display's every other frame, as USA's are the 60 Hz
   one's), and counts the steps (sys_frame_count, flt_phase_time,
   plr_stage_time). The port runs logic steps of another length, dt game
   steps each (1/2 at 60 a second, 5/24 at 144), and keeps the fraction of
   a game step that the game's counts cannot hold: the time of a count is
   the count plus the clock's fraction.

   A logic step covers the times [t, t + dt). The game's own step, with
   everything in it not yet made a function of dt, runs in the logic step
   that completes a game step, and counts it there: a count is always the
   whole part of its time. With dt 1 every logic step is one game step, the
   fraction stays 0 and each test below is the game's own on its count.

   The step's length is a fraction, num/den, so that a rate's steps add up
   to whole game steps exactly. No game or SDL code here: tests/unit.c runs
   it alone. */
#ifndef ALPHAVILLE_CLOCK_H
#define ALPHAVILLE_CLOCK_H

#ifdef __cplusplus
extern "C" {
#endif

/* A logic step of num/den game steps begins. Returns how many game steps
   it completes: the whole times in (t, t + dt], 0 or 1 for a step no
   longer than the game's. When den is not the last step's (the display's
   rate changed), the fraction the clock is at is put in the new parts,
   rounded up, but never to the next whole time: the clock never goes
   back, so no time is crossed twice, and none is passed over. */
int alphaville_clock_begin(int num, int den);

/* The logic step ends: the clock is at t + dt. */
void alphaville_clock_end(void);

/* How many game steps a step of num/den would complete, begun where the
   clock is (after the step under way, if one is): what
   alphaville_clock_begin would return, without beginning it. */
int alphaville_clock_whole(int num, int den);

/* The step's length, as given to alphaville_clock_begin (1/1 before any). */
void alphaville_clock_dt(int *num, int *den);

/* The fraction of a game step the clock is at once the step under way has
   ended, as a share of `of` (4096 for a frame drawn between two of the
   game's steps, src/game/replace/dat00/flt_main.c). */
int alphaville_clock_share(int of);

/* The same fraction as it is, num/den of a game step (den the step's):
   for what is stepped by the clock in parts of a step (src/game/fine.h),
   the part of a step that completes a game step past its whole time. */
void alphaville_clock_past(int *num, int *den);

/* The clock's time in game steps since the program started (or the last
   alphaville_clock_reset): at the start of the step under way, and what it
   will be at its end. */
double alphaville_clock_time(void);
double alphaville_clock_time_end(void);

/* For the logic of the step under way, with `count` one of the game's
   step counts as it reads now.

   alphaville_clock_crossed: whether the count's time is at n in this step,
   t <= n < t + dt: the game's `count == n`, true in one step whatever
   their length.

   alphaville_clock_every: how many of the times at which the game's
   `(count + offset) % period == 0` holds lie in this step: 0 or 1 for a
   step no longer than the period, the game's own test with dt 1. For what
   the game does on the steps a count picks, each actor often on its own by
   its number (the offset). */
int alphaville_clock_crossed(int count, int n);
int alphaville_clock_every(int count, int period, int offset);

/* The game's steps a second: 30, or 25 for a PAL release (release.c sets
   it when the disc is known); what follows takes a game step to be that. */
void alphaville_clock_set_steps(int steps);
int alphaville_clock_steps(void);

/* A frame of the display's took `seconds`, at its refresh rate of `rate`
   a second: the logic step it makes, num/den game steps, den = rate * 64
   so that whole frames of the display's add up to game steps exactly.
   What it was taken as:

   - ALPHAVILLE_FRAME_ON_TIME: within a tenth of the display's period, which
     the swap's wait comes back a little early or late from: exactly one
     frame of the display's (30/rate, 25/rate for PAL), so that the steps keep the display's
     count rather than drifting by a frame now and then;
   - ALPHAVILLE_FRAME_MEASURED: its time, in parts of 1/(64 x rate) of a
     game step, 1/1920 of a frame of the display's (frames dropped, vertical sync off, a display that varies);
   - ALPHAVILLE_FRAME_WAIT: longer than four game steps (the window moved
     or dragged, the program stopped, the first frame): one frame of the
     display's, the time let go;
   - ALPHAVILLE_FRAME_CAPPED: longer than a game step and up to four: one
     game step, the most a frame of the display's steps, the rest let go:
     the game slows, as the console's did when its frames were late, and
     never runs several game steps for one frame to catch up;
   - ALPHAVILLE_FRAME_SHORTEST: shorter than ALPHAVILLE_FRAME_SHORTEST of a
     game step (a frame that took no time): that, the shortest step, so
     that a game step has at most that many logic steps.

   No time of the host's here: src/game/frame.c measures, and a
   development build's --logic-dt display:... gives it frame times of its
   own (docs/release.md). */
#define ALPHAVILLE_FRAME_SHORTEST 32
enum
{
    ALPHAVILLE_FRAME_ON_TIME,
    ALPHAVILLE_FRAME_MEASURED,
    ALPHAVILLE_FRAME_WAIT,
    ALPHAVILLE_FRAME_CAPPED,
    ALPHAVILLE_FRAME_SHORTEST_KIND,
    ALPHAVILLE_FRAME_KINDS
};
int alphaville_clock_frame(double seconds, int rate, int *num, int *den);

/* The clock back at 0, with steps of 1 (the unit test's). */
void alphaville_clock_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_CLOCK_H */
