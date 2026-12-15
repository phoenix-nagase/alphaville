/* Finer state: the fraction of a game step's amount that the game's
   records cannot hold (fine.h). */
#include "fine.h"
#include "fmath.h"

#include <math.h>

#define KEPT ALPHAVILLE_FINE_KEPT

static double now;         /* the fine time */
static double last;        /* the last advance's part */
static double times[KEPT]; /* the times kept, a ring */
static int count = 1;      /* how many times there have been; the newest is count - 1 */

static double whole_near(double t)
{
    double w = floor(t + 0.5);

    return fabs(t - w) < 1e-9 ? w : t;
}

double alphaville_fine_time(void)
{
    return now;
}

double alphaville_fine_left(void)
{
    return floor(now) + 1.0 - now;
}

void alphaville_fine_advance(double part)
{
    double left = alphaville_fine_left();

    if (part <= 0)
    {
        last = 0;
        return;
    }
    if (part > left - 1e-9)
    {
        part = left;
        now = floor(now) + 1.0;
    }
    else
        now = whole_near(now + part);
    last = part;
    times[count % KEPT] = now;
    count++;
}

void alphaville_fine_move(AlphavilleFine *q)
{
    int i;

    if (!q->live || last <= 0)
        return;
    for (i = 0; i < q->n; i++)
    {
        q->at[i] += q->rate[i] * last + q->gain[i] * last * last / 2;
        q->rate[i] += q->gain[i] * last;
        /* held at its limit, on the side its amount takes it to */
        if (q->limited[i] && ((q->rate[i] < 0 && q->at[i] < q->limit[i]) ||
                              (q->rate[i] > 0 && q->at[i] > q->limit[i])))
            q->at[i] = q->limit[i];
        q->kept[(count - 1) % KEPT][i] = q->at[i];
    }
}

/* a - b for values kept modulo wrap: the short way. */
static double apart(double a, double b, int wrap)
{
    double d = a - b;

    if (wrap)
        d -= wrap * floor(d / wrap + 0.5);
    return d;
}

int alphaville_fine_landed(const AlphavilleFine *q, const int *values, double *error)
{
    int i, landed = 1;

    if (error)
        *error = 0;
    for (i = 0; i < q->n; i++)
    {
        double d = fabs(apart(q->at[i], values[i], q->wrap[i]));

        if (d >= 0.5)
            landed = 0;
        if (error && d > *error)
            *error = d;
    }
    return landed;
}

void alphaville_fine_seat(AlphavilleFine *q, int same, int n, const AlphavilleFineSeat *v)
{
    int i;

    same = same && q->live && q->n == n;
    for (i = 0; i < n; i++)
    {
        double at = v[i].at;

        /* a wrapped value goes on from where it was, unwrapped */
        if (same && v[i].wrap)
            at = q->at[i] - apart(q->at[i], at, v[i].wrap);
        q->at[i] = at;
        q->gain[i] = v[i].gain;
        q->rate[i] = v[i].step - v[i].gain / 2.0;
        q->wrap[i] = v[i].wrap;
        q->limited[i] = v[i].limited;
        q->limit[i] = v[i].limit;
        q->kept[(count - 1) % KEPT][i] = at;
    }
    q->n = n;
    q->live = 1;
    if (!same)
        q->since = count - 1;
}

void alphaville_fine_drop(AlphavilleFine *q)
{
    q->live = 0;
}

int alphaville_fine_at(const AlphavilleFine *q, double time, double *out)
{
    int first = count - KEPT > q->since ? count - KEPT : q->since;
    int i, k;

    if (first < 0)
        first = 0;
    for (k = count - 1; k > first && times[k % KEPT] > time; k--)
        ;
    if (k == count - 1 || times[k % KEPT] > time)
    {
        /* after the last kept, or before the first */
        for (i = 0; i < q->n; i++)
            out[i] = q->kept[k % KEPT][i];
        return times[k % KEPT] == time;
    }
    {
        const double *a = q->kept[k % KEPT], *b = q->kept[(k + 1) % KEPT];
        double span = times[(k + 1) % KEPT] - times[k % KEPT];
        double share = span > 0 ? (time - times[k % KEPT]) / span : 0;

        for (i = 0; i < q->n; i++)
            out[i] = a[i] + (b[i] - a[i]) * share;
    }
    return 1;
}

double alphaville_fine_eased(double keep, double part)
{
    return alphaville_pow(keep, part);
}

void alphaville_fine_reset(void)
{
    now = last = 0;
    times[0] = 0;
    count = 1;
}
