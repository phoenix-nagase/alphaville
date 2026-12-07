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
   - DrawOTag, of an ordering table with nothing in it, when the drawing
     environment does not clear its area (PutDrawEnv's isbg): the console's
     frame buffer keeps the last frame, and the game counts on it (the boot
     program holds its two screens so). PsyCross's window does not keep a
     frame, and would show an empty one, so the port leaves the table
     undrawn and the window as it is. */
#ifndef ALPHAVILLE_FRAME_H
#define ALPHAVILLE_FRAME_H

#ifdef __cplusplus
extern "C" {
#endif

int alphaville_VSync(int mode);
DISPENV *alphaville_PutDispEnv(DISPENV *env);
DRAWENV *alphaville_PutDrawEnv(DRAWENV *env);
void alphaville_DrawOTag(u_long *ot);

#ifdef __cplusplus
}
#endif

#ifndef ALPHAVILLE_FRAME_C
#define VSync(mode) alphaville_VSync(mode)
#define PutDispEnv(env) alphaville_PutDispEnv(env)
#define PutDrawEnv(env) alphaville_PutDrawEnv(env)
#define DrawOTag(ot) alphaville_DrawOTag(ot)
#endif

#endif /* ALPHAVILLE_FRAME_H */
