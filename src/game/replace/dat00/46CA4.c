/* The game program's pad reading: the host's keyboard and game controllers
   (src/input.h) are the controller in the first port, decoded as the pad
   driver's buffer was; the other ports, and a multitap's, are empty. */
REPLACES(pad_decode_all)

#include "../../../input.h"

void pad_decode_all(void)
{
    /* As the buffer was read: by halfwords. */
    unsigned short record[ALPHAVILLE_PAD_RECORD / 2];
    unsigned short none[ALPHAVILLE_PAD_RECORD / 2] = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };
    int i;

    alphaville_input_read((unsigned char *)record);
    pad_multitap = 0;
    pad_decode((char *)record, 0);
    for (i = 1; i < 8; i++)
        pad_decode((char *)none, i);
}
