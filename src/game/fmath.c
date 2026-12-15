/* The port's own sine, cosine, arctangent and power (fmath.h): series on a
   reduced argument, in a fixed order of basic operations. */

#include <math.h>

#include "fmath.h"

/* pi/2 in two parts, the first with its low 20 bits clear, so k times it
   is exact for the k of any angle below a million radians (Cody and Waite) */
#define PIO2_1 1.57079632673412561417e+00
#define PIO2_1T 6.07710050650619224932e-11
#define INV_PIO2 6.36619772367581382433e-01
#define PI 3.14159265358979311600e+00
#define PIO2 1.57079632679489655800e+00
#define PIO6 5.23598775598298815659e-01
#define SQRT3 1.73205080756887719318e+00
#define TAN_PIO12 2.67949192431122696e-01 /* 2 - sqrt(3) */
#define LN2 6.93147180559945286227e-01
#define LN2_HI 6.93147180369123816490e-01
#define LN2_LO 1.90821492927058770002e-10
#define SQRT2 1.41421356237309514547e+00

/* sin and cos of r in [-pi/4, pi/4]: Taylor's series to the term below a
   unit in the last place */
static double sin_reduced(double r)
{
    double z = r * r;
    double p = 1.0 / 355687428096000.0;           /* 1/17! */

    p = p * z - 1.0 / 1307674368000.0;           /* 1/15! */
    p = p * z + 1.0 / 6227020800.0;              /* 1/13! */
    p = p * z - 1.0 / 39916800.0;                /* 1/11! */
    p = p * z + 1.0 / 362880.0;                  /* 1/9! */
    p = p * z - 1.0 / 5040.0;
    p = p * z + 1.0 / 120.0;
    p = p * z - 1.0 / 6.0;
    return r + r * z * p;
}

static double cos_reduced(double r)
{
    double z = r * r;
    double p = 1.0 / 6402373705728000.0;         /* 1/18! */

    p = p * z - 1.0 / 20922789888000.0;          /* 1/16! */
    p = p * z + 1.0 / 87178291200.0;             /* 1/14! */
    p = p * z - 1.0 / 479001600.0;               /* 1/12! */
    p = p * z + 1.0 / 3628800.0;                 /* 1/10! */
    p = p * z - 1.0 / 40320.0;
    p = p * z + 1.0 / 720.0;
    p = p * z - 1.0 / 24.0;
    p = p * z + 0.5;
    return 1.0 - z * p;
}

/* x less k quarter turns, k the nearest; the quadrant in *q */
static double reduce(double x, int *q)
{
    double k = floor(x * INV_PIO2 + 0.5);

    *q = (int)fmod(k, 4.0);
    if (*q < 0)
        *q += 4;
    return (x - k * PIO2_1) - k * PIO2_1T;
}

double alphaville_sin(double x)
{
    int q;
    double r;

    if (!isfinite(x))
        return x - x;
    r = reduce(x, &q);
    switch (q)
    {
    case 0: return sin_reduced(r);
    case 1: return cos_reduced(r);
    case 2: return -sin_reduced(r);
    default: return -cos_reduced(r);
    }
}

double alphaville_cos(double x)
{
    int q;
    double r;

    if (!isfinite(x))
        return x - x;
    r = reduce(x, &q);
    switch (q)
    {
    case 0: return cos_reduced(r);
    case 1: return -sin_reduced(r);
    case 2: return -cos_reduced(r);
    default: return sin_reduced(r);
    }
}

/* atan of t in [0, 2 - sqrt(3)]: t - t^3/3 + t^5/5 ... to the term below a
   unit in the last place */
static double atan_reduced(double t)
{
    double z = t * t;
    double p = 0;
    int n;

    for (n = 31; n >= 3; n -= 2)
        p = p * z + ((n & 2) ? -1.0 : 1.0) / n;
    return t + t * z * p;
}

/* atan of t at or above 0 */
static double atan_positive(double t)
{
    int invert = t > 1;
    double a;

    if (invert)
        t = 1 / t;
    /* atan t = pi/6 + atan((t sqrt 3 - 1) / (t + sqrt 3)) */
    if (t > TAN_PIO12)
        a = PIO6 + atan_reduced((t * SQRT3 - 1) / (t + SQRT3));
    else
        a = atan_reduced(t);
    return invert ? PIO2 - a : a;
}

double alphaville_atan2(double y, double x)
{
    double a;

    if (isnan(x) || isnan(y))
        return x + y;
    if (y == 0)
        return signbit(x) ? (signbit(y) ? -PI : PI) : y;
    if (x == 0)
        return y > 0 ? PIO2 : -PIO2;
    /* the standard's exact quarter and eighth turns */
    if (isinf(x) || isinf(y))
        return atan2(y, x);
    a = atan_positive(fabs(y / x));
    if (x < 0)
        a = PI - a;
    return y < 0 ? -a : a;
}

/* ln of a above 0: a = m 2^e with m in [sqrt(1/2), sqrt(2)), and
   ln m = 2 atanh((m - 1) / (m + 1)) by its series */
static double log_positive(double a)
{
    int e;
    double m = frexp(a, &e) * 2, s, z, p = 0;
    int n;

    e -= 1;
    if (m >= SQRT2)
    {
        m /= 2;
        e += 1;
    }
    s = (m - 1) / (m + 1);
    z = s * s;
    for (n = 39; n >= 3; n -= 2)
        p = p * z + 1.0 / n;
    return e * LN2_HI + (2 * s + 2 * s * z * p + e * LN2_LO);
}

/* e to the x: x = k ln 2 + r with r within ln 2 / 2, e^r by its series */
static double exp_of(double x)
{
    double k, r, p = 1.0 / 355687428096000.0; /* 1/17! */
    double f = 355687428096000.0;
    int n;

    if (x > 709.78)
        return HUGE_VAL;
    if (x < -745.2)
        return 0;
    k = floor(x / LN2 + 0.5);
    r = (x - k * LN2_HI) - k * LN2_LO;
    for (n = 16; n >= 1; n--)
    {
        f /= n + 1;
        p = p * r + 1.0 / f;
    }
    return ldexp(p * r + 1, (int)k);
}

double alphaville_pow(double a, double b)
{
    if (b == 0 || a == 1)
        return 1;
    if (!(a > 0))
        return pow(a, b);
    return exp_of(b * log_positive(a));
}
