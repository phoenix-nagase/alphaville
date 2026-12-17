/* F7 and F8, and --finish, in a development build (src/game/develop.h): the
   flight ends as won or as lost on demand, through the game's own end of
   it, where the next frame takes it up as when the game ends it itself.

   Won is what the flight does when the last target falls
   (plr_flight.c, the update after the objects move): the phase
   accomplished (4), its stage and time from 0. Lost is what a mission's
   event does when its failures reach the mission's limit (ai_script.c,
   evt_count_objs): the phase failed (0x10), flt_ending set and the game's
   result not ok. Both only while the player flies (phase 1), as the game
   ends it; the phases that follow (the replay, the debrief) are the
   game's.

   The landing some missions offer after they are won (phase 0x100) is
   flown too, and ends either way as when its approach runs out of time
   (fx_spawn.c, plr_land): the phase failed, the mission still won. Left
   alone, that takes the game a minute and a half.

   Its part of the flight's frame (src/game/replace/dat00/flt_main.c,
   flt_frame) is develop_frame_update before the game's update and
   develop_frame_logged after it; of its drawing (flt_draw),
   develop_draw_begin and develop_draw_end; of each logic step
   (logic_run, frames_run), develop_logic_step before it and
   develop_logic_stepped after. The title's demo's frame
   (alphaville_demo_frames) calls develop_demo_frame and
   develop_frame_logged, its drawing (demo_draw) the same two.

   It also says when the player starts flying (phase 1), once a flight;
   and the largest box of ground the map is drawn from, for the wide view's
   tests (map_find_rows, map_find_rows_high). */
REPLACES(map_find_rows)
REPLACES(map_find_rows_high)

#include <math.h>

#include "dat00/menu.h"
#include "dat00/tgt.h"
#include "develop.h"

static int flies_said; /* the player's start of this flight is said */

/* The look's HUD (hud_init.c); the aircraft's places are this unit's
   (src/game/replace/dat00/flt_main.c). */
extern int alphaville_hud_turned, alphaville_hud_shown, alphaville_hud_dx, alphaville_hud_dy;
extern double alphaville_hud_shift[2];
/* The target boxes drawn (hud_targets.c). */
extern int alphaville_boxes_listed, alphaville_boxes_shown, alphaville_boxes_added;
/* The radio's messages' and banners' packets kept on the screen (hud_msg.c). */
extern int alphaville_msg_kept;
/* The speed's and altitude's packets kept on the screen behind the
   aircraft (flt_init.c). */
extern int alphaville_gauges_kept;
/* The first target box drawn and the HUD's angles (hud_targets.c, hud_msg.c). */
extern int alphaville_box_first[3], alphaville_hud_angles[3];
extern int alphaville_box_first_at[2]; /* its corner with its part of a pixel, in 256ths */

