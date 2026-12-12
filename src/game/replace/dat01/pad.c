/* The movie player's pad reading, which Start passes the movie with: the
   host's keyboard and game controllers (src/platform/input.h), as in the game
   program (../dat00/pad_init.c). */
REPLACES(pad_decode_all)

#include "../../../platform/input.h"

void pad_decode_all(void)
{
    u16 record[ALPHAVILLE_PAD_RECORD / 2];
    u16 none[ALPHAVILLE_PAD_RECORD / 2] = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };
    int i;

    alphaville_input_read((unsigned char *)record);
    pad_multitap = 0;
    pad_decode(record, 0);
    for (i = 1; i < 8; i++)
        pad_decode(none, i);
}
