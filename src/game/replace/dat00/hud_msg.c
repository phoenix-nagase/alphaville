/* The radio's messages and the banners (MISSION ACCOMPLISHED and the
   like) are the screen's, not the aircraft's: while the look turns the
   view (fx_spawn.c), the rest of the HUD's middle moves with the aircraft's
   nose, and these stay where the game puts them on the screen (hud_init.c,
   alphaville_hud_keep). */
REPLACES(hud_msg_draw_box)
REPLACES(hud_banner_add_text)
REPLACES(hud_banner_draw)
REPLACES(hud_update_readouts)
REPLACES(hud_phase_events)
REPLACES(hud_update)
REPLACES(hud_update_alerts)

#include "cheats.h"

/* Bellissima places the banner after five missile target IDs in the
   same buffer. Rapid fire can use all 16 slots. Keep the letters apart
   even after the switch is off, until the last missile has expired. */
void hud_banner_add_text(int kind, int x, int y, char *text)
{
    static BannerLetter letters[30]; /* hud_banner_add_text's limit */

    hud_banner_letters = (u8 *)letters;
    BELLISSIMA(hud_banner_add_text)(kind, x, y, text);
}

/* Fuel runs out at a frame number. Advance that deadline only when
   the mission clock advances, leaving scripted time limits alone. */
void hud_update(void)
{
    if ((alphaville_cheats.fuel || alphaville_cheats.never_fail) && flt_phase == 1 && !sys_paused)
        hud_data->fuel_frames++;
    BELLISSIMA(hud_update)();
}

int hud_update_alerts(int a)
{
    if ((alphaville_cheats.fuel || alphaville_cheats.never_fail) && flt_phase == 1)
        hud_data->fuel = 0x1000;
    return BELLISSIMA(hud_update_alerts)(a);
}

#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

extern int alphaville_cam_turned;
void alphaville_hud_keep(const void *packet); /* hud_init.c */

/* This frame's packets of the messages and banners kept, for --log
   camera (src/game/develop/dat00/flt_main.c); hud_init.c starts it at 0. */
int alphaville_msg_kept;

/* Every packet linked into hud_ot since its head was first, kept. */
static void msg_keep(void *first)
{
    void *q;
    int n = 0;

    for (q = nextPrim(hud_ot); q != first && n < 0x400; q = nextPrim(q), n++)
    {
        alphaville_hud_keep(q);
        alphaville_msg_kept++;
    }
}

void hud_msg_draw_box(int a0, int a1, unsigned short a2, int a3)
{
    void *first = nextPrim(hud_ot);

    BELLISSIMA(hud_msg_draw_box)(a0, a1, a2, a3);
    if (alphaville_cam_turned)
        msg_keep(first);
}

int hud_banner_draw(void)
{
    void *first = nextPrim(hud_ot);
    int r = BELLISSIMA(hud_banner_draw)();

    if (alphaville_cam_turned)
        msg_keep(first);
    return r;
}

/* --- The readouts between the game's frames (flt_main.c) ----------------

   hud_update_readouts works out, from the pose the HUD is given (the
   camera's or the player's place and angles), what the game reads (the
   height above the ground, for its warning) and what is only drawn: the
   heading, the pitch and the roll the ladder and the tapes show, the
   altitude's and the speed's readouts, the radar's turn. For an update's
   frame it runs with the newest poses; those only drawn are then worked
   out again from the frame's, as the game does, and the newest put back
   once the HUD is drawn (alphaville_hud_readouts_back, from hud_frame). */

int alphaville_poses_hud_newest(void); /* flt_main.c */
void alphaville_poses_frame(int on);
int alphaville_player_hud_angles(int out[3], double fine[3]); /* plr_flight_player.inc */

static int readouts_kept;
static int readouts[6];
/* The heading, pitch and roll the frame's HUD drew (a development build
   logs them). */
int alphaville_hud_angles[3];

/* The same drawn values without the game's roundings, for the ladder and
   the tapes placed between the pixels (hud_draw.c): the pitch, the yaw and
   the roll with their fractions (the player's on the clock; else the
   pose's whole angles), and the altitude's and the speed's readouts as the
   game works them out, undivided. Of the frame being drawn. */
double alphaville_hud_fine[5];

/* The angles drawn, from the pose p (q its angles), as the game works them
   out; with the player's aircraft on the clock, by the one rule for every
   frame (plr_flight_player.inc). */
static void readouts_angles(int *p, int *q)
{
    int a[3], k;
    double fine[3];

    if (p == &plr_actor->m.pos.vx && alphaville_player_hud_angles(a, fine))
    {
        q = a;
    }
    else
    {
        for (k = 0; k < 3; k++)
            fine[k] = q[k];
    }
    for (k = 0; k < 3; k++)
        alphaville_hud_fine[k] = fine[k];
    /* the readouts (hud_update_readouts') undivided: the tapes' places */
    if (hud_flags >= 0)
        alphaville_hud_fine[3] = -p[1] / 2048.0 * 100;
    else
        alphaville_hud_fine[3] = -p[1] / 512.0 * 3281 / 40;
    alphaville_hud_fine[4] = p[12] * (hud_flags >= 0 ? 5.27 : 3.27);
    hud_data->f18 = q[1];
    hud_data->f1C = q[0];
    hud_data->f20 = q[2];
    hud_map_angle = q[1];
    alphaville_hud_angles[0] = hud_data->f18;
    alphaville_hud_angles[1] = hud_data->f1C;
    alphaville_hud_angles[2] = hud_data->f20;
}