/* --log: the game's state and the camera, once a frame of the flight. */
static void flight_log(void)
{
    static int frame_logged = -1;
    static unsigned int digest = 2166136261u;
    int frame = sys_frame_count;
    int i;

    if (frame == frame_logged)
        return; /* paused */
    if (frame < frame_logged)
        digest = 2166136261u; /* a new flight */
    frame_logged = frame;

    if ((alphaville_develop_log & ALPHAVILLE_LOG_HUD) && !frames_demo && flt_phase == 1)
        printf("alphaville: supplies: frame %d hp %d fuel %d missiles %d flying %d\n",
               frame, plr_actor->hp, hud_data->fuel, plr_actor->missiles, plr_actor->missiles_out);

    if (alphaville_develop_log & ALPHAVILLE_LOG_STATE)
    {
        /* FNV-1a of each actor's first words (flags to the motion state,
           0x88 bytes, all ints), the player's target, the flight's phase
           and its time, and the BIOS's random state (which frames drawn
           between the game's must leave as they were,
           src/game/replace/dat00/flt_main.c). Not the camera, which the
           look turns (--log camera prints it). */
        const int more[] = { flt_phase, flt_phase_time, (int)psx_rand_seed(), map_scroll_x,
                             map_scroll_z, demo_replay_frame, demo_replay_view, demo_loops,
                             demo_input_seq };

        for (i = 0; i < 64; i++)
        {
            const unsigned char *p = (const unsigned char *)obj_table[i];
            int n;

            if (!p)
                continue;
            for (n = 0; n < 0x88; n++)
                digest = (digest ^ p[n]) * 16777619u;
        }
        /* the missiles' and the gun rounds' places (the frames between
           place them, and a replay loads them) */
        for (i = 0; i < 16; i++)
        {
            if (wpn_missiles[i].flags & 0x100)
                digest = ((digest ^ (unsigned int)wpn_missiles[i].pos.vx) * 16777619u ^
                          (unsigned int)wpn_missiles[i].pos.vz) * 16777619u;
        }
        for (i = 0; i < 64; i++)
        {
            const Bullet *r = &((const Bullet *)wpn_bullets)[i];

            if (r->flags & 0x100)
                digest = ((digest ^ (unsigned int)r->x) * 16777619u ^ (unsigned int)r->z) * 16777619u;
        }
        digest = (digest ^ (unsigned int)tgt_records[0].target) * 16777619u;
        for (i = 0; i < (int)(sizeof more / sizeof more[0]); i++)
            digest = (digest ^ (unsigned int)more[i]) * 16777619u;
        if (frame % 30 == 0)
            alphaville_develop_state(frame, digest);
    }
    if ((alphaville_develop_log & ALPHAVILLE_LOG_PLAYER) && !frames_demo && flt_phase == 1)
    {
        const PS *p = plr_actor;
        const int rates[3] = { p->ctl_roll, p->ctl_pitch, p->ctl_yaw };

        alphaville_develop_player_step(frame, &p->m.pos.vx, &p->m.rot.pitch, p->m.speed, rates);
    }
    if (alphaville_develop_log & ALPHAVILLE_LOG_SPEED)
        alphaville_develop_speed(frame, plr_actor->throttle >> 12,
                                 (pad_axis_mask & 1) ? pad_axes[0] : 0);
    if (alphaville_develop_log & ALPHAVILLE_LOG_CAMERA)
    {
        int forward[3], player[3], place[3], toward[3], up[3], player_up[3];
        int aim = tgt_records[0].target;
        const int *at = &cam_obj.m.pos.vx;

        for (i = 0; i < 3; i++)
        {
            forward[i] = cam_obj.mat.m[i][2];
            player[i] = plr_actor->mat.m[i][2];
            up[i] = cam_obj.mat.m[i][1];
            player_up[i] = plr_actor->mat.m[i][1];
            place[i] = (at[i] - (&plr_actor->m.pos.vx)[i]) >> 11;
            toward[i] = 0;
            if (aim > 0 && aim < 64 && obj_table[aim])
                toward[i] = ((&obj_table[aim]->m.pos.vx)[i] - at[i]) >> 11;
        }
        alphaville_develop_camera(frame, cam_mode, cam_target, forward, player, place, aim,
                                  toward, up, player_up, alphaville_aircraft_whole);
        if (alphaville_hud_turned)
            alphaville_develop_view(frame, alphaville_hud_shown, alphaville_hud_dx,
                                    alphaville_hud_dy, alphaville_msg_kept, alphaville_gauges_kept,
                                    alphaville_aircraft_turned ? alphaville_aircraft_drawn : NULL,
                                    alphaville_aircraft_turned ? alphaville_aircraft_at : NULL,
                                    alphaville_aircraft_backs);
        if (alphaville_boxes_listed || alphaville_boxes_added)
            alphaville_develop_boxes(frame, alphaville_boxes_listed, alphaville_boxes_shown,
                                     alphaville_boxes_added);
    }
}

/* FNV-1a of n bytes. */
static unsigned int develop_digest(const void *p, int n)
{
    const unsigned char *b = p;
    unsigned int h = 2166136261u;

    while (n-- > 0)
        h = (h ^ *b++) * 16777619u;
    return h;
}

/* The debriefing's log with the places of its track (the entries that are
   not kills) left out, and those places listed: the port logs the track
   in the logic step that holds its time, the console in the game's step
   after, a step's move later (src/game/replace/dat00/ai_script.c), so a place
   may be a cell off. */
static unsigned int develop_log(int xz[], int *n)
{
    unsigned int digest = 2166136261u;
    int i, k;

    *n = 0;
    for (i = 0; i < (int)sizeof game_state->log; i += 4)
    {
        unsigned int w;

        memcpy(&w, game_state->log + i, 4);
        if (!(w & 0x20000) && *n < ALPHAVILLE_RESULTS_TRACK)
        {
            xz[(*n)++] = w & 0xFFFF;
            w &= ~0xFFFFu;
        }
        for (k = 0; k < 4; k++)
            digest = (digest ^ ((w >> (k * 8)) & 0xFF)) * 16777619u;
        if (w & 0x10000)
            break;
    }
    return digest;
}

