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

   It also says when the player starts flying (phase 1), once a flight;
   and the largest box of ground the map is drawn from, for the wide view's
   tests (map_find_rows, map_find_rows_high). */
REPLACES(flt_frame)
REPLACES(map_find_rows)
REPLACES(map_find_rows_high)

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

/* The box map_find_rows leaves in the scratchpad, in cells; an empty one
   (no ground in view) is 0 by 0. */
static void map_box(Scratch3F24 *w)
{
    if (w->s.map.area.box.x1 >= w->s.map.area.box.x0)
        alphaville_develop_map_box(w->s.map.area.box.x1 - w->s.map.area.box.x0 + 1,
                                   w->s.map.area.box.z1 - w->s.map.area.box.z0 + 1);
}

/* Now and then, the box for every heading at the camera's height and
   pitch, the camera put back after: the largest box comes from a heading
   along x or z, which a flight may not take. */
static void map_sweep(Scratch3F24 *w, void (*find)(Scratch3F24 *))
{
    static int calls;
    CamObj saved;
    int yaw;

    if (calls++ % 300)
        return;
    saved = cam_obj;
    for (int low = 0; low < 2; low++)
    {
        /* at the camera's height, and just above the sea, where the
           horizon is furthest */
        if (low)
            cam_obj.m.pos.vy = -0x10000;
        for (yaw = 0; yaw < 0x1000; yaw += 0x20)
        {
            cam_obj.m.rot.yaw = yaw;
            mat_from_angles(&cam_obj.m.rot.pitch, cam_obj.imat.f, (short *)&cam_obj.mat);
            find(w);
            map_box(w);
        }
    }
    cam_obj = saved;
}

void map_find_rows(Scratch3F24 *w)
{
    map_sweep(w, BELLISSIMA(map_find_rows));
    BELLISSIMA(map_find_rows)(w);
    map_box(w);
}

void map_find_rows_high(Scratch3F24 *w)
{
    map_sweep(w, BELLISSIMA(map_find_rows_high));
    BELLISSIMA(map_find_rows_high)(w);
    map_box(w);
}
