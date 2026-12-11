/* For the motion trace (src/platform/trace.h, PsyCross): the display list each
   display slot draws, by the slot. */
REPLACES(disp_slot_draw)

#include "../../../platform/trace.h"

void PsyX_Trace_List(int list); /* PsyCross */

void disp_slot_draw(void *arg)
{
    PsyX_Trace_List(ALPHAVILLE_TRACE_LIST + (int)((DispSlot *)arg - disp_slots));
    BELLISSIMA(disp_slot_draw)(arg);
}
