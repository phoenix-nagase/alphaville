/* The controls (docs/architecture.md, "Input"): the host's keyboard and
   game controllers, through SDL, as the controller in the console's first
   port. The game's pad reading is replaced by a call of
   alphaville_input_read (src/game/replace/), which gives it what that
   controller would have sent. Which key or controller button presses which
   of the controller's is read from controls.cfg in the player's folder
   (prefs.h), written with the defaults when it is not there. */
#ifndef ALPHAVILLE_INPUT_H
#define ALPHAVILLE_INPUT_H

#ifdef __cplusplus
extern "C" {
#endif

/* What a controller sends the console: a status byte (0, a controller
   answered), its kind (0x41 digital, 0x73 analog), its sixteen buttons in
   two bytes, a bit clear for each one held, then for an analog controller
   its sticks, the right one's X and Y and the left one's, 0 to 255 with
   128 at rest (up and left are 0). */
#define ALPHAVILLE_PAD_RECORD 8

/* Reads controls.cfg (writing it first if it is not there) and starts SDL's
   game controllers. */
void alphaville_input_init(void);

/* The controller's record as it is now. */
void alphaville_input_read(unsigned char record[ALPHAVILLE_PAD_RECORD]);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_INPUT_H */
