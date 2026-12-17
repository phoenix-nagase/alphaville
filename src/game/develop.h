/* A development build's options (ALPHAVILLE_DEVELOPMENT; docs/release.md,
   "Development builds"), read by develop.c and acted on by the port's
   development versions of game code (develop/<program>/), its input
   (src/platform/input.c) and its frame (frame.c). */
#ifndef ALPHAVILLE_DEVELOP_H
#define ALPHAVILLE_DEVELOP_H

#ifdef __cplusplus
extern "C" {
#endif

/* --mission N: the mission the title starts, 1 to 33 in the order of the
   game's FREE MISSION list (develop/dat00/title_screens.c); 0 for none.
   Cleared once started. */
extern int alphaville_develop_mission;

/* --fly, with --mission: the mission's flight starts at once, without the
   boot program's screens, the briefing or the aircraft selection
   (develop/dat00/title_screens.c), in the aircraft the selection would
   have offered first. Without --fly, --mission passes the boot program's
   screens too (replace/boot/boot.c). */
extern int alphaville_develop_fly;
extern int alphaville_develop_expert; /* --expert: the flight started with the expert controls */
/* --title: the title's top menu reached as --mission reaches the mission,
   without the boot program's screens and the intro movie, for the Extras'
   tests (src/game/extras.h). Cleared there. */
extern int alphaville_develop_title;
/* --save-title: each time the title's top menu is reached, the save
   written as the FREE MISSION list's Save writes it (save_merge_write),
   for the level select's test of a save left as it was; and said: the
   card's status (0 written) and a digest of the file written. */
extern int alphaville_develop_save_title;
/* A memory card's file read or written by the game (replace/card.inc):
   said, "card N: read NAME, B blocks: R", for the tests of the releases'
   saves, which each look for their own file. */
void alphaville_develop_card(const char *what, int port, const char *name, int blocks, int result);
/* --unlock: at the title's first frame, the save's progress in memory as
   after the campaign won in both line-ups: FREE MISSION offered, every
   mission reached and every aircraft offered, for the level select's test
   of a start played as FREE MISSION. Cleared once done. */
extern int alphaville_develop_unlock;
void alphaville_develop_saved(int status, unsigned int digest);

/* --window WxH: the window's size at the start, in the screen's points
   (640x480 without it), for a test of what each size draws; 0 for none. */
extern int alphaville_develop_window_w, alphaville_develop_window_h;

/* Says that mission n (named so) starts: game code cannot print through
   the host's stdio, whose declarations clash with the game's. */
void alphaville_develop_started(int n, const char *name);

/* Says that the player starts flying mission n (the flight's own number,
   as --mission numbers it), once a flight (develop/dat00/flt_main.c), and
   the mission's targets as the debriefing will look its kills up in them
   (menu_targets' row: count bytes, 16, the table's last 8; "no targets"
   when it has none). */
void alphaville_develop_flies(int n, const unsigned char *targets, int count);
/* With it, and as the flight's end has set them, the game's results
   (game_state): the stage, the mission's time, the player's hit points at
   its end, the events, whether it went well, the rank, and digests of the
   debriefing's log (its track's places aside: below), of the campaign's
   slot and of the shared record: at
   the end, the flight's (its start clears the time, the hit points, the
   events and the log); as a flight starts, what the last one's
   debriefing made of the records. The campaign's tests compare them
   across logic rates (tests/campaign.py). */
void alphaville_develop_results(const int values[6], const unsigned int digests[3]);
/* And the campaign's slot in parts: its money, points and play time, and
   digests of the kills and the times by stage and of the rest before
   them (the aircraft, the stages played); and the shared record's play
   time and a digest of its best times. */
void alphaville_develop_results_slot(int money, int points, int play_time, unsigned int kills,
                                     unsigned int times, unsigned int rest, int shared_play,
                                     unsigned int best);
/* And the places of the player's track in the debriefing's log, each its
   cell east and north (the log's digest above leaves them out). */
enum { ALPHAVILLE_RESULTS_TRACK = 64 };
void alphaville_develop_results_track(const int xz[], int n);

/* Says that the replay after mission n's flight starts (the phase 0x40),
   or for n 0 the title's demo, with the count of the flight's frames
   drawn so far (--trace-motion counts them). */
void alphaville_develop_replays(int n, unsigned int frame);

/* The box of the ground the map is drawn from, in cells, columns and rows
   (map_find_rows): the largest is said at quit, against the game's grid of
   32 columns and 23 rows. */
void alphaville_develop_map_box(int columns, int rows);

/* How the flight is to end: asked once a frame of it
   (develop/dat00/flt_main.c), with flying 1 while the player flies (the
   game's flight phase 1, or the landing after it), 0 while that is paused
   and -1 in the other phases. 0: as it goes; ALPHAVILLE_FINISH_WON or ALPHAVILLE_FINISH_LOST:
   so, now. F7 asks for won and F8 for lost, while the player flies;
   --finish won|lost[:SECONDS] for every flight, once the player has flown
   it so many seconds. */
enum
{
    ALPHAVILLE_FINISH_WON = 1,
    ALPHAVILLE_FINISH_LOST
};
int alphaville_develop_finish(int flying);

/* Says that the flight of mission n (the flight's own number, as --mission
   numbers it) ends so, or its landing (landing 1). */
void alphaville_develop_finished(int how, int n, int landing);

/* --log state,camera,speed: what a flight logs, once a frame of the game while
   the player flies (develop/dat00/flt_main.c), for the tests of what the
   port changes in the view and not in the game. */
enum
{
    ALPHAVILLE_LOG_STATE = 1,  /* the game's state, as a digest */
    ALPHAVILLE_LOG_CAMERA = 2, /* where the camera looks */
    ALPHAVILLE_LOG_SPEED = 4,  /* the player's speed */
    ALPHAVILLE_LOG_DRAWN = 8,  /* the camera each frame is drawn from */
    ALPHAVILLE_LOG_CLOCK = 16, /* the step counts against the logic's clock */
    ALPHAVILLE_LOG_EVENTS = 32, /* what the game does at a time, and when */
    ALPHAVILLE_LOG_PLACED = 64, /* with --trace-fine: where each frame draws the things */
    ALPHAVILLE_LOG_PLAYER = 128, /* the player's aircraft at each game step, in each frame, and the controls */
    ALPHAVILLE_LOG_OTHERS = 256, /* the camera, the player and the other actors at each game step and in each frame */
    ALPHAVILLE_LOG_REPLAY = 512, /* the same in the replay after a mission and in the title's demo */
    ALPHAVILLE_LOG_AIM = 1024,   /* the gun's lead mark and the first target box in each frame */
    ALPHAVILLE_LOG_SETTINGS = 2048, /* the settings in effect in each frame drawn, and what they changed in it */
    ALPHAVILLE_LOG_DISPLAY = 4096,  /* each frame of the display's with framerate=deltatime: its time, as taken */
    ALPHAVILLE_LOG_COST = 8192,     /* each frame drawn: its draw calls, vertices, uploads (PsyX_FrameCost) */
    ALPHAVILLE_LOG_HUD = 16384,     /* each frame drawn in the flight: where the HUD's packets are drawn */
    ALPHAVILLE_LOG_TARGET = 32768,  /* each change of the player's target, and each press of its button */
    ALPHAVILLE_LOG_FILTERS = 65536, /* each frame's pictures, text and movie quads drawn filtered (view.c) */
    ALPHAVILLE_LOG_TRACE = 131072   /* the controller and the actors at the game's reads (below) */
};
extern int alphaville_develop_log;

/* --log trace and --movie FILE: an emulator running the console's game
   traces it from the same code point, so the two compare line for line
   (Stagecoach's dtcheck.py `same --each`; docs/release.md, "The console's
   game"). From the flight's first controller read (pad_decode_all;
   flt_phase not 0) to its last (sys_mode 4), each read of a game step
   logs

     trace: STEP start seed=S level=L ...  once, at the first
     trace: STEP heap used=U replay=R  once, after it
     trace: STEP pad RECORD         the controller's record, in hex
     trace: STEP state seed=S phase=P
     trace: STEP actorN flags=F hp= target= x= y= z= pitch= yaw= roll= speed=
     trace: STEP tgtN hdg=D          its target record's heading difference

   the last three every --trace-every steps (15). An emulator's trace adds
   `initactorN` and `inittgtN` lines after `start` (wK=V: word K of the
   record as the flight started with it), which a movie sets. --movie
   FILE plays a recorded controller, as tool-assisted runs do: the `pad`
   lines of a trace (this program's or the emulator's), each record from
   its step until the next, given to the game in the place of the
   controllers; and the port's own additions to the controls (the
   throttle's axis, the target view's hold) are left out, as the console
   has none. */
extern int alphaville_develop_trace_every;
/* --trace-dump N: actor N's whole record, in words, with the actors
   (`trace: STEP dumpN w0=... w1=...`) */
extern int alphaville_develop_trace_dump;
/* --trace-own: at the start, before a movie's init lines are set, the
   records as the port's own memory holds them (`trace: STEP ownactorN`,
   `owntgtN`, all their words), for tools to tell which of the console's
   words differ */
extern int alphaville_develop_trace_own;
void alphaville_develop_trace_words(int step, const char *name, int slot, const unsigned int *words, int n);
/* At each of the game's reads of a game step (src/game/replace/dat00/pad_init.c),
   with the record it is about to decode (develop/dat00/flt_main.c). */
void alphaville_develop_trace_read(unsigned char record[8]);
/* The movie's record for a step into record; 0 without a movie. */
int alphaville_develop_movie(int step, unsigned char record[8]);
int alphaville_develop_movie_playing(void);
/* The movie's start line, `trace: STEP start seed=S`: the random seed the
   console's game flew with, which its menus left (the game seeds it
   nowhere before a flight), set at the first read; 0 without one. */
int alphaville_develop_movie_seed(unsigned int *seed);
/* with what the menus chose for the flight (game_state's level, ac_set,
   stage, alt_route, mission, aircraft, wingman, wingman_ac, expert_ctrl;
   not its flags, whose free mission bit, which --fly sets, the flight
   does not read): --fly must choose what the console's menus did; and
   `trace: STEP heap used=U replay=R`, the heap the flight took at the
   console's sizes (memory.h) and the replay's length, which it left */
void alphaville_develop_trace_start(int step, unsigned int seed, const int choices[9], int heap_used,
                                    int replay);
/* The movie's i-th init line, `trace: STEP initKINDN wK=V ...`: words of
   a record as the console's game started the flight with it (KIND actor
   or tgt, N its index; word K of it, V in hex), leftover memory and all,
   set at the first read; the count of its words (at: their places), -1
   past the last line. A line may give all the record's words or a few. */
int alphaville_develop_movie_init(int i, const char **kind, int *index, const int **at,
                                  const unsigned int **words);
void alphaville_develop_trace_pad(int step, const unsigned char record[8]);
void alphaville_develop_trace_state(int step, unsigned int seed, int phase);
void alphaville_develop_trace_actor(int step, int slot, const int values[11], int has_hdg);

/* --log hud (src/game/replace/dat00/1CEC8.c): a field of one of the HUD's
   blocks of packets, an array of `each` bytes an element, `at` bytes into
   the block; and the field of base's fields packet q is in, with its
   element's number, NULL for none. Each unit that holds such a block
   names its packets so (alphaville_hud_part_*). */
typedef struct
{
    const char *name;
    unsigned long at, size, each;
} AlphavilleHudField;
const char *alphaville_hud_field(const void *base, const AlphavilleHudField *fields, int n, const void *q,
                                 int *index);
/* This frame's HUD packets: each one's field and element (or "other" and
   its GPU code), and where it is drawn, in the console's pixels with
   their parts: its first corner, or a drawing area's top left, and what
   PsyCross moves it by (PsyX_Packet_Offset). Those not drawn (the middle
   hidden) are left out. */
#define ALPHAVILLE_HUD_PARTS 0x400
typedef struct
{
    const char *name;
    int index;
    float x, y;
} AlphavilleHudPart;
extern AlphavilleHudPart alphaville_hud_parts[ALPHAVILLE_HUD_PARTS];
extern int alphaville_hud_part_count;

/* --log player (tests/player.py): the player's aircraft on the logic's
   clock (src/game/replace/dat00/plr_flight_player.inc).

   alphaville_develop_player_step: as a game step leaves it, at the mode's
   step count `frame`: its place, its attitude's angles, its speed and its
   three control rates (roll, pitch, yaw).

   alphaville_develop_player_drawn: as a frame draws it: the time its
   state is of, in game steps (the mode's step count and the part of a
   step past it); the time the logic has come to; whether it is the
   logic's own of this step (shown 1) or placed between its last two
   poses; its place and angles with their fractions; the camera's place
   and the way it looks; and the game's time to the logic step, in ms.

   alphaville_develop_player_input: the controls the game reads changed,
   in the logic step that starts at `logic`: the buttons held and the four
   axes. */
void alphaville_develop_player_step(int frame, const int place[3], const int angles[3], int speed,
                                   const int rates[3]);
void alphaville_develop_player_drawn(double time, double logic, int shown, const double place[3],
                                     const double turn[3], const int camera[3], const int forward[3]);
void alphaville_develop_player_input(double logic, int held, const int axes[4]);

/* --log others (tests/others.py): the camera, the player's aircraft and
   the other actors (obj_table, from 1, those drawn) as each game step of
   the flight leaves them (what "step"), and as each frame draws them
   ("frame"), in every phase of the flight but the replay. frame: the
   mode's step count; logic: the time the logic has come to; shows: the
   time the frame's picture is of (the logic's, or a game step behind it
   while placed between two poses); phase: flt_phase; how: for a frame,
   1 the poses placed for it, 2 the camera too, 4 the player's aircraft
   from the logic (on the clock), 8 the poses placed ahead of the last, at
   the logic's time, 16 the player's aircraft drawn, 32 the game paused;
   then the camera's place and the way it looks (4096
   long), the player's place and angles, and for each actor n its slot,
   place and angles (7 numbers each, in actors). */
void alphaville_develop_others(const char *kind, const char *what, int frame, double logic, double shows, int phase, int how,
                               const int camera[3], const int forward[3], const int player[3],
                               const int player_rot[3], int n, const int *actors);

/* A logic step has ended. With steps shorter than the game's (fine): the
   part of a game step the logic's clock is past the last one run, and
   whether this step ran one. A script's "pad" lines are applied by it, to
   the logic step: the game's time itself goes on a game step at a time. */
void alphaville_develop_step_part(int fine, double part, int ran);

/* The player's speed as the throttle sets it (the word the game steps,
   plr_throttle), and the throttle the game reads (pad_axes[0], -4096 all
   the way forward, 4096 back; 0 at rest or from the buttons). */
void alphaville_develop_speed(int frame, int speed, int throttle);

/* The digest of the game's state (the actors' flags, health, places and
   attitudes, and the player's target), each frame's chained to the last;
   said every 30 frames of the flight. */
void alphaville_develop_state(int frame, unsigned int digest);

/* The camera's mode (cam_mode) and actor (cam_target), the way it looks
   and the way the player's aircraft points (4096 long), its place from the
   aircraft's, and the player's target (aim, -1 for none) and the way to it
   from the camera (places in the game's units over 2048). */
void alphaville_develop_camera(int frame, int mode, int target, const int forward[3],
                               const int player[3], const int place[3], int aim,
                               const int toward[3], const int up[3], const int player_up[3],
                               int whole);

/* While the look turns the view (--log camera, after the camera's line):
   the middle of the HUD shown and moved by dx, dy (the console's pixels),
   or not shown; the packets of the radio's messages and the banners kept
   where the game puts them (kept), and of the speed and the altitude
   behind the aircraft (gauges); and behind the aircraft (cam_mode 2), where it was drawn
   in the turned view (drawn) and where the world puts it there (at), in
   the game's units over 1024, and how many of its faces' backs were drawn
   (backs), or drawn and at NULL. */
/* --trace-draw SECONDS[:UPDATES]: from the game's SECONDS on, for UPDATES
   of its frames (30 by default), the game's memory (the arena) compared
   before and after the flight's drawing (flt_draw); then each range of
   bytes the drawing changed in any of them printed, as offsets in the
   arena, with the offset of sys_frame_count for tools/drawtrace.py to name
   them (docs/refresh-rate.md). */
void alphaville_develop_draw_begin(void);
/* --log drawn: a frame drawn in the flight, after the game's update
   (between 0) or between two (1), at share (of 4096) of the way from the
   one before to the last; the camera's place and the direction it looks
   (its matrix's third column), and the player's place; the HUD's first
   target box (its target, -1 for none, and its corner) and the heading,
   pitch and roll its ladder and tapes show; whether the aircraft
   behind the camera was drawn in the look's turned view; and the first
   other actor drawn that moved in the last update (its slot of obj_table,
   0 for none) and its place; and the first box's corner with its part of
   a pixel (box_at, in 256ths: where it is drawn); and while the look
   turns the view, the HUD's middle (nose: 1, and shown or not; shift: its
   shift in pixels, with the fraction it is drawn with; nose[0] 0 when the
   view is not turned). In the replay after a mission and the title's demo
   too. */
void alphaville_develop_drawn(int frame, int between, int share, const int camera[3],
                              const int forward[3], const int player[3], const int box[3],
                              const int angles[3], int turned, int actor,
                              const int at[3], const int box_at[2], const int nose[2],
                              const double shift[2]);
/* --draws N: N frames drawn for each of the game's in the flight, by count
   rather than by the clock (src/game/replace/dat00/flt_main.c); 0 when not
   given. The frames between are traced alone by --trace-draw then. */
extern int alphaville_develop_draws;
/* --logic-dt N[/D]: the logic stepped by the clock (src/game/clock.h), each
   step N/D of the game's (1: the game's own, by way of the clock; 1/2: 60
   steps a second; 5/24: 144), whatever the logic setting; 0/0 when not
   given (src/game/replace/dat00/flt_main.c, logic_run). */
extern int alphaville_develop_dt_num, alphaville_develop_dt_den;
/* --logic-dt display:R[,R2...][:KIND|:FILE]: the logic stepped as
   framerate=deltatime steps it, by the length of each frame of the display's,
   but those lengths given here rather than measured (src/game/frame.c,
   alphaville_frame_step, takes them through alphaville_clock_frame as the
   measured ones): frames of a display of R a second on time; with jitter,
   frames late and early, dropped, long hitches, frames that took no time
   and the window moved; vrr, a display whose rate varies, the frames
   from 48 a second to R, drifting; free, vertical sync off, frames from
   0.2 to 8 ms and now and then longer; slow, a computer that draws 20 to
   29 frames a second; stall, frames on time and every 8 seconds a stall
   of a tenth of a second to 5; each drawn from a fixed sequence of
   numbers (docs/release.md); or the
   times, in ms, of a file's lines, again and again. With two rates or
   more, the display changes to the next every 10 seconds of the frames'
   time (the window dragged to another display). Whether given; and the
   next frame's time in seconds and the display's rate. */
extern int alphaville_develop_dt_display;
int alphaville_develop_frame_time(double *seconds, int *rate);
/* --log display: a frame of the display's took `seconds` at its `rate`, and
   was taken as a step of num/den game steps, of the kind
   alphaville_clock_frame says (src/game/frame.c). A run's lines are a
   file --logic-dt display:R:FILE reads back. */
void alphaville_develop_display(double seconds, int rate, int kind, int num, int den);
/* --log clock: one of the game's step counts (name) is at a multiple of 30
   (25 for PAL: a second; set 0) in the logic step that starts at `time`, in game steps on the
   logic's clock; or the game set it to `value` (set 1: it counts from
   there) in the step that ends at `time`. */
void alphaville_develop_clock(const char *name, int set, int value, double time);
/* --log events: the game did, or the clock had done, what `name` says
   (with a number of its own: a message's, a time) in the logic step under
   way. how: "step", by the game's own step; "clock", by the port's code at
   a time the clock opened (src/game/timed.h); "frame", by the game's HUD
   as the step's frame is drawn; "between", by the HUD in a frame between.
   The time is the logic step's start, or its end for the HUD's, which
   reads the counts the step has come to. */
void alphaville_develop_event(const char *name, int value, const char *how);

/* --log target (src/game/replace/dat00/hud_targets.c): the player's
   target in game frame `frame` changed from `before` to `after` (-1 for
   none), or its button was pressed; why: next or previous (a press),
   picked, gone, lost, or gone,picked or lost,picked (the game, by
   itself: docs/settings.md). */
void alphaville_develop_target(int frame, int before, int after, const char *why);
/* ... and in each game frame with a target, whether the HUD lists it,
   with a box whose middle is at (x, y) in the console's pixels (past 0
   and 320, 240 in a wide view's margins). */
void alphaville_develop_target_box(int frame, int target, int listed, int x, int y);
/* --trace-fine PATH: the things stepped by the logic's clock in finer
   units (src/game/fine.h; src/game/replace/dat00/plr_flight_fine.inc)
   written to PATH, a line a thing each logic step (tests/fine.py):
   whether it is on, and a line of it. The `kind`'s thing in `slot`, at the
   fine time `time` (game steps). what: "at", its n values as a logic step
   that runs no game step, or goes on past one, leaves them, and their
   rates a game step; "arrived", as it came to a whole time, before the
   game's step; then "seated", the game's record after that step and the
   amounts of the step that begins, or "made" for a thing that is new
   there. With --log placed: "drawn", the values a frame draws it with,
   its own of the time `time`, a game step behind the logic's while the
   camera is placed between its poses; "drawn-new" for a thing not there
   yet at that time, drawn where it was made. */
extern int alphaville_develop_fine_traced;
void alphaville_develop_fine(const char *what, double time, const char *kind, int slot, int n,
                             const double *values, const double *rates);
/* With --trace-draw, a block the game took from its heap: where, how long,
   and the return address of its caller less sys_heap_alloc's address. */
void alphaville_develop_heap(const void *block, int size, long caller);
void alphaville_develop_draw_end(const void *reference);

void alphaville_develop_view(int frame, int hud_shown, int dx, int dy, int kept, int gauges,
                             const int drawn[3], const int at[3], int backs);

/* --log camera: the target boxes drawn this frame: how many the game
   listed from its camera, how many are on the view's screen, and how many
   the view added for targets the game did not list (hud_targets.c). */
void alphaville_develop_boxes(int frame, int listed, int shown, int added);

/* --script's game controller (SDL's virtual one), with what the script
   sets on it by now: its instance ID, which the input takes in the place
   of any other controller (src/platform/input.c); -1 without one. */
int alphaville_develop_pad(void);

/* --press BUTTON:SECONDS[,...]: the controller's buttons (their bits in
   the pad record, src/platform/input.h) that the clock holds now, each pressed for a
   moment every so many seconds. */
unsigned int alphaville_develop_pressed(void);

/* Once a frame, when it has been shown (frame.c): --shots DIR[:SECONDS]
   writes the frame to DIR every so many seconds. */
void alphaville_develop_frame(void);
/* The same shot alone, for a frame of the menus drawn between theirs
   (frame.c), which PsyCross shows itself. */
void alphaville_develop_shot(void);

/* At each wait for a vblank (frame.c): --quit SECONDS ends the program,
   with status 0, once the game's time reaches SECONDS. */
void alphaville_develop_vsync(void);

/* Reads the options from the command line (on the web, from the page's
   address: ?mission=N, ?finish=won, ?press=cross:3). Returns 0, having
   said why, for one it cannot take. */
int alphaville_develop_args(int argc, char **argv);

/* --trace-motion PATH[:FROM:COUNT]: PsyCross's motion trace written to
   PATH (src/platform/trace.h, tools/motion.py), for the flight's frames drawn FROM
   (counted from 0) for COUNT, or all of them; called as each is drawn. */
void alphaville_develop_motion_frame(void);
/* --trace-menus: the trace's FROM and COUNT are the menus' frames shown
   (frame.h, alphaville_frame_menus) instead; called with each's number as
   it is drawn. */
void alphaville_develop_motion_menus(unsigned int frame);

/* F7 and F8, in the flight (src/platform/main.c passes the keys on). */
void alphaville_develop_keys(int key, char down);


#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_DEVELOP_H */
