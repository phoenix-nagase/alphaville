/* text=vector: the HUD's and the menus' text, numbers and marks drawn as
   the port's own strokes (glyphs.h) at the window's resolution, where the
   game draws them from its textures (docs/hud-vector.md). */
#ifndef ALPHAVILLE_TEXT_H
#define ALPHAVILLE_TEXT_H

#ifdef __cplusplus
extern "C" {
#endif

/* The setting: 1 for text=vector. */
void alphaville_text_apply(int vector);

/* The screens whose textures have shapes. */
enum
{
    ALPHAVILLE_TEXT_NONE,
    ALPHAVILLE_TEXT_FLIGHT, /* the flight and the demo: the HUD's page */
    ALPHAVILLE_TEXT_MENUS   /* the title's and the briefings' screens: their fonts */
};

/* At each frame's end (view.c): the screen the next is drawn in. The
   shapes for its textures are given to PsyCross when the screen changes
   or its textures do, and taken away when it is left. */
void alphaville_text_frame(int screen);

/* A test's counts: since the start, the primitives drawn as shapes, and
   those of a page with shapes that had none; the screen whose shapes are
   given now (ALPHAVILLE_TEXT_*), how many parts of its textures have one,
   and whether the textures were found as expected (their sum). */
void alphaville_text_counts(unsigned int *drawn, unsigned int *missed);
int alphaville_text_screen(int *shapes, int *found);

/* A development build's lines (--log text has the second): the counts,
   and the parts of the screen's pages drawn without a shape since its
   shapes were given, each with how many times. At the end, and when a
   screen is left. */
void alphaville_text_report(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_TEXT_H */
