/* Finer state (docs/architecture.md, "Amounts per step").

   The game moves a thing by an amount per step: a place by its velocity,
   an angle by its rate, an age by its step. Stepped by the logic's clock
   (clock.h) in steps shorter than the game's, the thing moves by that
   share of the amount in each, and what it has moved within a game step
   is a fraction the game's own record, in whole units at whole steps,
   cannot hold. That fraction is kept here, beside the game's record: a
   value of a thing (AlphavilleFine) is where the logic has it at the fine
   time, the time up to which the things converted have been stepped.

   The game's step still decides: what hits, what ends, what is made, and
   the amount of the next step. So a game step is run in three parts:

   - the things are moved up to the whole time (alphaville_fine_advance by
     alphaville_fine_left, alphaville_fine_move);
   - the game's own step runs on its records. Where the amount is the same
     all through the step the fine value has arrived exactly where the
     game puts its own (alphaville_fine_landed says so), and the game's
     state is the console's;
   - each thing is seated at the game's record with the amount of the step
     that begins (alphaville_fine_seat), and moved on by what the logic
     step holds past the whole time.

   An amount the game itself changes each step (gravity on a velocity) is
   a gain: the fine rate rises through the step and is the game's amount
   at its middle, so the value still arrives at the game's at the end
   (rate = step - gain / 2 at a whole time; value += rate h + gain h h / 2
   over a part h).

   The values of the last game step and more are kept, by time
   (alphaville_fine_at): the picture is drawn a game step behind the logic
   while the camera is placed between its last two poses, and a thing is
   drawn where its own fine state was then.

   No game or SDL code here: tests/unit.c runs it alone. */
#ifndef ALPHAVILLE_FINE_H
#define ALPHAVILLE_FINE_H

#ifdef __cplusplus
extern "C" {
#endif

#define ALPHAVILLE_FINE_VALUES 7
/* The times kept: a game step and more of the shortest logic steps (16 to
   a game step at 480 a second, two for a step that holds a whole time). */
#define ALPHAVILLE_FINE_KEPT 40

/* A value as the game's record has it at a whole game step. */
typedef struct
{
    int at;      /* the record's value */
    int step;    /* what the game adds to it in the game step that begins */
    int gain;    /* what the game adds to that amount each step, after using it */
    int wrap;    /* kept modulo this by the game (an angle: 4096); 0 if not */
    int limited; /* the game holds it at `limit` once it would pass it */
    int limit;
} AlphavilleFineSeat;

typedef struct
{
    int live, n;
    int since; /* the first of the times kept that it was there at */
    double at[ALPHAVILLE_FINE_VALUES];   /* at the fine time, in the game's units */
    double rate[ALPHAVILLE_FINE_VALUES]; /* a game step, at the fine time */
    double gain[ALPHAVILLE_FINE_VALUES];
    int wrap[ALPHAVILLE_FINE_VALUES], limited[ALPHAVILLE_FINE_VALUES];
    double limit[ALPHAVILLE_FINE_VALUES];
    double kept[ALPHAVILLE_FINE_KEPT][ALPHAVILLE_FINE_VALUES];
} AlphavilleFine;

/* The fine time, in game steps; and the part of a game step from it to the
   next whole time (1 at a whole time). */
double alphaville_fine_time(void);
double alphaville_fine_left(void);

/* The fine time goes on by `part` of a game step, not past the next whole
   time (which a part that reaches it lands on exactly). Each thing is then
   moved by alphaville_fine_move, once. */
void alphaville_fine_advance(double part);
void alphaville_fine_move(AlphavilleFine *q);

/* At a whole time, after the game's step: whether each of the thing's
   values, to the whole unit, is the record's (values[n]); *error, if
   given, the furthest one is from it. */
int alphaville_fine_landed(const AlphavilleFine *q, const int *values, double *error);

/* The thing is where the game's record has it, with the amounts of the
   game step that begins. same: the thing it was at the step before (its
   kept values go on); otherwise a new one, there from now. */
void alphaville_fine_seat(AlphavilleFine *q, int same, int n, const AlphavilleFineSeat *v);
void alphaville_fine_drop(AlphavilleFine *q);

/* The thing's values at `time`, from those kept: between the two kept
   around it; the first kept for a time before the thing was there or
   before those kept, the last for one after. Returns whether the time was
   among those kept. */
int alphaville_fine_at(const AlphavilleFine *q, double time, double *out);

/* An amount the game eases toward a goal keeps `keep` of what is left of
   the way in a game step (a third of the way each step: two thirds kept).
   What it keeps over `part` of a step, so that the parts of a whole step,
   one after the other, keep what the step does. */
double alphaville_fine_eased(double keep, double part);

/* The time back at 0 and nothing kept (a thing is dropped by its owner). */
void alphaville_fine_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_FINE_H */
