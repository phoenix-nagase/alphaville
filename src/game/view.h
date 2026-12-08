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

/* The settings: wide, 1 for a wide view in the flight; hud_edges, 1 for
   the HUD's side elements at the sides of the wide view, 0 for the whole
   HUD in the middle, as on the console. */
void alphaville_view_init(int wide, int hud_edges);

/* A range of the HUD's packets kept to a side of the wide view
   (Bellissima's HUD_ANCHOR, which the prelude maps here). */
void alphaville_hud_anchor(int slot, const void *start, const void *end, int side);

/* At each frame's end: whether the next is drawn wide, and its sides. */
void alphaville_view_frame(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_VIEW_H */
