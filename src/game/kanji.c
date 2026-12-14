/* The Kanji ROM's glyphs by Shift JIS code (kanji.h). */
#include "kanji.h"

unsigned int alphaville_kanji_given, alphaville_kanji_dotted;

static const unsigned short kanji_blank[15];

/* The table's slot of JIS X 0208's row (1 to 94), or -1. */
static int kanji_row(int row)
{
    if (row >= 1 && row <= 8)
        return row - 1;
    if (row >= 16 && row <= 84)
        return row - 16 + 8;
    return -1;
}

const unsigned short *alphaville_kanji_glyph(int code)
{
    int s1 = (code >> 8) & 0xFF, s2 = code & 0xFF;
    const unsigned short *g = kanji_blank;
    int row, col, slot, i;

    alphaville_kanji_given++;
    /* Shift JIS: a lead byte for each two rows, the second byte the row of
       the two and the column */
    if (((s1 >= 0x81 && s1 <= 0x9F) || (s1 >= 0xE0 && s1 <= 0xEF)) && s2 >= 0x40 && s2 <= 0xFC &&
        s2 != 0x7F)
    {
        row = (s1 < 0xA0 ? s1 - 0x81 : s1 - 0xC1) * 2 + 1;
        if (s2 >= 0x9F)
        {
            row++;
            col = s2 - 0x9E;
        }
        else
            col = s2 < 0x7F ? s2 - 0x3F : s2 - 0x40;
        slot = kanji_row(row);
        if (slot >= 0)
            g = alphaville_kanji_glyphs[slot * 94 + col - 1];
    }
    for (i = 0; i < 15; i++)
    {
        if (g[i])
        {
            alphaville_kanji_dotted++;
            break;
        }
    }
    return g;
}
