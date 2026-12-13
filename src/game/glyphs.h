/* The port's own letters, digits and marks, as strokes (glyphs.c): what
   text=vector draws the HUD's and the menus' text with (text.h,
   docs/hud-vector.md). They are the port's design, drawn for it on a grid;
   nothing of them is taken from the game's fonts or textures. */
#ifndef ALPHAVILLE_GLYPHS_H
#define ALPHAVILLE_GLYPHS_H

#include <PsyX/PsyX_public.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A glyph's grid: capitals and digits stand from 0 (their top) to
   ALPHAVILLE_GLYPH_CAP (the line they stand on), small letters from
   ALPHAVILLE_GLYPH_SMALL, and tails reach ALPHAVILLE_GLYPH_TAIL; most are
   4 units wide. The strokes are the pen's middle. */
#define ALPHAVILLE_GLYPH_CAP 6.0f
#define ALPHAVILLE_GLYPH_SMALL 2.0f
#define ALPHAVILLE_GLYPH_TAIL 8.0f

/* Whether there is a glyph for the character (a space is one, of no
   strokes). */
int alphaville_glyph_has(int c);

/* The glyph's width on the grid, 0 for a character without one. */
float alphaville_glyph_width(int c);

/* How wide the text's ink is with a grid unit of `unit` across, a pen
   `pen` wide and `gap` between two glyphs' ink (all in one measure, the
   console's pixels where the HUD uses it). */
float alphaville_glyphs_measure(const char *text, float unit, float pen, float gap);

/* The text's strokes for a pen `pen` wide: its capitals' ink from x to
   x + w across (the glyphs' widths and the gaps of `gap` between them
   fitted to it) and from y to y + h down. They are added to out, at most
   max; returns how many the text has (which may be more than max: none of
   those past it are written). Characters without a glyph are left out as
   spaces are kept. */
int alphaville_glyphs_fit(const char *text, float x, float y, float w, float h, float pen, float gap,
                          PsyX_VectorStroke *out, int max);

/* The same with the lines of the small letters given: where their tops
   are below the capitals' (small) and how far tails reach below the line
   the letters stand on (tail), both as parts of the capitals' height; the
   grid's are a third each. Only small letters and marks with tails are
   drawn by them: a capital's shape is not bent. */
int alphaville_glyphs_fit_lines(const char *text, float x, float y, float w, float h, float pen, float gap,
                                float small, float tail, PsyX_VectorStroke *out, int max);

/* The same with the grid's unit across given, not fitted: the ink starts
   at x and is as wide as alphaville_glyphs_measure says. */
int alphaville_glyphs_set(const char *text, float x, float y, float unit, float h, float pen, float gap,
                          PsyX_VectorStroke *out, int max);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_GLYPHS_H */
