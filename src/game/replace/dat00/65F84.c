/* The menus' background load after a mission (the debriefing's): it loads
   two entries, the aircraft set's and the mission's, through a list of two
   entry numbers, which cdq_load_list turns into the addresses they load to.
   The game passes &menu_entry_ac as that list, for menu_entry_ac and
   menu_entry_mission, two commons the console's linker put one after the
   other; a host's need not, and the second number was read from whatever
   followed menu_entry_ac (a null entry, and a load of the whole disc to
   the heap). Here the list is an array, copied back into the two. To be
   dropped when Bellissima makes them one object. */
REPLACES(menu_init_async)

void menu_init_async(void)
{
    int o1, o2;
    int ids[2];

    menu_init_common();
    sys_reset_state();
    func_8007E6AC();
    disp_init_slots(disp_w, disp_h, 8, 0);
    menu_init_slots();
    disp_slots_setup();
    menu_load_done = 0;
    menu_heap_mark = sys_heap_used;
    cdq_set_load_area(sys_heap_used + (intptr_t)sys_heap, 0, 0x100000, 0);
    if (game_state->ok == 0) {
        menu_entry_ids(&o1, &o2, 0, 0);
    } else {
        menu_entry_ids(&o1, &o2, 1, 0);
    }
    ids[0] = o2;
    ids[1] = o1;
    /* Fills in the addresses at once; the load follows. */
    cdq_load_list(ids, 2, (intptr_t)menu_load_done_cb);
    menu_entry_ac = ids[0];
    menu_entry_mission[0] = ids[1];
    sys_heap_alloc(0x100000);
    menu_alloc_prims_min();
    menu_init_result_state();
}
