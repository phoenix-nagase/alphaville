/* --glyph-sheet FILE (development builds; docs/hud-vector.md, "Checking the
   shapes"): one HTML page with every shape text=vector gives (text.c) beside
   the game's sprite it stands for, to check by eye. text.c says each shape
   as it gives it and when a screen's are all given; the page is written once
   the flight's HUD and the menus' fonts have both been, and the program
   quits. */
#ifndef ALPHAVILLE_GLYPH_SHEET_H
#define ALPHAVILLE_GLYPH_SHEET_H

#ifdef __cplusplus
extern "C" {
#endif

/* The option: the file to write (opened at once). 0 when it cannot be. */
int alphaville_glyph_sheet_open(const char *path);

/* Whether a sheet is being made: text=vector's shapes are given whatever
   the setting. */
int alphaville_glyph_sheet_wanted(void);

/* The shapes given so far forgotten (PsyCross's were: another screen). */
void alphaville_glyph_sheet_clear(void);

/* A shape given: its group (the part of the page or the font: "digits",
   "words", ..., or the menus' font, "0" to "4"), its id within it (the text, or the character),
   the texels it stands for (u, v, w, h of the page), PsyCross's shape and
   the palette's entry it is drawn in. */
void alphaville_glyph_sheet_add(const char *group, const char *id, int page, int u, int v, int w, int h, int shape,
                                int ink);

/* A screen's shapes all given (ALPHAVILLE_TEXT_FLIGHT or _MENUS): its rows
   made from the page at page_x, page_y of video memory (256 by 256 texels
   of 16 colours) and the palette at clut (a primitive's clut field). The
   first time for each screen; the page written after both. */
void alphaville_glyph_sheet_done(int screen, int page_x, int page_y, int clut);

/* At --quit: a sheet not written yet is said to be, with what was missing. */
void alphaville_glyph_sheet_end(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_GLYPH_SHEET_H */
