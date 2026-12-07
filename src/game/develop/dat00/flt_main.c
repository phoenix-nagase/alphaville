/* F7 and F8, and --finish, in a development build (src/game/develop.h): the
   flight ends as won or as lost on demand, through the game's own end of
   it, where the next frame takes it up as when the game ends it itself.

   Won is what the flight does when the last target falls
   (plr_flight.c, the update after the objects move): the phase
   accomplished (4), its stage and time from 0. Lost is what a mission's
   event does when its failures reach the mission's limit (441E4.c,
   evt_count_objs): the phase failed (0x10), flt_ending set and the game's
   result not ok. Both only while the player flies (phase 1), as the game
   ends it; the phases that follow (the replay, the landing, the debrief)
   are the game's. */
REPLACES(flt_frame)

#include "develop.h"

void flt_frame(void)
{
    int how = alphaville_develop_finish(flt_phase != 1 ? -1 : sys_paused ? 0 : 1);

    if (how)
    {
        alphaville_develop_finished(how, flt_mission);
        if (how == ALPHAVILLE_FINISH_WON)
        {
            flt_phase = 4;
        }
        else
        {
            flt_ending = 1;
            flt_phase = 0x10;
            game_state->ok = 0;
        }
        plr_stage_time = 0;
        plr_stage = 0;
        flt_phase_time = 0;
    }
    BELLISSIMA(flt_frame)();
}
