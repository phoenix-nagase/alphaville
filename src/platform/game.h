/* What a game gives the platform (docs/architecture.md, "The platform and
   the game"): these functions, which the game defines and main.c calls, in
   this order. The platform includes no header of the game's; this one is
   the platform's side of the boundary. */
#ifndef ALPHAVILLE_GAME_H
#define ALPHAVILLE_GAME_H

#ifdef __cplusplus
extern "C" {
#endif

/* Registers what is the game's with the platform: the disc it plays
   (disc.h), its settings (settings.h), its controls and the settings' keys
   (input.h), the menu's kinds and its groups (overlay.h), the trace's
   groups (trace.h). First of all, before the arguments are read: nothing is
   open yet. */
void alphaville_game_register(void);

/* The game's own options, lines for --help ("" for none). */
const char *alphaville_game_options(void);

/* Reads the game's own options, once the log is open: 0 to stop, the
   arguments being wrong. */
int alphaville_game_args(int argc, char **argv);

/* The window's size at the start, which the game may change from the
   platform's (640x480). */
void alphaville_game_window(int *width, int *height);

/* Once the disc is open: what the game takes from it before it starts; 0
   to stop. */
int alphaville_game_load(void);

/* A key PsyCross passes on (its game debug keys, after the platform's F9). */
void alphaville_game_key(int key, char down);

/* Runs the game, the settings, the controls and the overlay started;
   returns when it quits. */
void alphaville_game_run(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_GAME_H */
