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

int alphaville_clock_begin(int num, int den)
{
    if (stepping)
        alphaville_clock_end();
    if (num < 1 || den < 1)
        num = den = 1;
    if (den != dt_den)
    {
        /* The same fraction in the new step's parts (rounded down: exact
           when they divide the old ones). */
        phase = phase * den / dt_den;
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
    return (int)((at * den / dt_den + num) / den);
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
