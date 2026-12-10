/* What the clock runs: the times of the game's step counts that lie in a
   logic step (timed.h). */
#include "timed.h"

#include "clock.h"

#define NONE (-1)

static int start[ALPHAVILLE_TIMED_COUNTS]; /* the counts when the step began */
static int seen[ALPHAVILLE_TIMED_COUNTS];  /* as last given */
static int at[ALPHAVILLE_TIMED_COUNTS] = { NONE, NONE, NONE };     /* the time open */
static int served[ALPHAVILLE_TIMED_COUNTS] = { NONE, NONE, NONE }; /* the last opened */

void alphaville_timed_before(const int *counts, int whole, int paused)
{
    int i;

    for (i = 0; i < ALPHAVILLE_TIMED_COUNTS; i++)
    {
        int count = counts[i];

        /* set outside the game's step (a new flight): nothing is served */
        if (count != seen[i])
            served[i] = NONE;
        start[i] = seen[i] = count;
        at[i] = NONE;
        /* A step that runs the game's step leaves the time the count
           reads to it. Paused, the counts stand while the clock's fraction
           goes on: nothing is at a time. */
        if (whole || paused || count < 0)
            continue;
        if (alphaville_clock_crossed(count, count))
            at[i] = served[i] = count;
    }
}

void alphaville_timed_after(const int *counts)
{
    int i;

    for (i = 0; i < ALPHAVILLE_TIMED_COUNTS; i++)
    {
        int count = counts[i];

        at[i] = NONE;
        seen[i] = count;
        if (count == start[i])
            continue; /* paused, or a count that stood */
        if (count != start[i] + 1)
        {
            /* the game set it: its times begin again, a fraction behind
               the clock (a test for the value set belongs to what set it) */
            served[i] = NONE;
            continue;
        }
        if (count >= 0 && alphaville_clock_crossed(start[i], count))
            at[i] = served[i] = count;
    }
}

void alphaville_timed_close(void)
{
    int i;

    for (i = 0; i < ALPHAVILLE_TIMED_COUNTS; i++)
        at[i] = NONE;
}

int alphaville_timed_crossed(int which, int n)
{
    return at[which] != NONE && at[which] == n;
}

int alphaville_timed_every(int which, int period, int offset)
{
    return at[which] != NONE && period > 0 && (at[which] + offset) % period == 0;
}

int alphaville_timed_served(int which, int count)
{
    return served[which] != NONE && served[which] == count;
}

void alphaville_timed_reset(void)
{
    int i;

    for (i = 0; i < ALPHAVILLE_TIMED_COUNTS; i++)
    {
        start[i] = seen[i] = 0;
        at[i] = served[i] = NONE;
    }
}
