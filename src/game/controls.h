/* The game's controls (docs/controls.md): the console's buttons as Ace
   Combat 2 uses them, the port's look and target view, the analog throttle
   and rudder, the presets and the settings' keys, registered with the
   platform (src/platform/input.h), which reads controls.cfg and makes the
   controller's record. What the game's replaced code asks of them is
   here. */
#ifndef ALPHAVILLE_CONTROLS_H
#define ALPHAVILLE_CONTROLS_H

#ifdef __cplusplus
extern "C" {
#endif

/* The port's buttons, above the console's sixteen: the look's. */
#define ALPHAVILLE_LOOK_BACK 0x10000u
#define ALPHAVILLE_LOOK_LEFT 0x20000u
#define ALPHAVILLE_LOOK_RIGHT 0x40000u
#define ALPHAVILLE_LOOK_UP 0x80000u
#define ALPHAVILLE_LOOK_DOWN 0x100000u

/* Registers them: before the controls are read. */
void alphaville_controls_register(void);

/* The game controller's analog throttle and rudder (controls.cfg's
   throttle and yaw), -4096 to 4096, 0 at rest or with no controller: more
   thrust and the nose to the right are positive. */
void alphaville_input_flight(int *throttle, int *yaw);

/* The look, the port's (src/game/replace/dat00/fx_spawn.c): its axes
   (controls.cfg's lookx and looky, or the keys of lookleft, lookright,
   lookup and lookdown), -4096 to 4096, 0 at rest, right and down positive;
   and back 1 while lookback is held. */
void alphaville_input_look(int *x, int *y, int *back);

/* controls.cfg's lookside and lookupdown: how far the look turns the view
   to each side and up and down, all the way, in the game's angles (4096 a
   turn). */
void alphaville_input_look_range(int *side, int *updown);

/* controls.cfg's targethold, in ms: how long the game's next target
   button is held for the target view (src/game/replace/dat00/pad_read.c); 0
   for never. */
int alphaville_input_target_hold(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_CONTROLS_H */
