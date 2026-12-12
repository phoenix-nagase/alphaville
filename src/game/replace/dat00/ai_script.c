/* The player's track on the clock (docs/architecture.md, "What the clock
   runs"). tgt_frame, in the game's step, adds the player's place to the
   debriefing's log on the steps of the mode's count that 120 divides
   (every four seconds), while the player flies. Here the place is logged
   in the logic step that holds that time (src/game/timed.h), and
   tgt_frame, when its step then reads the same count, is shown a log with
   no room, the one thing its test of the count leads to. With logic steps
   of 1 the time lies in the game's own step, and tgt_frame logs it as on
   the console. */
REPLACES(tgt_frame)

#include "timed.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

void alphaville_track_timed(void)
{
    if (!alphaville_timed_every(ALPHAVILLE_TIMED_MODE, 120, 0))
        return;
    if (!debrief_log_room || flt_phase != 1)
        return;
    debrief_log_track();
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_event("track", sys_frame_count, "clock");
#endif
}

void tgt_frame(void)
{
    int room = debrief_log_room;

    if (alphaville_timed_served(ALPHAVILLE_TIMED_MODE, sys_frame_count))
    {
        debrief_log_room = 0;
        BELLISSIMA(tgt_frame)();
        debrief_log_room = room;
        return;
    }
    BELLISSIMA(tgt_frame)();
#ifdef ALPHAVILLE_DEVELOPMENT
    if (debrief_log_room != room)
        alphaville_develop_event("track", sys_frame_count, "step");
#endif
}