/* The results as the last flight left them (develop.h). */
static void develop_results(void)
{
    int values[6];
    unsigned int digests[3];
    const SaveSlot *slot = &game_state->slot;
    int track[ALPHAVILLE_RESULTS_TRACK], tracked;

    values[0] = game_state->stage;
    values[1] = game_state->end_time;
    values[2] = game_state->end_hp;
    values[3] = game_state->events;
    values[4] = game_state->ok;
    values[5] = game_state->rank;
    digests[0] = develop_log(track, &tracked);
    digests[1] = develop_digest(&game_state->slot, sizeof game_state->slot);
    digests[2] = develop_digest(&game_state->sys, sizeof game_state->sys);
    alphaville_develop_results(values, digests);
    alphaville_develop_results_slot(slot->money, slot->points, slot->play_time,
                                    develop_digest(slot->stage_kills, sizeof slot->stage_kills),
                                    develop_digest(slot->stage_time, sizeof slot->stage_time),
                                    develop_digest(slot, (int)offsetof(SaveSlot, stage_kills)),
                                    game_state->sys.play_time,
                                    develop_digest(game_state->sys.best_time, sizeof game_state->sys.best_time));
    alphaville_develop_results_track(track, tracked);
}

/* The replay's start said. */
static int replay_said;
static int end_said; /* the results of this flight's end are said */

