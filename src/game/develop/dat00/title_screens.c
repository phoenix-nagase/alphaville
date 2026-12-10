/* --mission N, in a development build (src/game/develop.c): the title starts
   mission N as the game's FREE MISSION list does, without the menus, the
   first time its top menu runs. The game then shows the mission's briefing
   and aircraft selection, and flies it.

   As title_game_update does when the list's mission is chosen (its states
   1, 2 and 4, with the defaults title_game_init gives): the mission, its
   stage and route as title_free_mission_step sets them, the middle of the
   three levels and the first aircraft line-up, the free mission's own slot
   record and flag. Unlike the list, it starts a mission the save has not
   unlocked too (the list offers those save_sys_rec flags).

   With --fly, the game goes from there to the flight (its mode 4), as the
   aircraft selection does when its aircraft is chosen (70DCC.c), without
   the menus between: the mission and no wingman as brief_init sets them,
   and the aircraft the selection's cursor starts on, the save's last if
   it is offered, else the first offered (as acsel's init finds them).
   The game's state is then the menus' at the flight's start, but for what
   they keep for the save: the mission marked seen, the aircraft's count
   of flights and the save file's copy of the slot. */
REPLACES(title_screen_update)

#include "develop.h"

/* 5AF00.c's: each mission's stage, plus one (0: not a mission). */
extern int mission_stage_tbl[34];

void title_screen_update(void)
{
    BELLISSIMA(title_screen_update)();

    if (alphaville_develop_mission > 0 && title_screen == 0 && !sys_mode_done)
    {
        int i = alphaville_develop_mission;

        alphaville_develop_mission = 0;
        alphaville_develop_started(i, msel_choice_names[i - 1]);

        /* --expert: the options' expert controls, whatever the save has
           (the title's own start of a game sets the word from this bit) */
        if (alphaville_develop_expert)
            pad_mode_flags &= ~1;
        W->expert_ctrl = (pad_mode_flags & 1) ? 1 : 0;
        W->level = 1;
        W->ac_set = 0;
        W->alt_route = (i == 0x15 || i == 0x18 || i == 0x1B || i == 0x1D) ? 1 : 0;
        W->mission = i - 1;
        W->stage = mission_stage_tbl[i] - 1;

        save_slot_rec = &title_free_slot;
        W->flags |= 0x400;
        save_slot_init(&title_free_slot);
        save_slot_new_free_mission();

        menu_enter_from_title();
        sys_mode_done = 1;
        sys_next_mode = 3;

        if (alphaville_develop_fly)
        {
            int ac = save_slot_rec->last_ac;
            int k;

            if (ac < 0 || ac >= 16 || !save_slot_rec->ac_seen[ac])
            {
                for (k = 0; k < 16 && !save_slot_rec->ac_seen[k]; k++)
                    ;
                ac = k < 16 ? k : 0;
            }
            W->aircraft = ((unsigned char *)menu_ac_types)[ac];
            W->wingman = -1;
            W->wingman_ac = -1;
            W->wingman_order = -1;
            W->aces_down = save_slot_rec->aces_down;
            save_sys_rec->flags = W->flags;
            sys_next_mode = 4;
        }
    }
}