void hud_update_readouts(int *arg)
{
    int *p = arg, *q = arg + 4;

    BELLISSIMA(hud_update_readouts)(arg);
    if (!alphaville_poses_hud_newest())
    {
        readouts_angles(p, q);
        return;
    }
    alphaville_hud_angles[0] = hud_data->f18;
    alphaville_hud_angles[1] = hud_data->f1C;
    alphaville_hud_angles[2] = hud_data->f20;
    readouts[0] = hud_data->f18;
    readouts[1] = hud_data->f1C;
    readouts[2] = hud_data->f20;
    readouts[3] = hud_data->alt_readout;
    readouts[4] = hud_map_angle;
    readouts[5] = hud_data->speed_readout;
    readouts_kept = 1;
    alphaville_poses_frame(1);
    if (hud_flags >= 0)
        hud_data->alt_readout = (-p[1] >> 11) * 100;
    else
        hud_data->alt_readout = (-p[1] >> 9) * 3281 / 40;
    if (hud_data->alt_readout < 0)
        hud_data->alt_readout = 0;
    /* the speed's tape, at the frame's speed (the logic's, past a whole
       time) */
    if (hud_flags >= 0)
        hud_data->speed_readout = arg[12] * 527 / 100;
    else
        hud_data->speed_readout = arg[12] * 327 / 100;
    readouts_angles(p, q);
    alphaville_poses_frame(0);
}

void alphaville_hud_readouts_back(void)
{
    if (!readouts_kept)
        return;
    readouts_kept = 0;
    hud_data->f18 = readouts[0];
    hud_data->f1C = readouts[1];
    hud_data->f20 = readouts[2];
    hud_data->alt_readout = readouts[3];
    hud_map_angle = readouts[4];
    hud_data->speed_readout = readouts[5];
}

/* --- The radio's times (docs/architecture.md, "What the clock runs") ----

   hud_phase_events runs as the HUD is drawn, for every frame, paused or
   not. It does what belongs to a step of the phase's or the stage's count
   (a banner on step 0x14 of the take-off, the calls of a landing, the
   message a message queued for a later step), reading the counts the
   game's step has just come to, and counts down, a frame at a time, the
   hold of a message's priority (30), of an alarm's (30) and the wait for
   an alarm's second sound (18). On the console a frame is a step. With
   frames drawn between the game's steps, what is at a count was done again
   on each frame until the count moved, and the holds ran out as many times
   sooner as frames were drawn: at 144 a second a message could be
   replaced by one of its own priority after a fifth of a second, not one.

   The times are the game's steps', so in a frame between the function is
   shown counts no time is at (-1: nothing is at it, nothing is past it)
   and holds that are not running, and draws the message and the banner as
   they stand; the frame of the logic step that completes a game step, which
   holds the time the counts have come to, does the rest once. */
extern int alphaville_drawing_between; /* flt_main.c */

#ifdef ALPHAVILLE_DEVELOPMENT
/* The holds run out: said for --log events. */
static void radio_events(int msg_hold, int alarm_delay, int alarm_hold)
{
    const char *how = alphaville_drawing_between ? "between" : "frame";

    if (alarm_delay && !hud_alarm_delay)
        alphaville_develop_event("alarm-second", hud_alarm_snd2, how);
    if (msg_hold && !hud_msg_hold)
        alphaville_develop_event("message-hold", 0, how);
    if (alarm_hold && !hud_alarm_hold)
        alphaville_develop_event("alarm-hold", 0, how);
}
#endif

/* The HUD itself ends a sortie outside the map or when mission 25's
   deadline passes. Keep its message and banner updates, but undo the
   transition before the failure phase can run, including between steps. */
static void phase_events(void)
{
    int protect = alphaville_cheats.never_fail && flt_phase == 1;
    int phase_time = flt_phase_time, stage_time = plr_stage_time;
    int stage = plr_stage, ending = flt_ending, events = hud_data->event_flags;

    BELLISSIMA(hud_phase_events)();
    if (protect && flt_phase == 0x10)
    {
        flt_phase = 1;
        flt_phase_time = phase_time;
        plr_stage_time = stage_time;
        plr_stage = stage;
        flt_ending = ending;
        hud_data->event_flags = events;
    }
}

void hud_phase_events(void)
{
    int msg_hold = hud_msg_hold, alarm_delay = hud_alarm_delay, alarm_hold = hud_alarm_hold;
    int phase_time = flt_phase_time, stage_time = plr_stage_time;

    if (!alphaville_drawing_between)
    {
        phase_events();
#ifdef ALPHAVILLE_DEVELOPMENT
        radio_events(msg_hold, alarm_delay, alarm_hold);
#endif
        return;
    }
    flt_phase_time = -1;
    plr_stage_time = -1;
    hud_msg_hold = hud_alarm_delay = hud_alarm_hold = 0;
    phase_events();
    if (flt_phase_time == -1)
        flt_phase_time = phase_time;
    if (plr_stage_time == -1)
        plr_stage_time = stage_time;
    /* an alarm or a message started meanwhile keeps its own */
    if (!hud_msg_hold)
        hud_msg_hold = msg_hold;
    if (!hud_alarm_delay)
        hud_alarm_delay = alarm_delay;
    if (!hud_alarm_hold)
        hud_alarm_hold = alarm_hold;
}
