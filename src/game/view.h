/* The flight's wide view (docs/architecture.md, "Widescreen"): with the
   widescreen setting, the flight and the demo fill a window wider than 4:3,
   the game culling what it projects past the wider sides; the other screens
   keep the console's 4:3, with black bars. */
#ifndef ALPHAVILLE_VIEW_H
#define ALPHAVILLE_VIEW_H

#ifdef __cplusplus
extern "C" {
#endif

/* The screen's sides for the flight's clip masks (Bellissima's
   DISP_CLIP_LEFT and DISP_CLIP_RIGHT, which the prelude maps here): 0 and
   320, or past them by the wide view's margin. */
extern int alphaville_view_left;
extern int alphaville_view_right;

/* The setting: 1 for a wide view in the flight. */
void alphaville_view_init(int wide);

/* At each frame's end: whether the next is drawn wide, and its sides. */
void alphaville_view_frame(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_VIEW_H */
