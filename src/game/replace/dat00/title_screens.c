/* The Extras' starts from the title (src/game/extras.h, docs/extras.md):
   the level select and the game's own model viewer, entered from the
   title's top menu at its next frame after the settings menu asks.

   The level select starts a mission as the game's FREE MISSION list does,
   without the menus: as title_game_update does when the list's mission is
   chosen (its states 1, 2 and 4): the mission, its stage and route as
   title_free_mission_step sets them, the level chosen, the line-up of the
   aircraft chosen, the free mission's own slot record and flag. Unlike the
   list, it starts a mission the save has not reached too, in any of the 24
   aircraft the player can fly (the list offers those of save_sys_rec's
   missions and ac_flown, and the list itself only once the campaign is
   won in both line-ups). The game then shows the mission's briefing and
   aircraft selection, with the aircraft chosen offered and the cursor on
   it, and flies it.

   Flown at once (the menu's Fly, a development build's --fly), the game
   goes from there to the flight (its mode 4), as the aircraft selection
   does when its aircraft is chosen (brief_main.c), without the menus between:
   the mission, its targets and no wingman as brief_init sets them (the
   debriefing looks each kill up among the targets), and the aircraft
   chosen, or the one the selection's cursor starts on (the save's last if
   it is offered, else the first offered, as acsel's init finds them). The
   game's state is then the menus' at the flight's start, but for what
   they keep for the save: the mission marked seen, the aircraft's count
   of flights and the save file's copy of the slot.

   The save. A start the FREE MISSION list could have made (the list
   offered, the mission reached, the aircraft offered) plays as FREE
   MISSION: the game keeps the mission's records in the shared record
   (save_sys_rec: its best time, the kills, the play time) and offers to
   save them in the list after the flight, as after any free mission.
   Any other start leaves the save's progress as it was: the shared
   record's progress (its first 0x202 bytes: the missions reached and
   cleared, the best times, the totals, the rank, the aircraft and the
   unlocks) is kept aside as the mission starts and put back when the
   title comes again after it (a flight won, lost or left, or an ending),
   before anything can write the card, and the title opens at its top
   menu, not at the FREE MISSION list with its save. So a mission the save
   has not reached is never marked reached or cleared, and no record of it
   is kept. The options (the key and game configurations, later in the
   record) are left as the player set them.

   The viewer is the game's MODEL DISPLAY, which its OPTIONS offer once
   every aircraft of the rank grid is earned (save_sys_rec's unlocks bit
   3): the title's screen 3, options screen 4 (keycfg.c, opt_update;
   save_card.c, viewer_update). Its list of 47 models (× or START shows one),
   then the model turned with the d-pad, nearer with R1 or R2 and further
   with L1 or L2, the next of the file's models with × or START, back to
   the list with △; the port turns it with the mouse dragged over the
   window and the look too (controls.cfg's lookx and looky), and the
   wheel moves it nearer. △ from
   the list, the title's top menu again (the game's own way out is to the
   OPTIONS list).

   A development build's --mission N (develop.h) is a level select's start
   of mission N at the middle level, in the aircraft the selection starts
   on, flown at once with --fly, taken at the first frame of the title's
   top menu. */
REPLACES(title_screen_update)
REPLACES(title_story_frame)

#include "dat00/opt.h"
#include "extras.h"
#include "../../../platform/overlay.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

/* title_init.c's: each mission's stage, plus one (0: not a mission). */
extern int mission_stage_tbl[34];
/* brief_main.c's: the missions' names, the objects' (the aircraft's first), the
   two line-ups. */
extern char *msel_choice_name_tbl[];
extern char *menu_obj_name_tbl[];
extern char menu_ac_order_0[];
extern char menu_ac_order_1[];
/* save_card.c's: the viewer's. */
extern short viewer_rot[3];
extern int viewer_rot_x;
extern int viewer_mode;
extern int viewer_model;
extern int viewer_model_count;
extern int viewer_sel;
extern int viewer_obj_ids[47];
extern int title_phase;
/* brief_main.c's: the faces the viewer's last frame drew as meshes. */
extern int alphaville_mmdl_faces;

