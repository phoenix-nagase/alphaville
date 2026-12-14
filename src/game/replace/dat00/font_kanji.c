/* The Kanji ROM's glyphs, blank.

   Why: the Japanese releases draw some of their text, the captions under
   the menus, from the console's Kanji ROM, whose glyphs the BIOS's
   Krom2RawAdd gives by their Shift JIS codes. The ROM is the console's, not
   on the disc, and the port has none (PsyCross's Krom2RawAdd gives no
   address); each glyph is then what these functions make of a ROM with no
   dots set: its cells cleared. The other releases never call them. */
REPLACES(font_kanji_glyph16)
REPLACES(font_kanji_glyph12)

/* 120 bytes of pixel pairs, then cleared to 0x80. */
void font_kanji_glyph16(u8 *dst, int arg)
{
    int i;

    (void)arg;
    for (i = 0; i < 0x80; i++)
        dst[i] = 0;
}

/* 0x48 bytes of 4-bit pixels, for the 12-dot size. */
void font_kanji_glyph12(u8 *d, int code)
{
    int i;

    (void)code;
    for (i = 0; i < 0x48; i++)
        d[i] = 0;
}
