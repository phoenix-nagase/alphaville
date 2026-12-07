/* The mission block's sections on a 64-bit host.

   Why: the mission block, as loaded from the disc, starts with a flag and
   the offsets of its twelve sections, words, which flt_link_mission turns
   into addresses in place the first time (Bellissima's Reloc, whose
   offsets are declared as pointers). A word cannot hold a host's 64-bit
   address, and the pointers' size moves the offsets in the record. Here
   the offsets are read as words and the sections found from them each
   time, the block left as it was loaded; nothing else reads it. */
REPLACES(flt_link_mission)

int flt_link_mission(Reloc *arg)
{
    const int *off = (const int *)arg + 1;
    char *p;
    int v;

    /* As the console's: the first link clears the flag. */
    *(int *)arg = 0;

#define SECTION(i) ((char *)arg + off[i])
    p = SECTION(0);
    flt_placement_count = *(int *)p;
    flt_placements = (Placement *)(p + 4);

    p = SECTION(1);
    flt_point_count = *(int *)p;
    flt_points = p + 4;

    p = SECTION(2);
    death_spec_count = *(int *)p;
    death_specs = p + 4;

    p = SECTION(3);
    ai_pilot_spec_count = *(int *)p;
    ai_pilot_specs = (AiPilotSpec *)(p + 4);

    p = SECTION(4);
    ai_surface_spec_count = *(int *)p;
    ai_surface_specs = (AiSurfaceSpec *)(p + 4);

    p = SECTION(5);
    ai_ac_spec_count = *(int *)p;
    ai_ac_specs = (AiAcSpec *)(p + 4);

    p = SECTION(6);
    mnv_node_count = *(int *)p;
    mnv_nodes = (MnvNode *)(p + 4);

    p = SECTION(7);
    ai_script_node_count = *(int *)p;
    ai_script_nodes = p + 4;

    p = SECTION(8);
    evt_count = *(int *)p;
    evt_table = (EvtEntry *)(p + 4);

    flt_mission_info = (MissionInfo *)SECTION(9);

    p = SECTION(10);
    flt_map_obj_kind_count = *(int *)p;
    flt_map_obj_kinds = (MapObjKind *)(p + 4);

    p = SECTION(11);
    v = *(int *)p;
    flt_map_obj_place_count = v;
    flt_map_obj_places = p + 4;
#undef SECTION

    return v;
}
