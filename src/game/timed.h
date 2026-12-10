/* What the clock runs (docs/architecture.md, "The clock", "What the clock
   runs"): the times of the game's step counts that lie in a logic step,
   for the port's code that does at a time, or every so many steps, what
   the game's own step did.

   The game's step reads a count c and does what belongs to the time c:
   `count == n`, `count % period == 0`. It runs in the logic step that
   completes the game step, the last of those that cover [c, c + 1). The
   time c itself lies in the first of them, the one alphaville_clock_crossed
   is true in, and there the converted code runs:

   - in a logic step that completes no game step (a frame between), before
     the frame is drawn;
   - in one that completes a game step and holds the next whole time too
     (steps that do not divide the game's: 5/24), after the game's step;
   - with steps of 1 the time lies in the logic step that runs the game's
     step: nothing is opened, and the game does it in its own place, as on
     the console.

   A time opened here is marked served: the replacement of the game's
   function asks alphaville_timed_served and keeps the game from doing it
   again when its step reads that count. A time not opened (the game set
   the count in its step, and the clock is a fraction past it; the step was
   paused) is left to the game's step, so each time is done once.

   No game or SDL code here: tests/unit.c runs it with the clock alone. */
#ifndef ALPHAVILLE_TIMED_H
#define ALPHAVILLE_TIMED_H

#ifdef __cplusplus
extern "C" {
#endif

/* The game's three step counts (sys_frame_count, flt_phase_time,
   plr_stage_time). */
enum
{
    ALPHAVILLE_TIMED_MODE,
    ALPHAVILLE_TIMED_PHASE,
    ALPHAVILLE_TIMED_STAGE,
    ALPHAVILLE_TIMED_COUNTS
};

/* A logic step has begun (alphaville_clock_begin returned `whole`), with
   the counts as they read now and whether the game is paused: opens the
   whole time each count is at in this step, when the step runs no game
   step. The converted code is called next. */
void alphaville_timed_before(const int *counts, int whole, int paused);

/* The game's step of this logic step has run (the first, if it completes
   several): opens the time each count has come to, when it lies in this
   step. The converted code is called again. */
void alphaville_timed_after(const int *counts);

/* The converted code has run: no time is open. */
void alphaville_timed_close(void);

/* For the converted code, between the calls above: whether the count's
   open time is n (the game's `count == n`), and whether it is one of
   those with `(count + offset) % period == 0`. */
int alphaville_timed_crossed(int which, int n);
int alphaville_timed_every(int which, int period, int offset);

/* For the replacement of the game's own code: whether the time `count`,
   the count as the game's step reads it, was opened before, so that the
   game is not to do again what belongs to it. */
int alphaville_timed_served(int which, int count);

/* As at the program's start (the unit test's). */
void alphaville_timed_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_TIMED_H */