/* The shared record's progress: everything before last_slot, and the
   unlocks after it. */
#define EXTRAS_PROGRESS 0x202

/* A start that leaves the save's progress as it was: the progress kept
   aside, put back when the title comes again. */
static int extras_trial;
static unsigned char extras_progress[EXTRAS_PROGRESS];

/* The viewer was entered from the Extras; what it last said of its turn. */
static int extras_viewer;
static int extras_viewer_said[4];

/* The opening and ending share the same story player. Satisfy its
   Triangle modifier for a fresh Start press only in the opening, so
   the game still stops the narration and finishes the scene itself. */
int title_story_frame(int ending)
{
    int held = pad_held;
    int result;

    if (!ending && (pad_pressed & 0x02000000))
        pad_held |= 0x08000000;
    result = BELLISSIMA(title_story_frame)(ending);
    pad_held = held;
    return result;
}

const char *alphaville_extras_mission_name(int mission)
{
    if (mission < 1 || mission > ALPHAVILLE_EXTRAS_MISSIONS || mission_stage_tbl[mission] == 0)
        return NULL;
    return msel_choice_name_tbl[mission - 1];
}

const char *alphaville_extras_aircraft_name(int aircraft)
{
    if (aircraft < 0 || aircraft >= ALPHAVILLE_EXTRAS_AIRCRAFT)
        return NULL;
    return menu_obj_name_tbl[aircraft];
}

/* The aircraft's line-up (0 NORMAL, 1 EXTRA; the NORMAL one's when it is
   in both) and its place in it, or -1. */
static int extras_lineup(int aircraft, int *set)
{
    int i;

    for (*set = 0; *set < 2; (*set)++)
    {
        const char *order = *set ? menu_ac_order_1 : menu_ac_order_0;

        for (i = 0; i < 16; i++)
            if ((unsigned char)order[i] == aircraft)
                return i;
    }
    *set = 0;
    return -1;
}

int alphaville_extras_free_mission(void)
{
    return save_sys_rec && (save_sys_rec->unlocks & 2);
}

int alphaville_extras_mission_reached(int mission)
{
    if (!save_sys_rec || !alphaville_extras_mission_name(mission))
        return 0;
    return (save_sys_rec->missions[mission - 1] & 3) != 0;
}

int alphaville_extras_aircraft_offered(int aircraft)
{
    int set;

    if (!save_sys_rec || extras_lineup(aircraft, &set) < 0)
        return 0;
    if (set == 1 && !(save_sys_rec->unlocks & 1))
        return 0;
    return save_sys_rec->ac_flown[aircraft] >= -1;
}

