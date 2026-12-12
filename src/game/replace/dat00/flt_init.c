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

/* Behind the aircraft (cam_mode 2), the speed and the altitude the game
   shows at the screen's sides in the place of the cockpit's tapes are the
   screen's: while the look turns the view (fx_spawn.c), the HUD's middle
   moves with the aircraft's nose, and these stay where the game puts them
   (hud_init.c, alphaville_hud_keep). In the cockpit, the tapes go with the
   nose as the rest of the middle does. */
REPLACES(hud_draw_gauges)

extern int alphaville_cam_turned;
void alphaville_hud_keep(const void *packet); /* hud_init.c */

/* This frame's packets of the speed and the altitude kept, for --log
   camera (src/game/develop/dat00/flt_main.c); hud_init.c starts it at 0. */
int alphaville_gauges_kept;

void hud_draw_gauges(void)
{
    void *first = nextPrim(hud_ot);
    const char *t0 = (const char *)&hud_gauge_prims[disp_buf]->t[0];
    const char *t1 = (const char *)&hud_gauge_prims[disp_buf]->t[14];
    void *q;
    int n = 0;

    BELLISSIMA(hud_draw_gauges)();
    if (!alphaville_cam_turned || cam_mode != 2)
        return;
    for (q = nextPrim(hud_ot); q != first && n < 0x400; q = nextPrim(q), n++)
    {
        if ((const char *)q >= t0 && (const char *)q < t1)
        {
            alphaville_hud_keep(q);
            alphaville_gauges_kept++;
        }
    }
}

#ifdef ALPHAVILLE_DEVELOPMENT
/* --log hud (1CEC8.c): which of the gauges' packets q is */
#include "develop.h"
#define GAUGE_FIELD(f, E) { "gauge." #f, (unsigned long)&((HudGaugePrims *)0)->f, sizeof(((HudGaugePrims *)0)->f), sizeof(E) }

const char *alphaville_hud_part_gauges(const void *q, int *index)
{
    static const AlphavilleHudField fields[] = {
        GAUGE_FIELD(l0, LINE_F3), GAUGE_FIELD(l1, LINE_F3), GAUGE_FIELD(l2, LINE_F4), GAUGE_FIELD(l3, LINE_F2),
        GAUGE_FIELD(s, SPRT),     GAUGE_FIELD(g, POLY_G4),  GAUGE_FIELD(t, SPRT),     GAUGE_FIELD(tp, DR_TPAGE),
    };

    return alphaville_hud_field(hud_gauge_prims[disp_buf], fields, sizeof(fields) / sizeof(fields[0]), q, index);
}
#endif
