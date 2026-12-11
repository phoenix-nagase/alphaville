/* The controls (docs/architecture.md, "Input"): the host's keyboard and
   game controllers, through SDL, as the controller in the console's first
   port. The game's pad reading is replaced by a call of
   alphaville_input_read (src/game/replace/), which gives it what that
   controller would have sent. Which key or controller button presses which
   of the controller's is read from controls.cfg in the player's folder
   (prefs.h), written with a preset's when it is not there, with the
   analog throttle and rudder, the port's look and target view, and the
   rumble. */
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

/* The controller's record as it is now; once a frame, and once more for
   each logic step between two of the game's (src/game/replace/dat00/
   flt_main.c). */
void alphaville_input_read(unsigned char record[ALPHAVILLE_PAD_RECORD]);

/* The reads that follow are of logic steps between two of the game's (1),
   or the game's own again (0): the rumble counts the game's frames, which
   the others are not. */
void alphaville_input_between(int on);

/* The game controller's analog throttle and rudder (controls.cfg's
   throttle and yaw), -4096 to 4096, 0 at rest or with no controller: more
   thrust and the nose to the right are positive. */
void alphaville_input_flight(int *throttle, int *yaw);

/* The look, the port's (src/game/replace/dat00/19078.c): its axes
   (controls.cfg's lookx and looky, or the keys of lookleft, lookright,
   lookup and lookdown), -4096 to 4096, 0 at rest, right and down positive;
   and back 1 while lookback is held. */
void alphaville_input_look(int *x, int *y, int *back);

/* controls.cfg's lookside and lookupdown: how far the look turns the view
   to each side and up and down, all the way, in the game's angles (4096 a
   turn). */
void alphaville_input_look_range(int *side, int *updown);

/* controls.cfg's targethold, in ms: how long the game's next target
   button is held for the target view (src/game/replace/dat00/47220.c); 0
   for never. */
int alphaville_input_target_hold(void);

/* The controller's vibration motor on (1) or off (0), as the game sets it;
   the game controller rumbles with it. */
void alphaville_input_rumble(int on);

/* The bit of the controller's button named so in controls.cfg ("cross",
   "start"; case aside) in the record's two bytes, or 0; the port's
   buttons ("lookback") have bits above those. */
unsigned int alphaville_input_bit(const char *name);

/* The settings' keys and the menu's (docs/controls.md, "Settings during
   play"): the setting whose value a key of controls.cfg's key.SETTING
   cycles, or NULL. */
const char *alphaville_input_hotkey(int scancode);

/* Whether an SDL event (an SDL_Event*) presses the settings menu's key or
   game controller button (controls.cfg's key.menu and pad.menu). */
int alphaville_input_menu_event(const void *event);

/* While on, the game is given nothing held and the sticks at rest: a menu
   of the port's has the keys and the controller. What is held when it goes
   off stays from the game until it is let go. */
void alphaville_input_block(int on);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_INPUT_H */
