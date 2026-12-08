/* F7 and F8, and --finish, in a development build (src/game/develop.h): the
   flight ends as won or as lost on demand, through the game's own end of
   it, where the next frame takes it up as when the game ends it itself.

   Won is what the flight does when the last target falls
   (plr_flight.c, the update after the objects move): the phase
   accomplished (4), its stage and time from 0. Lost is what a mission's
   event does when its failures reach the mission's limit (441E4.c,
   evt_count_objs): the phase failed (0x10), flt_ending set and the game's
   result not ok. Both only while the player flies (phase 1), as the game
   ends it; the phases that follow (the replay, the debrief) are the
   game's.

   The landing some missions offer after they are won (phase 0x100) is
   flown too, and ends either way as when its approach runs out of time
   (19078.c, plr_land): the phase failed, the mission still won. Left
   alone, that takes the game a minute and a half.

   It also says when the player starts flying (phase 1), once a flight. */
REPLACES(flt_frame)

#include "develop.h"

static int flies_said; /* the player's start of this flight is said */

void flt_frame(void)
{
    int landing = flt_phase == 0x100;

    if (flt_phase == 1 && !flies_said)
    {
        flies_said = 1;
        alphaville_develop_flies(flt_mission);
    }
    else if (flt_phase != 1 && !landing)
        flies_said = 0;
    int how = alphaville_develop_finish(flt_phase != 1 && !landing ? -1 : sys_paused ? 0 : 1);

    if (how)
    {
        alphaville_develop_finished(how, flt_mission, landing);
        if (landing)
        {
            flt_phase = 0x10;
        }
        else if (how == ALPHAVILLE_FINISH_WON)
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
