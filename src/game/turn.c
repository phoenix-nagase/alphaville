/* Turns in finer state: rotations as unit quaternions (turn.h). */
#include "turn.h"
#include "fmath.h"

#include <math.h>

#define UNITS (4096.0 / 6.283185307179586476925)

static AlphavilleTurn unit(AlphavilleTurn q)
{
    double n = sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);

    if (n <= 0)
        return alphaville_turn_none();
    q.w /= n;
    q.x /= n;
    q.y /= n;
    q.z /= n;
    return q;
}

AlphavilleTurn alphaville_turn_none(void)
{
    AlphavilleTurn q = { 1, 0, 0, 0 };

    return q;
}

AlphavilleTurn alphaville_turn_from(const double m[3][3])
{
    AlphavilleTurn q;
    double t = m[0][0] + m[1][1] + m[2][2];

    if (t > 0)
    {
        double s = sqrt(t + 1) * 2;

        q.w = s / 4;
        q.x = (m[2][1] - m[1][2]) / s;
        q.y = (m[0][2] - m[2][0]) / s;
        q.z = (m[1][0] - m[0][1]) / s;
    }
    else if (m[0][0] > m[1][1] && m[0][0] > m[2][2])
    {
        double s = sqrt(1 + m[0][0] - m[1][1] - m[2][2]) * 2;

        q.w = (m[2][1] - m[1][2]) / s;
        q.x = s / 4;
        q.y = (m[0][1] + m[1][0]) / s;
        q.z = (m[0][2] + m[2][0]) / s;
    }
    else if (m[1][1] > m[2][2])
    {
        double s = sqrt(1 + m[1][1] - m[0][0] - m[2][2]) * 2;

        q.w = (m[0][2] - m[2][0]) / s;
        q.x = (m[0][1] + m[1][0]) / s;
        q.y = s / 4;
        q.z = (m[1][2] + m[2][1]) / s;
    }
    else
    {
        double s = sqrt(1 + m[2][2] - m[0][0] - m[1][1]) * 2;

        q.w = (m[1][0] - m[0][1]) / s;
        q.x = (m[0][2] + m[2][0]) / s;
        q.y = (m[1][2] + m[2][1]) / s;
        q.z = s / 4;
    }
    return unit(q);
}

AlphavilleTurn alphaville_turn_from_ints(const int m[9], int one)
{
    double d[3][3];
    int i;

    for (i = 0; i < 9; i++)
        d[i / 3][i % 3] = (double)m[i] / one;
    return alphaville_turn_from(d);
}

void alphaville_turn_to(AlphavilleTurn q, double m[3][3])
{
    m[0][0] = 1 - 2 * (q.y * q.y + q.z * q.z);
    m[0][1] = 2 * (q.x * q.y - q.w * q.z);
    m[0][2] = 2 * (q.x * q.z + q.w * q.y);
    m[1][0] = 2 * (q.x * q.y + q.w * q.z);
    m[1][1] = 1 - 2 * (q.x * q.x + q.z * q.z);
    m[1][2] = 2 * (q.y * q.z - q.w * q.x);
    m[2][0] = 2 * (q.x * q.z - q.w * q.y);
    m[2][1] = 2 * (q.y * q.z + q.w * q.x);
    m[2][2] = 1 - 2 * (q.x * q.x + q.y * q.y);
}

void alphaville_turn_to_ints(AlphavilleTurn q, int m[9], int one)
{
    double d[3][3];
    int i;

    alphaville_turn_to(q, d);
    for (i = 0; i < 9; i++)
        m[i] = (int)floor(d[i / 3][i % 3] * one + 0.5);
}

AlphavilleTurn alphaville_turn_then(AlphavilleTurn a, AlphavilleTurn b)
{
    AlphavilleTurn q;

    q.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    q.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    q.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    q.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    return unit(q);
}

AlphavilleTurn alphaville_turn_step(AlphavilleTurn a, AlphavilleTurn b)
{
    a.x = -a.x;
    a.y = -a.y;
    a.z = -a.z;
    return alphaville_turn_then(a, b);
}

AlphavilleTurn alphaville_turn_part(AlphavilleTurn q, double part)
{
    double s, half;

    /* the short way: the same rotation with w not negative */
    if (q.w < 0)
    {
        q.w = -q.w;
        q.x = -q.x;
        q.y = -q.y;
        q.z = -q.z;
    }
    s = sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
    if (s < 1e-15)
        return alphaville_turn_none();
    half = alphaville_atan2(s, q.w) * part;
    q.w = alphaville_cos(half);
    s = alphaville_sin(half) / s;
    q.x *= s;
    q.y *= s;
    q.z *= s;
    return q;
}

double alphaville_turn_angle(AlphavilleTurn q)
{
    double s = sqrt(q.x * q.x + q.y * q.y + q.z * q.z);

    return 2 * alphaville_atan2(s, fabs(q.w)) * UNITS;
}

void alphaville_turn_angles(AlphavilleTurn q, double *pitch, double *yaw, double *roll)
{
    double m[3][3], level;

    /* yaw * pitch * roll: the third column is (sin yaw cos pitch,
       -sin pitch, cos yaw cos pitch), the second row (cos pitch sin roll,
       cos pitch cos roll, -sin pitch) */
    alphaville_turn_to(q, m);
    level = sqrt(m[0][2] * m[0][2] + m[2][2] * m[2][2]);
    *pitch = alphaville_atan2(-m[1][2], level) * UNITS;
    if (level < 1e-9)
    {
        *roll = 0;
        *yaw = alphaville_atan2(-m[2][0], m[0][0]) * UNITS;
    }
    else
    {
        *yaw = alphaville_atan2(m[0][2], m[2][2]) * UNITS;
        *roll = alphaville_atan2(m[1][0], m[1][1]) * UNITS;
    }
}

AlphavilleTurn alphaville_turn_of_angles(double pitch, double yaw, double roll)
{
    AlphavilleTurn x = { alphaville_cos(pitch / UNITS / 2), alphaville_sin(pitch / UNITS / 2), 0, 0 };
    AlphavilleTurn y = { alphaville_cos(yaw / UNITS / 2), 0, alphaville_sin(yaw / UNITS / 2), 0 };
    AlphavilleTurn z = { alphaville_cos(roll / UNITS / 2), 0, 0, alphaville_sin(roll / UNITS / 2) };

    return alphaville_turn_then(alphaville_turn_then(y, x), z);
}
