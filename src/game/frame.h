/* What the console did by itself once a frame, which the port does where
   the game ends its frames. Included in the game's units through prelude.h,
   after the SDK's headers, so that the calls, and only they, become the
   port's (frame.c).

   - VSync, when it waits for the vertical blank: the BIOS read the
     controllers into the game's buffers at each one. PsyCross fills them
     when asked (PsyX_UpdateInput), which also takes the window's events.
   - PutDispEnv: where the game puts a finished frame on the screen. The
     console's GPU shows whatever part of its memory the display
     environment names; PsyCross draws to the window and shows it when its
     scene ends (PsyX_EndScene), which a game built for it calls itself.
     The port ends the scene here, once for each frame the game shows.
   - ResetGraph(1): the title and the menus cancel what is left to draw
     before PutDispEnv, which in PsyCross ends the scene: there their
     frames are shown. */
#ifndef ALPHAVILLE_FRAME_H
#define ALPHAVILLE_FRAME_H

#ifdef __cplusplus
extern "C" {
#endif

int alphaville_VSync(int mode);
DISPENV *alphaville_PutDispEnv(DISPENV *env);
int alphaville_ResetGraph(int mode);

/* The flight at the display's rate (framerate=interpolation, docs/refresh-rate.md):
   the game's frames, its updates, stay 30 a second, and the port draws
   frames between them (src/game/replace/dat00/flt_main.c, flt_frame).

   alphaville_frame_paced(1) for the flight's frames: the game's VSync no
   longer waits, the window's swap waits for the display instead, and
   alphaville_frame_between says when to draw another frame before the
   next update. 0 puts back the console's pace, for the menus.
   alphaville_frame_unwaited(1) for a frame drawn between under virtual
   time (--fast): VSync does not wait, so the game's time does not move. */
void alphaville_frame_paced(int on);
void alphaville_frame_unwaited(int on);

/* After an update's frame was shown (first), or a frame between: whether
   there is time for another frame before the next update is due, by the
   clock (the update's 30th of a second, the frames shown since); and if so
   *share, how far that frame is from the update's, of 4096 for the whole
   30th. */
int alphaville_frame_between(int first, int *share);

/* The logic at the display's rate (framerate=deltatime, docs/architecture.md,
   "The clock"): the length of the logic step for the frame the display
   shows next, in game steps (30ths of a second) as *num / *den, by the
   time since the last call (alphaville_clock_frame, src/game/clock.h:
   *den is 64 times the display's rate, a frame of the display's on time
   is 30/rate exactly, a step is never longer than the game's, so a
   display slower than 30 a second slows the game, as the console's
   frames did when they took too long, and never shorter than a 32nd of
   it). A frame that took less than 2 ms (the swap did not wait: vertical
   sync off, the window hidden) is held to 2 ms first, and counted so.
   Called once a logic step, at the end of the one before (its frame
   shown), with alphaville_frame_paced on. A development build's
   --logic-dt display:... gives the times instead (develop.h). Returns
   what the frame was taken as (ALPHAVILLE_FRAME_ON_TIME, ...), and counts
   each kind in alphaville_frame_kinds. */
int alphaville_frame_step(int *num, int *den);
extern unsigned int alphaville_frame_kinds[];

/* The menus at the display's rate (framerate=interpolation, docs/refresh-rate.md):
   alphaville_frame_menus(1) for the menus' frames, which PsyCross then keeps
   and draws again, each shown at its time between the last two of the
   game's (PsyX_Between_*), the frames between drawn in the game's wait for
   the next (VSync); 0 for the rest. Under virtual time (--fast) the frames
   are those of a display of alphaville_menus_rate frames a second (120;
   a development build's --menus-rate). The counts, since the start: the
   menus' updates, their frames shown, of them those between, the waits
   that drew none (a scene that could not be drawn again), and the changes
   of screen, each a cut (PsyX_Between_Cut). */
void alphaville_frame_menus(int on);
int alphaville_frame_menus_on(void);
extern int alphaville_menus_rate;
extern unsigned int alphaville_menus_updates, alphaville_menus_frames, alphaville_menus_between,
    alphaville_menus_waited, alphaville_menus_screens;

#ifdef __cplusplus
}
#endif

#ifndef ALPHAVILLE_FRAME_C
#define VSync(mode) alphaville_VSync(mode)
#define PutDispEnv(env) alphaville_PutDispEnv(env)
#define ResetGraph(mode) alphaville_ResetGraph(mode)
#endif

#endif /* ALPHAVILLE_FRAME_H */
