/* The console's Kanji ROM for the Japanese releases: the glyphs the BIOS's
   Krom2RawAdd gives by their Shift JIS codes, which the game draws its menu
   captions with (src/game/replace/dat00/font_kanji.c). The ROM is the
   console's, on no disc; the port's are the Shinonome 16-dot font's, which
   is in the public domain (kanji_shinonome.c, written by
   tools/shinonome.py; docs/architecture.md, "Every release in one
   binary"). */
#ifndef ALPHAVILLE_KANJI_H
#define ALPHAVILLE_KANJI_H

/* JIS X 0208's rows 1 to 8 and 16 to 84, 94 codes each: a glyph's 15 rows
   of 16 dots, each the word a little-endian host reads from the ROM's two
   bytes (the left eight dots first, the leftmost in the top bit). */
extern const unsigned short alphaville_kanji_glyphs[7238][15];

/* The glyph of a Shift JIS code (0x889F), as the ROM's 15 rows; a blank one
   for a code that has none. */
const unsigned short *alphaville_kanji_glyph(int code);

/* Glyphs asked for, and of them those with dots, since the start: what a
   development build says at --quit. */
extern unsigned int alphaville_kanji_given, alphaville_kanji_dotted;

#endif /* ALPHAVILLE_KANJI_H */
