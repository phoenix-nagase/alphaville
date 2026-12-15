/* The port's own sine, cosine, arctangent and power (docs/architecture.md,
   "The same numbers on every platform").

   The C library's sin, cos, atan2 and pow are each platform's own (glibc's,
   Apple's, Android's bionic, Microsoft's, Emscripten's), and may give a
   result a unit in the last place apart. Where a double reaches the game's
   whole numbers (the player's turns with steps shorter than the game's,
   turn.c) that can round an angle unit the other way on one platform. These
   are made of IEEE 754's basic operations and sqrt alone, which every
   platform rounds alike (with contraction into fused multiply-adds off, as
   the build has it), so they give the same bits everywhere; they are within
   a few units in the last place of the true values. */

#ifndef ALPHAVILLE_FMATH_H
#define ALPHAVILLE_FMATH_H

double alphaville_sin(double x);
double alphaville_cos(double x);
double alphaville_atan2(double y, double x);
/* a to the power b, for a above 0 */
double alphaville_pow(double a, double b);

#endif
