/* The Kanji ROM's glyphs from the port's font.

   Why: the Japanese releases draw some of their text, the captions under
   the menus, from the console's Kanji ROM, whose glyphs the BIOS's
   Krom2RawAdd gives by their Shift JIS codes. The ROM is the console's, not
   on the disc, and PsyCross's Krom2RawAdd gives no address; and the game
   takes its answer as an int, which cannot hold a host's pointer. These
   are Bellissima's, reading the glyph from ../../kanji.h instead, the
   Shinonome font's in the ROM's form: 16 dots by 15, two bytes a row. The
   16-dot size expands each row's dots to 4-bit pixels; the 12-dot size is
   made from the same glyph by the game's own shading (ROW1 and ROW2,
   Bellissima's). The other releases never call them. */
REPLACES(font_kanji_glyph16)
REPLACES(font_kanji_glyph12)

/* The heap's blocks at the console's sizes.

   Why: a record with a pointer is larger on a host, so the game's blocks
   take more of its heap than on the console, and the game reads how much
   is left (the replay's length, flt_init). Each block is counted at its
   console size as well (memory.h): the game's limit, 0x138800, applies to
   that count, and the host's bytes beyond it go in the room the port's heap
   has after the console's (ALPHAVILLE_HEAP_ROOM). A development build's
   --trace-draw also says each block: where, how long, and which function
   took it (as an offset from this function), so that tools/drawtrace.py
   names what the drawing changed in the heap by the function that
   allocated it. */
REPLACES(sys_heap_alloc)

#include "../../kanji.h"

#ifdef ALPHAVILLE_DEVELOPMENT
#include "../../develop.h"
#ifdef _MSC_VER
#include <intrin.h>
#pragma intrinsic(_ReturnAddress)
#define RETURN_ADDRESS() _ReturnAddress()
#else
#define RETURN_ADDRESS() __builtin_return_address(0)
#endif
#endif

/* Bellissima's, with the console's count of the heap beside the host's. */
char *sys_heap_alloc(int n)
{
    char *p = sys_heap + sys_heap_used;
    int over = alphaville_heap_taken(sys_heap_used, n);

    if (n == 0)
        return p;
    sys_heap_used += n;
    if ((unsigned)(sys_heap_used - over) > 0x138800 || (unsigned)sys_heap_used > ALPHAVILLE_HEAP_SIZE)
        return 0;
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_heap(p, n, (const char *)RETURN_ADDRESS() - (const char *)&sys_heap_alloc);
#endif
    return p;
}

/* 15 rows of 16 pixels, two to a byte (7 the left one, 0x70 the right
   one), 120 bytes, then cleared to 0x80. */
void font_kanji_glyph16(u8 *dst, int arg)
{
    const unsigned short *src = alphaville_kanji_glyph(arg);
    int i = 0, row, b;

    for (row = 0; row < 15; row++)
    {
        /* the low byte's dots, then the high byte's, from the top bit */
        static const unsigned short first[8] = { 0x80, 0x20, 0x8, 0x2, 0x8000, 0x2000, 0x800, 0x200 };

        for (b = 0; b < 8; b++)
        {
            int t = (src[row] & first[b]) ? 7 : 0;

            dst[i++] = (u8)((src[row] & (first[b] >> 1)) ? (t | 0x70) : t);
        }
    }
    for (; i < 0x80; i++)
        dst[i] = 0;
}

/* 0x48 bytes of 4-bit pixels, the glyph at three quarters with the merged
   pixels shaded: Bellissima's. */
void font_kanji_glyph12(u8 *d, int code)
{
    const u16 *s;
    u8 *p;
    u32 r, r2;
    int v, k;

    s = alphaville_kanji_glyph(code);
    k = 7;
    p = d;
    do {
        r = s[0];
        ROW1(0)
        ROW1(8)
        s++;
        r = s[0];
        r2 = s[1];
        ROW2(0)
        ROW2(8)
        if ((intptr_t)p >= (intptr_t)d + 0x42)
            break;
        s += 2;
        r = s[0];
        ROW1(0)
        ROW1(8)
        s++;
    } while ((intptr_t)p < (intptr_t)d + 0x48);
}
