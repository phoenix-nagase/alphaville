/* The logic's clock (clock.h). */
#include "clock.h"

static int dt_num = 1, dt_den = 1;
/* The fraction of a game step at the start of the step under way, of
   dt_den; and the game steps completed before it. */
static long long phase;
static long long whole;
static int stepping; /* between alphaville_clock_begin and _end */

/* a / b rounded up, for b > 0. */
static long long div_up(long long a, long long b)
{
    long long q = a / b;

    return a % b > 0 ? q + 1 : q;
}

/* A fraction of a game step, `at` of `from` parts, in `to` parts: rounded
   up, short of a whole step (clock.h). */
static long long rescaled(long long at, int from, int to)
{
    long long r = div_up(at * to, from);

    return r < to ? r : to - 1;
}

int alphaville_clock_begin(int num, int den)
{
    if (stepping)
        alphaville_clock_end();
    if (num < 1 || den < 1)
        num = den = 1;
    if (den != dt_den)
    {
        /* The same fraction in the new step's parts (exact when they
           divide the old ones). */
        phase = rescaled(phase, dt_den, den);
        dt_den = den;
    }
    dt_num = num;
    stepping = 1;
    return (int)((phase + dt_num) / dt_den);
}

void alphaville_clock_end(void)
{
    if (!stepping)
        return;
    stepping = 0;
    phase += dt_num;
    whole += phase / dt_den;
    phase %= dt_den;
}

int alphaville_clock_whole(int num, int den)
{
    long long at = stepping ? (phase + dt_num) % dt_den : phase;

    if (num < 1 || den < 1)
        num = den = 1;
    return (int)((rescaled(at, dt_den, den) + num) / den);
}

static int clock_steps = 30;

void alphaville_clock_set_steps(int steps)
{
    clock_steps = steps > 0 ? steps : 30;
}

int alphaville_clock_steps(void)
{
    return clock_steps;
}

int alphaville_clock_frame(double seconds, int rate, int *num, int *den)
{
    double period;
    int kind;

    if (rate < 1)
        rate = 60;
    period = 1.0 / rate;
    *den = rate * 64;
    if (seconds <= 0 || seconds > 4.0 / clock_steps)
    {
        *num = clock_steps * 64;
        kind = ALPHAVILLE_FRAME_WAIT;
    }
    else if (seconds > period * 0.9 && seconds < period * 1.1)
    {
        *num = clock_steps * 64;
        kind = ALPHAVILLE_FRAME_ON_TIME;
    }
    else
    {
        *num = (int)(seconds * clock_steps * *den + 0.5);
        kind = ALPHAVILLE_FRAME_MEASURED;
    }
    if (*num > *den)
    {
        /* a display slower than the game's steps lands here every frame */
        *num = *den;
        if (kind == ALPHAVILLE_FRAME_MEASURED)
            kind = ALPHAVILLE_FRAME_CAPPED;
    }
    if (*num < *den / ALPHAVILLE_FRAME_SHORTEST)
    {
        *num = *den / ALPHAVILLE_FRAME_SHORTEST;
        kind = ALPHAVILLE_FRAME_SHORTEST_KIND;
    }
    return kind;
}

void alphaville_clock_dt(int *num, int *den)
{
    *num = dt_num;
    *den = dt_den;
}

int alphaville_clock_share(int of)
{
    long long end = stepping ? (phase + dt_num) % dt_den : phase;

    return (int)(end * of / dt_den);
}

void alphaville_clock_past(int *num, int *den)
{
    *num = (int)(stepping ? (phase + dt_num) % dt_den : phase);
    *den = dt_den;
}

double alphaville_clock_time(void)
{
    return (double)whole + (double)phase / dt_den;
}

double alphaville_clock_time_end(void)
{
    long long end = phase + (stepping ? dt_num : 0);

    return (double)(whole + end / dt_den) + (double)(end % dt_den) / dt_den;
}

/* The step under way as [a, b) for a count's time, in parts of dt_den
   (outside a step, a step of no length: nothing lies in it). */
static void step_span(int count, long long *a, long long *b)
{
    *a = (long long)count * dt_den + phase;
    *b = *a + (stepping ? dt_num : 0);
}

int alphaville_clock_crossed(int count, int n)
{
    long long a, b, t = (long long)n * dt_den;

    step_span(count, &a, &b);
    return a <= t && t < b;
}

int alphaville_clock_every(int count, int period, int offset)
{
    long long a, b, p;

    if (period < 1)
        return 0;
    step_span(count, &a, &b);
    p = (long long)period * dt_den;
    a += (long long)offset * dt_den;
    b += (long long)offset * dt_den;
    /* the multiples of the period in [a, b) */
    return (int)(div_up(b, p) - div_up(a, p));
}

void alphaville_clock_reset(void)
{
    dt_num = dt_den = 1;
    phase = whole = 0;
    stepping = 0;
}