/* A digest of the shared record's progress (FNV-1a), for the log. */
static unsigned int extras_digest(const unsigned char *p, int n)
{
    unsigned int h = 2166136261u;
    int i;

    for (i = 0; i < n; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

/* Mission i from the title, at a level, in an aircraft (-1: the
   selection's first), flown at once or through the menus. */
static void extras_start(int i, int level, int aircraft, int fly)
{
    int set = 0;
    int place = aircraft >= 0 ? extras_lineup(aircraft, &set) : -1;
    int trial = !(alphaville_extras_free_mission() && alphaville_extras_mission_reached(i) &&
                  (aircraft < 0 || alphaville_extras_aircraft_offered(aircraft)));

    if (trial)
    {
        int k;

        for (k = 0; k < EXTRAS_PROGRESS; k++)
            extras_progress[k] = ((unsigned char *)save_sys_rec)[k];
        extras_trial = 1;
    }

#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_started(i, msel_choice_name_tbl[i - 1]);
    /* --expert: the options' expert controls, whatever the save has
       (the title's own start of a game sets the word from this bit) */
    if (alphaville_develop_expert)
        pad_mode_flags &= ~1;
#endif
    W->expert_ctrl = (pad_mode_flags & 1) ? 1 : 0;
    W->level = level;
    W->ac_set = set;
    W->alt_route = (i == 0x15 || i == 0x18 || i == 0x1B || i == 0x1D) ? 1 : 0;
    W->mission = i - 1;
    W->stage = mission_stage_tbl[i] - 1;

    save_slot_rec = &title_free_slot;
    W->flags |= 0x400;
    save_slot_init(&title_free_slot);
    save_slot_new_free_mission();
    /* the aircraft chosen offered by the selection, its cursor on it */
    if (place >= 0)
    {
        title_free_slot.ac_owned[place] = 1;
        title_free_slot.ac_seen[place] = 1;
        title_free_slot.last_ac = place;
    }

    menu_enter_from_title();
    sys_mode_done = 1;
    sys_next_mode = 3;

    if (fly)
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
        menu_mission = W->mission;
        menu_targets = (unsigned char *)menu_mission_targets(menu_mission);
        W->wingman = -1;
        W->wingman_ac = -1;
        W->wingman_order = -1;
        W->aces_down = save_slot_rec->aces_down;
        save_sys_rec->flags = W->flags;
        sys_next_mode = 4;
        aircraft = W->aircraft;
    }
    alphaville_extras_started(i, msel_choice_name_tbl[i - 1], level, aircraft,
                              alphaville_extras_aircraft_name(aircraft), fly, trial);
}

/* Back at the title after a start that leaves the save as it was: its
   progress put back, and the top menu in place of the FREE MISSION list. */
static void extras_trial_end(void)
{
    unsigned char *p = (unsigned char *)save_sys_rec;
    int changed = 0;
    int k;

    for (k = 0; k < EXTRAS_PROGRESS; k++)
    {
        changed += p[k] != extras_progress[k];
        p[k] = extras_progress[k];
    }
    extras_trial = 0;
    alphaville_extras_restored(changed, extras_digest(p, EXTRAS_PROGRESS));

    W->flags &= ~0x400;
    SYS->flags &= ~0x400;
    if (title_screen == 1)
    {
        title_screen = 0;
        title_screen_new = 1;
        /* as title_init_state does for the top menu */
        if (title_phase == 2)
        {
            cdq_stream_ctl(0, 0x800, 0x100);
            cdq_stream_ctl(1, 0, 0);
        }
    }
}

static void extras_viewer_say(const char *what)
{
    extras_viewer_said[0] = viewer_rot[1];
    extras_viewer_said[1] = viewer_rot_x;
    extras_viewer_said[2] = cam_view.eye.vz;
    extras_viewer_said[3] = viewer_model;
    alphaville_extras_viewer_said(what, viewer_sel, menu_obj_name_tbl[viewer_obj_ids[viewer_sel]],
                                  viewer_model + 1, viewer_model_count, viewer_rot[1], viewer_rot_x,
                                  -cam_view.eye.vz, alphaville_mmdl_faces);
}

/* The viewer, a frame of it: the port's turns given to the model shown,
   before the game's own (viewer_view_update reads the d-pad). */
static void extras_viewer_frame(void)
{
    int yaw, pitch, closer;

    alphaville_extras_viewing = title_screen == 3 && opt_screen == 4 && viewer_mode == 1;
    alphaville_extras_viewer_turns(&yaw, &pitch, &closer);
    if (!alphaville_extras_viewing)
        return;
    /* the d-pad's way: right and down take from the angles */
    viewer_rot[1] = (viewer_rot[1] - yaw) & 0xFFF;
    viewer_rot_x = (viewer_rot_x - pitch) & 0xFFF;
    cam_view.eye.vz += closer * 0x100;
    if (cam_view.eye.vz > -0x4B0)
        cam_view.eye.vz = -0x4B0;
    if (cam_view.eye.vz < -0xE10)
        cam_view.eye.vz = -0xE10;
}

/* After the viewer's frame: what changed, said. */
static void extras_viewer_after(int mode_before, int model_before, int yaw_before, int pitch_before,
                                int distance_before)
{
    if (viewer_mode == 1 && (mode_before != 1 || viewer_model != model_before))
    {
        extras_viewer_say("model");
        return;
    }
    if (viewer_mode != 1)
        return;
    /* a turn said once it stops */
    if (viewer_rot[1] == yaw_before && viewer_rot_x == pitch_before && cam_view.eye.vz == distance_before &&
        (viewer_rot[1] != extras_viewer_said[0] || viewer_rot_x != extras_viewer_said[1] ||
         cam_view.eye.vz != extras_viewer_said[2]))
        extras_viewer_say("turned");
}

void title_screen_update(void)
{
    int mode_before = viewer_mode, model_before = viewer_model;
    int yaw_before = viewer_rot[1], pitch_before = viewer_rot_x, distance_before = cam_view.eye.vz;
#ifdef ALPHAVILLE_DEVELOPMENT
    int arrived;
#endif

    /* The title again after a start that left the save as it was. */
    if (extras_trial)
        extras_trial_end();
#ifdef ALPHAVILLE_DEVELOPMENT
    /* --unlock */
    if (alphaville_develop_unlock && save_sys_rec)
    {
        int k;

        alphaville_develop_unlock = 0;
        save_sys_rec->unlocks |= 3;
        for (k = 1; k <= ALPHAVILLE_EXTRAS_MISSIONS; k++)
            if (alphaville_extras_mission_name(k))
                save_sys_rec->missions[k - 1] |= 1;
        for (k = 0; k < ALPHAVILLE_EXTRAS_AIRCRAFT; k++)
            if (save_sys_rec->ac_flown[k] < -1)
                save_sys_rec->ac_flown[k] = -1;
    }
    /* the top menu, or the FREE MISSION list after a free mission */
    arrived = (title_screen == 0 || (title_screen == 1 && (W->flags & 0x400))) && title_screen_new == 1;
#endif
    if (extras_viewer)
        extras_viewer_frame();

    /* The overlay takes the input. Don't start the attract demo while
       the player is editing a save or choosing a mission. */
    if (title_screen == 0 && alphaville_overlay_menu_open())
        title_idle_timer = 0;
    BELLISSIMA(title_screen_update)();

#ifdef ALPHAVILLE_DEVELOPMENT
    /* --save-title */
    if (arrived && alphaville_develop_save_title && !sys_mode_done)
    {
        int status = save_merge_write(1);

        alphaville_develop_saved(status, extras_digest((unsigned char *)&game_state->file, sizeof(SaveFile)));
    }
#endif

    if (extras_viewer)
    {
        if (title_screen == 3 && opt_screen == 4)
            extras_viewer_after(mode_before, model_before, yaw_before, pitch_before, distance_before);
        else
        {
            /* out of its list: the top menu, not the options' */
            extras_viewer = 0;
            alphaville_extras_viewing = 0;
            extras_viewer_say("closed");
            if (title_screen == 3)
            {
                title_screen = 0;
                title_screen_new = 1;
            }
        }
    }

    if (title_screen != 0 || sys_mode_done)
        return;

#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_mission > 0)
    {
        int i = alphaville_develop_mission;

        alphaville_develop_mission = 0;
        extras_start(i, 1, -1, alphaville_develop_fly);
        return;
    }
#endif

    if (title_wipe == 2)
        return;
    if (alphaville_extras_request.mission)
    {
        AlphavilleExtrasRequest r = alphaville_extras_request;

        alphaville_extras_request.mission = 0;
        extras_start(r.mission, r.level, r.aircraft, r.fly);
        return;
    }
    if (alphaville_extras_request.viewer)
    {
        alphaville_extras_request.viewer = 0;
        /* as the OPTIONS list does when MODEL DISPLAY is chosen, without
           its wipe: the options entered, then their screen 4 */
        title_screen = 3;
        title_screen_new = 0;
        opt_enter();
        opt_screen = 4;
        opt_screen_new = 1;
        viewer_mode = 0;
        extras_viewer = 1;
        extras_viewer_say("opened");
        return;
    }
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_title = 0;
#endif
    alphaville_extras_at_title();
}
