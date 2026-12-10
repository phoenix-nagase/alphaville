/* Turns in finer state (docs/architecture.md, "The player on the clock").

   The game turns an attitude once a step: a matrix times the step's turn,
   in whole angle units, or three angles by their amounts. Stepped by the
   logic's clock (clock.h) in steps shorter than the game's, an attitude
   turns in each by that share of the game's turn: the same axis, the
   step's share of the angle, so that the shares of a whole step, one
   after the other, are the game's turn. A rotation is kept here as a unit
   quaternion in doubles, which neither drifts from a rotation nor rounds
   a share of an angle unit away, beside the game's own matrices
   (fine.h keeps the fractions of plain values the same way).

   The matrices are the game's: m[row][column], a vector turned as
   m * v, and one turn after another in the aircraft's own axes as the
   product m * step (mat_rotate_local).

   No game or SDL code here: tests/unit.c runs it alone. */
#ifndef ALPHAVILLE_TURN_H
#define ALPHAVILLE_TURN_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    double w, x, y, z;
} AlphavilleTurn;

/* No turn. */
AlphavilleTurn alphaville_turn_none(void);

/* The rotation nearest a matrix that is one but for its rounding (the
   game's, in whole 4096ths or 16384ths: `one` is the matrix's 1.0). */
AlphavilleTurn alphaville_turn_from(const double m[3][3]);
AlphavilleTurn alphaville_turn_from_ints(const int m[9], int one);

/* Its matrix; and in the game's whole units, each entry rounded to the
   nearest (`one` its 1.0). */
void alphaville_turn_to(AlphavilleTurn q, double m[3][3]);
void alphaville_turn_to_ints(AlphavilleTurn q, int m[9], int one);

/* a, then b in a's own axes: the matrices' product a * b. */
AlphavilleTurn alphaville_turn_then(AlphavilleTurn a, AlphavilleTurn b);

/* The turn from a to b in a's own axes: a's inverse times b, so that
   alphaville_turn_then(a, alphaville_turn_step(a, b)) is b. */
AlphavilleTurn alphaville_turn_step(AlphavilleTurn a, AlphavilleTurn b);

/* The share `part` of a turn: about its axis, by `part` of its angle, the
   short way round. Parts that add up to 1, one after the other, are the
   turn. */
AlphavilleTurn alphaville_turn_part(AlphavilleTurn q, double part);

/* The angle of a turn, 0 to half a turn, in the game's units (4096 a
   turn). */
double alphaville_turn_angle(AlphavilleTurn q);

/* The three angles the game keeps of an attitude (pitch about x, yaw
   about y, roll about z; the matrix is yaw * pitch * roll, mat_from_angles),
   in its units with their fractions: yaw and roll from -2048 to 2048,
   pitch from -1024 to 1024. Straight up or down, the roll is taken as 0
   and the yaw holds the whole turn about the vertical. */
void alphaville_turn_angles(AlphavilleTurn q, double *pitch, double *yaw, double *roll);

/* The attitude of three such angles. */
AlphavilleTurn alphaville_turn_of_angles(double pitch, double yaw, double roll);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_TURN_H */