static void develop_frame_update(void)
{
    int landing = flt_phase == 0x100;
    int ends = flt_phase == 4 || flt_phase == 0x10;

    /* The flight's end (accomplished or failed) sets the mission's time
       and the player's hit points at its phase's first step (hud_msg.c). */
    if (ends && flt_phase_time >= 2 && !end_said)
        develop_results();
    end_said = ends && (end_said || flt_phase_time >= 2);

    if (flt_phase == 0x40 && !replay_said)
        alphaville_develop_replays(flt_mission, alphaville_flight_frames);
    replay_said = flt_phase == 0x40;

    if (flt_phase == 1 && !flies_said)
    {
        flies_said = 1;
        develop_results();
        /* a row of 16 bytes, the last's 8: the table is 520 */
        extern char menu_mission_target_tbl[520];
        const char *row = (const char *)menu_targets;
        const long left = row ? (long)(menu_mission_target_tbl + sizeof menu_mission_target_tbl - row) : 0;

        alphaville_develop_flies(flt_mission, (const unsigned char *)menu_targets, left < 16 ? (int)left : 16);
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
}

/* The demo's first frame (demo_run counts them from 0) says it plays. */
static void develop_demo_frame(void)
{
    if (sys_frame_count == 0)
        alphaville_develop_replays(0, alphaville_flight_frames);
}

/* Logged while the player flies, in the replay after a mission (the
   phase 0x40) and in the title's demo. */
/* --log others: the camera, the player's aircraft and the other actors
   drawn, as the records have them now (a game step) or as the frame
   draws them. */
static void others_log(const char *kind, const char *what, double shows, int how)
{
    static int actors[63 * 7];
    int forward[3], n = 0, num, den, i, k;

    for (i = 0; i < 3; i++)
        forward[i] = cam_obj.mat.m[i][2];
    for (i = 1; i < 64; i++)
    {
        const Actor *o = obj_table[i];

        if (!o || (o->flags & 0x500) != 0x500)
            continue;
        actors[7 * n] = i;
        for (k = 0; k < 3; k++)
        {
            actors[7 * n + 1 + k] = (&o->m.pos.vx)[k];
            actors[7 * n + 4 + k] = (&o->m.rot.pitch)[k];
        }
        n++;
    }
    alphaville_clock_past(&num, &den);
    alphaville_develop_others(kind, what, sys_frame_count, sys_frame_count + (double)num / den, shows, flt_phase, how,
                              &cam_obj.m.pos.vx, forward, &plr_actor->m.pos.vx, &plr_actor->m.rot.pitch, n,
                              actors);
}

static void develop_frame_logged(void)
{
    static int others_frame = -1;

    if (alphaville_develop_log && (frames_demo || flt_phase == 1 || flt_phase == 0x40))
        flight_log();
    if ((alphaville_develop_log & ALPHAVILLE_LOG_OTHERS) && !frames_demo && flt_phase != 0x40 &&
        sys_frame_count != others_frame)
    {
        others_frame = sys_frame_count;
        others_log("others", "step", sys_frame_count, 0);
    }
    /* --log replay: the same in the flight's replay and the title's demo */
    if ((alphaville_develop_log & ALPHAVILLE_LOG_REPLAY) && (frames_demo || flt_phase == 0x40))
        others_log("replay", "step", sys_frame_count, 0);
}

/* --log clock: the game's step counts against the logic's clock
   (src/game/clock.h), by the clock's own tests: each count's time at a
   multiple of the game's steps a second (30, 25 for PAL), said in the logic step it lies
   in, and a count the game set (a phase or a stage begun), said at the end
   of the step that did. Not while paused, when the counts stand. */
static int *const clock_counts[] = { &sys_frame_count, &flt_phase_time, &plr_stage_time };
static const char *const clock_names[] = { "sys_frame_count", "flt_phase_time", "plr_stage_time" };
static int clock_before[3], clock_said[3] = { -1, -1, -1 };
static int clock_paused;

/* --log player: the controls as the logic step under way has them, when
   they changed. */
static void player_input_log(void)
{
    static int held, axes[4], said;
    double time = alphaville_clock_time();

    if (!(alphaville_develop_log & ALPHAVILLE_LOG_PLAYER) || frames_demo || flt_phase != 1)
        return;
    if (said && held == pad_held && axes[0] == pad_axes[0] && axes[1] == pad_axes[1] &&
        axes[2] == pad_axes[2] && axes[3] == pad_axes[3])
        return;
    said = 1;
    held = pad_held;
    axes[0] = pad_axes[0];
    axes[1] = pad_axes[1];
    axes[2] = pad_axes[2];
    axes[3] = pad_axes[3];
    alphaville_develop_player_input(sys_frame_count + time - floor(time), held, axes);
}

/* The logic step has ended: the script's controller follows the clock's
   part of a game step, with steps shorter than the game's. */
static void develop_logic_ended(int fine, int ran)
{
    int num, den;

    alphaville_clock_past(&num, &den);
    alphaville_develop_step_part(fine, (double)num / den, ran);
}

static void develop_logic_step(void)
{
    int i;

    player_input_log();
    clock_paused = sys_paused;
    for (i = 0; i < 3; i++)
    {
        int count = *clock_counts[i];
        int second = alphaville_clock_steps();
        int at = (count + second - 1) / second * second;

        clock_before[i] = count;
        if (!(alphaville_develop_log & ALPHAVILLE_LOG_CLOCK) || clock_paused || count < 0)
            continue;
        if (alphaville_clock_every(count, second, 0) && clock_said[i] != at)
        {
            clock_said[i] = at;
            alphaville_develop_clock(clock_names[i], 0, at, alphaville_clock_time());
        }
    }
}

/* ran: the game's step ran in this logic step. */
static void develop_logic_stepped(int ran)
{
    int i;

    for (i = 0; i < 3; i++)
    {
        int count = *clock_counts[i];

        if (count == clock_before[i] || count == clock_before[i] + (ran && !sys_paused))
            continue;
        clock_said[i] = -1;
        if (alphaville_develop_log & ALPHAVILLE_LOG_CLOCK)
            alphaville_develop_clock(clock_names[i], 1, count, alphaville_clock_time_end());
    }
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

/* --trace-draw: the game's memory compared around the flight's drawing
   (flt_draw, src/game/replace/dat00/flt_main.c); with frames between the
   game's (--draws), those alone. */
static int draw_traced;

static void develop_draw_begin(void)
{
    alphaville_develop_motion_frame();
    draw_traced = alphaville_develop_draws < 2 || alphaville_drawing_between;
    if (draw_traced)
        alphaville_develop_draw_begin();
}

static void develop_draw_end(void)
{
    if (draw_traced)
        alphaville_develop_draw_end(&sys_frame_count);
}

double alphaville_player_time(double place[3], double turn[3]); /* plr_flight.c */

static void develop_drawn(void)
{
    if ((alphaville_develop_log & ALPHAVILLE_LOG_PLAYER) && !frames_demo && flt_phase == 1)
    {
        double place[3], turn[3], part = alphaville_player_time(place, turn);
        int shown = alphaville_player_shown();
        int forward[3], num, den, i;

        for (i = 0; i < 3; i++)
            forward[i] = cam_obj.mat.m[i][2];
        alphaville_clock_past(&num, &den);
        /* placed between its poses, it is the game step before the last's
           and the frame's share of the way on */
        alphaville_develop_player_drawn(
            shown ? sys_frame_count + part : sys_frame_count - 1 + alphaville_drawn_share / 4096.0,
            sys_frame_count + (double)num / den, shown, place, turn, &cam_obj.m.pos.vx, forward);
    }
    if (((alphaville_develop_log & ALPHAVILLE_LOG_OTHERS) && !frames_demo && flt_phase != 0x40) ||
        ((alphaville_develop_log & ALPHAVILLE_LOG_REPLAY) && (frames_demo || flt_phase == 0x40)))
    {
        int num, den, now = alphaville_player_shown() || alphaville_poses_ahead || alphaville_poses_recorded;
        int how = (poses_placed_for_log ? 1 : 0) | (camera_placed || camera_own ? 2 : 0) |
                  (alphaville_player_shown() ? 4 : 0) | (alphaville_poses_ahead ? 8 : 0) |
                  ((plr_actor->flags & 0x400) ? 16 : 0) | (sys_paused == 1 ? 32 : 0) |
                  (alphaville_poses_recorded ? 64 : 0);

        alphaville_clock_past(&num, &den);
        others_log(frames_demo || flt_phase == 0x40 ? "replay" : "others", "frame",
                   !poses_placed_for_log ? sys_frame_count
                   : now                 ? sys_frame_count + (double)num / den
                                         : sys_frame_count - 1 + alphaville_drawn_share / 4096.0,
                   how);
    }
    if ((alphaville_develop_log & ALPHAVILLE_LOG_AIM) && !frames_demo && flt_phase == 1)
    {
        /* --log aim: the gun's lead mark (hud_draw.c) and the first target
           box (hud_targets.c) as the frame drew them, and the time it shows */
        extern int alphaville_lead_mark[3];
        extern unsigned int alphaville_lead_count;
        static unsigned int lead_seen;
        int num, den, now = alphaville_player_shown() || alphaville_poses_ahead;

        alphaville_clock_past(&num, &den);
        printf("alphaville: aim: frame %d logic %.4f shows %.4f lead %d %d %d steps %d box %d %.3f %.3f\n",
               sys_frame_count, sys_frame_count + (double)num / den,
               !poses_placed_for_log ? sys_frame_count
               : now                 ? sys_frame_count + (double)num / den
                                     : sys_frame_count - 1 + alphaville_drawn_share / 4096.0,
               alphaville_lead_count != lead_seen, alphaville_lead_mark[0], alphaville_lead_mark[1],
               alphaville_lead_mark[2], alphaville_box_first[0], alphaville_box_first_at[0] / 256.0,
               alphaville_box_first_at[1] / 256.0);
        lead_seen = alphaville_lead_count;
        /* and each missile's target, for --trace-fine's places */
        if (wpn_missiles)
        {
            int i;

            printf("alphaville: aim: frame %d missiles", sys_frame_count);
            for (i = 0; i < 16; i++)
                if ((wpn_missiles[i].flags & 0x100) && wpn_missiles[i].target > 0)
                    printf(" %d:%d", i, wpn_missiles[i].target);
            printf("\n");
        }
    }
    if ((alphaville_develop_log & ALPHAVILLE_LOG_HUD) && !frames_demo)
    {
        /* --log hud: where the HUD's packets are drawn (1CEC8.c) */
        int i;

        printf("alphaville: hud: frame %d: %s share %d turned %d nose %d %.3f %.3f parts", sys_frame_count,
               alphaville_drawing_between ? "between" : "update", alphaville_drawn_share, alphaville_hud_turned,
               alphaville_hud_shown, alphaville_hud_shift[0], alphaville_hud_shift[1]);
        for (i = 0; i < alphaville_hud_part_count; i++)
            printf(" %s.%d %.3f %.3f", alphaville_hud_parts[i].name, alphaville_hud_parts[i].index,
                   alphaville_hud_parts[i].x, alphaville_hud_parts[i].y);
        printf("\n");
    }
    if (alphaville_develop_log & ALPHAVILLE_LOG_DRAWN)
    {
        int forward[3], i;
        const int nose[2] = { alphaville_hud_turned, alphaville_hud_shown };
        int actor = 0;

        for (i = 0; i < 3; i++)
            forward[i] = cam_obj.mat.m[i][2];
        /* the first other actor drawn that moved in the last update */
        for (i = 1; i < ACTORS && !actor; i++)
        {
            const Thing *t = &poses_last.actors[i], *b = &poses_before.actors[i];

            if (obj_table[i] && (obj_table[i]->flags & 0x500) == 0x500 && t->live && b->live &&
                (t->pos.vx != b->pos.vx || t->pos.vy != b->pos.vy || t->pos.vz != b->pos.vz))
                actor = i;
        }
        alphaville_develop_drawn(sys_frame_count, alphaville_drawing_between, alphaville_drawn_share,
                                 &cam_obj.m.pos.vx, forward, &plr_actor->m.pos.vx,
                                 alphaville_box_first, alphaville_hud_angles,
                                 alphaville_aircraft_turned, actor,
                                 actor ? &obj_table[actor]->m.pos.vx : NULL, alphaville_box_first_at, nose,
                                 alphaville_hud_shift);
    }
}

/* A script's "steer" lines (develop.c, alphaville_develop_pad): the left
   stick that turns the player's aircraft toward its target, the one its
   missiles lock on (plr_actor->target), or the HUD's (hud_targets.c), or
   else the nearest the HUD can take: rolled so that the target is above
   the nose, and pulled toward it, each in proportion to the angle, the
   whole stick from STEER_ROLL and STEER_PULL radians on. stick[0] is the roll (right positive), stick[1]
   the pull (the stick's y, back positive), from -1 to 1; at[] the
   target's place in the aircraft's axes (right, down, ahead). 0 when
   there is no target or the player does not fly. */

#define STEER_ROLL 0.6
#define STEER_PULL 0.25

int alphaville_hud_target(void); /* hud_targets.c */

int alphaville_develop_steer(double stick[2], double at[3], int *target)
{
    int t, i, k;
    double d[3], n, roll, pull;

    if (!plr_actor || flt_phase != 1)
        return 0;
    t = plr_actor->target;
    if (t <= 0 || t >= ACTORS || !obj_table[t])
        t = alphaville_hud_target();
    if (t <= 0 || t >= ACTORS || !obj_table[t])
    {
        /* none: the nearest the HUD can take (its test, hud_targets.c) */
        double best = 0;

        t = -1;
        for (k = 1; k < ACTORS; k++)
        {
            Actor *a = obj_table[k];
            double e;

            if (!a || (a->flags & 0x1D0) != 0x1D0 || !(a->flags & 0x60000) || a->hp <= 0)
                continue;
            e = fabs((double)obj_table[k]->m.pos.vx - plr_actor->m.pos.vx) +
                fabs((double)obj_table[k]->m.pos.vy - plr_actor->m.pos.vy) +
                fabs((double)obj_table[k]->m.pos.vz - plr_actor->m.pos.vz);
            if (t < 0 || e < best)
                t = k, best = e;
        }
    }
    if (t <= 0 || t >= ACTORS || !obj_table[t])
        return 0;
    d[0] = (double)obj_table[t]->m.pos.vx - plr_actor->m.pos.vx;
    d[1] = (double)obj_table[t]->m.pos.vy - plr_actor->m.pos.vy;
    d[2] = (double)obj_table[t]->m.pos.vz - plr_actor->m.pos.vz;
    for (k = 0; k < 3; k++)
    {
        at[k] = 0;
        for (i = 0; i < 3; i++)
            at[k] += plr_actor->mat.m[i][k] * d[i] / 4096.0;
    }
    n = sqrt(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]);
    if (n <= 0)
        return 0;
    /* the roll that puts the target above the nose (up is -y), and the
       pull toward it in the plane the roll makes */
    roll = atan2(at[0], -at[1]);
    pull = atan2(sqrt(at[0] * at[0] + at[1] * at[1]), at[2]);
    if (fabs(roll) > 1.5707963267948966) /* π/2: M_PI is not standard C, and MSVC leaves it out */
        pull = 0; /* below: roll first */
    stick[0] = fmax(-1, fmin(1, roll / STEER_ROLL));
    stick[1] = fmax(-1, fmin(1, pull / STEER_PULL));
    /* nearly ahead: the roll's angle means little, take its share */
    if (pull < 0.05)
        stick[0] *= pull / 0.05;
    *target = t;
    return 1;
}

/* --log trace and --movie (develop.h): from the flight's first read
   (flt_phase not 0, the game's mode the flight's) to its last, as the
   emulator's trace goes. The state is the one the game's step about to
   run starts from. */
void alphaville_develop_trace_read(unsigned char record[8])
{
    static int started, ended, last;
    int step = sys_frame_count;
    int i, rec, has;

    if (ended)
        return;
    if (!started)
    {
        unsigned int seed;
        int records = tgt_records ? (int)flt_placement_count + 2 : 0;
        const char *kind;
        const int *at;
        const unsigned int *words;
        int index, n;

        if (flt_phase == 0 || sys_mode != 4)
            return;
        started = 1;

        if (alphaville_develop_trace_own)
        {
            for (i = 1; i < 64; i++)
                if (obj_table[i])
                    alphaville_develop_trace_words(step, "ownactor", i, (const unsigned int *)obj_table[i],
                                                   (int)(sizeof(Actor) / 4));
            for (i = 0; i < records; i++)
                alphaville_develop_trace_words(step, "owntgt", i, (const unsigned int *)&tgt_records[i],
                                               (int)(sizeof(TgtRecord) / 4));
        }
        if (alphaville_develop_movie_seed(&seed))
            psx_srand(seed);
        /* the console's records, leftover memory and all */
        for (i = 0; (n = alphaville_develop_movie_init(i, &kind, &index, &at, &words)) >= 0; i++)
        {
            unsigned int *to = NULL;
            int k, size = 0;

            /* (the game's own string functions are declared here, not the C library's) */
            if (kind[0] == 'a' && index > 0 && index < 64 && obj_table[index])
            {
                to = (unsigned int *)obj_table[index];
                size = (int)(sizeof(Actor) / 4);
            }
            else if (kind[0] == 't' && index >= 0 && index < records)
            {
                to = (unsigned int *)&tgt_records[index];
                size = (int)(sizeof(TgtRecord) / 4);
            }
            for (k = 0; k < n; k++)
                if (at[k] < size)
                    to[at[k]] = words[k];
        }
        if (alphaville_develop_log & ALPHAVILLE_LOG_TRACE)
        {
            int choices[9] = { game_state->level, game_state->ac_set, game_state->stage,
                               game_state->alt_route, game_state->mission, game_state->aircraft,
                               game_state->wingman, game_state->wingman_ac, game_state->expert_ctrl };

            /* the heap at the console's sizes (memory.h), as the console's
               game counts it */
            alphaville_develop_trace_start(step, psx_rand_seed(), choices,
                                           sys_heap_used - alphaville_heap_over(), replay_capacity);
        }
    }
    else if (sys_mode != 4 || step < last)
    {
        /* the game has left the flight (its mode, flt_run's, is over: the
           next mode's reads count on), or the count starts again */
        ended = 1;
        return;
    }
    last = step;
    alphaville_develop_movie(step, record);
    if (!(alphaville_develop_log & ALPHAVILLE_LOG_TRACE))
        return;
    alphaville_develop_trace_pad(step, record);
    if (step % alphaville_develop_trace_every)
        return;
    alphaville_develop_trace_state(step, psx_rand_seed(), flt_phase);
    for (i = 0; i < 64; i++)
    {
        const Actor *o = obj_table[i];
        int v[11];

        /* in use: an unused slot is leftover memory on the console */
        if (!o || !o->flags)
            continue;
        v[0] = o->flags;
        v[1] = o->hp;
        v[2] = o->target;
        v[3] = o->m.pos.vx;
        v[4] = o->m.pos.vy;
        v[5] = o->m.pos.vz;
        v[6] = o->m.rot.pitch;
        v[7] = o->m.rot.yaw;
        v[8] = o->m.rot.roll;
        v[9] = o->m.speed;
        /* its target record's heading difference: the player's is record 0
           (its record is no Actor); an actor not placed (a missile, debris)
           has none, its tgt past the records */
        rec = i == 0 ? 0 : o->tgt;
        has = tgt_records && rec >= 0 && rec <= (int)flt_placement_count + 1;
        v[10] = has ? tgt_records[rec].hdg_diff : 0;
        alphaville_develop_trace_actor(step, i, v, has);
    }
    if (alphaville_develop_trace_dump >= 0 && alphaville_develop_trace_dump < 64 &&
        obj_table[alphaville_develop_trace_dump])
        alphaville_develop_trace_words(step, "dump", alphaville_develop_trace_dump,
                                       (const unsigned int *)obj_table[alphaville_develop_trace_dump],
                                       (int)(sizeof(Actor) / 4));
}
