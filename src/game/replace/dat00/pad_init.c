/* The game program's pad reading: the host's keyboard and game controllers
   (src/platform/input.h) are the controller in the first port, decoded as the pad
   driver's buffer was; the other ports, and a multitap's, are empty. The
   vibration the game sends the first port's controller rumbles the game
   controller. */
REPLACES(pad_decode_all)
REPLACES(pad_set_act)

#include "../../../platform/input.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"

extern int alphaville_pad_between;
#endif

void pad_decode_all(void)
{
    /* As the buffer was read: by halfwords. */
    unsigned short record[ALPHAVILLE_PAD_RECORD / 2];
    unsigned short none[ALPHAVILLE_PAD_RECORD / 2] = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };
    int i;

    alphaville_input_read((unsigned char *)record);
#ifdef ALPHAVILLE_DEVELOPMENT
    /* --movie and --log trace, at the reads of the game's steps */
    if (!alphaville_pad_between)
        alphaville_develop_trace_read((unsigned char *)record);
#endif
    pad_multitap = 0;
    pad_decode(record, 0);
    for (i = 1; i < 8; i++)
        pad_decode(none, i);
}

/* The actuator bytes, low first: the game sends 0x140 (the motor on) and
   0x40 (off) to the first port (pad_vib_set_motor). */
void pad_set_act(int port, unsigned int v)
{
    BELLISSIMA(pad_set_act)(port, v);
    if (port == 0)
        alphaville_input_rumble((v >> 8) & 1);
}
