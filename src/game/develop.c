/* A development build's options (develop.h). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_audio.h"
#if defined(PSYX_GLES3) && !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
/* OpenGL ES 3, as Android draws (ALPHAVILLE_GLES): its functions from its
   library, not glad's, which PsyCross then does not load. */
#include <GLES3/gl3.h>
#elif !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
#include "PsyX/common/glad.h"
#endif

#include "clock.h"
#include "develop.h"
#include "frame.h"
#include "frame_report.h"
#include "memory.h"
#include "../platform/input.h"
#include "../platform/log.h"
#include "../platform/overlay.h"
#include "../platform/settings.h"
#include "../platform/touch.h"
#include "../platform/trace.h"
#include "view.h"
#include "kanji.h"
#include "release.h"

int alphaville_develop_mission;
int alphaville_develop_fly;
int alphaville_develop_title;
int alphaville_develop_save_title;

void alphaville_develop_card(const char *what, int port, const char *name, int blocks, int result)
{
    printf("alphaville: card %d: %s %s, %d blocks: %d\n", port + 1, what, name, blocks, result);
}
int alphaville_develop_unlock;
int alphaville_develop_window_w, alphaville_develop_window_h;
int alphaville_develop_models_polygons;
int alphaville_develop_effects_polygons;
int alphaville_develop_expert;
int alphaville_develop_camera_game;

/* The game's missions, by their FREE MISSION number: 14, 18 and 20 are not
   missions (the list skips them; their stage is none). */
static int develop_is_mission(long n)
{
    return n >= 1 && n <= 33 && n != 14 && n != 18 && n != 20;
}

#ifdef __EMSCRIPTEN__
/* The page address's value of name (?name=value), copied into buf; 0 when
   it has none. */
EM_JS(int, develop_web_option, (const char *name, char *buf, int size), {
    const value = new URLSearchParams(window.location.search).get(UTF8ToString(name));
    if (value === null)
        return 0;
    stringToUTF8(value, buf, size);
    return 1;
});
#endif

/* The game's time since the start, in ms: its vblanks, sixty a second
   (fifty for a PAL release). The same as the clock's in a normal run, and
   the time a --fast run has played (the clock's is then much shorter). */
static Uint32 develop_ms(void)
{
    return (Uint32)((Uint64)PsyX_GetVBlanks() * 1000 / alphaville_release_vblanks());
}

/* A game step, in ms: a 30th of a second, a 25th for PAL. */
#define STEP_MS (1000.0 / alphaville_release_steps())

/* The part of a game step the logic's clock is past the last one run,
   with logic steps shorter than the game's: the game's time (the blanks
   counted) goes on a game step at a time, the logic steps between lie at
   these parts of it. The time of the last game step is kept as the blanks
   said it when its frame ended; between two, a blank may be counted
   early (a loop that reads the counter), which the parts do not follow. */
static double step_part, step_whole_ms;
static int step_parts;

/* --pad-steps: a script's "pad" lines are applied at the game's steps,
   as the console's logic takes them: the reads from a game step to the
   next all see the lines the console's logic's read at that game step
   sees, those set by its read a game step before. */
static int pad_steps, pad_steps_due = 1;
static double pad_steps_ms, pad_steps_next;

void alphaville_develop_step_part(int fine, double part, int ran)
{
    double now = PsyX_GetVBlanks() * 1000.0 / alphaville_release_vblanks();

    if (!fine)
    {
        step_parts = 0;
        return;
    }
    /* a game step just ran, or the parts begin, or the game's time went
       on without the clock (a pause's menu, a wait): the last game
       step's time a game step on, or what the blanks say when that is
       more than a game step from it */
    if (ran && step_parts)
        step_whole_ms += STEP_MS;
    if (!step_parts || fabs(now - (step_whole_ms + part * STEP_MS)) > 50)
        step_whole_ms = now - part * STEP_MS;
    step_parts = 1;
    step_part = part;
    if (ran)
        pad_steps_due = 1;
}


/* The game's time to the logic step, in ms. */
static double develop_step_ms(void)
{
    if (!step_parts)
        return PsyX_GetVBlanks() * 1000.0 / alphaville_release_vblanks();
    return step_whole_ms + step_part * STEP_MS;
}

/* The option --name's value: from the command line, or on the web from
   the page's address; NULL when it is not given. */
static const char *develop_option(int argc, char **argv, const char *name)
{
    int i;

    for (i = 1; i < argc - 1; i++)
    {
        if (argv[i][0] == '-' && argv[i][1] == '-' && strcmp(argv[i] + 2, name) == 0)
            return argv[i + 1];
    }
#ifdef __EMSCRIPTEN__
    {
        static char web[4][256];
        static int next;
        char *buf = web[next++ & 3];

        if (develop_web_option(name, buf, sizeof web[0]))
            return buf;
    }
#endif
    return NULL;
}

/* Whether TEXT is a number of digits, up to the next colon or its end
   (--trace-motion's, on every host) */
static int develop_digits(const char *text)
{
    const char *c = text;

    while (*c >= '0' && *c <= '9')
        c++;
    return c > text && (*c == 0 || *c == ':');
}

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
/* Whether the text is a number of seconds (--shots'). */
static int develop_timed_number(const char *text)
{
    char *end;
    double s = strtod(text, &end);

    return end != text && !*end && s >= 0;
}
#endif

/* "NAME[:SECONDS]": the name into name, and the seconds, above 0, after
   the last colon (fallback when there are none: a colon not followed by
   them is the name's). */
static void develop_timed(const char *text, char *name, size_t size, double *seconds, double fallback)
{
    const char *colon = strrchr(text, ':');
    size_t n = strlen(text);
    char *end;

    *seconds = fallback;
    if (colon)
    {
        double s = strtod(colon + 1, &end);

        if (end != colon + 1 && !*end && s >= 0)
        {
            *seconds = s;
            n = (size_t)(colon - text);
        }
    }
    if (n >= size)
        n = size - 1;
    memcpy(name, text, n);
    name[n] = 0;
}

void alphaville_develop_started(int n, const char *name)
{
    printf("alphaville: develop: %.1f s: mission %d (%s)\n", develop_ms() / 1000.0, n,
           name ? name : "?");
}

void alphaville_develop_saved(int status, unsigned int digest)
{
    printf("alphaville: develop: %.1f s: the save written at the title: status %d, digest %08x\n",
           develop_ms() / 1000.0, status, digest);
}

void alphaville_develop_flies(int n, const unsigned char *targets, int count)
{
    int i;

    printf("alphaville: develop: %.1f s: mission %d flies, ", develop_ms() / 1000.0, n);
    if (!targets)
        printf("no targets");
    else
    {
        printf("its targets");
        for (i = 0; i < count; i++)
            printf(" %02x", targets[i]);
    }
    printf("\n");
}

void alphaville_develop_results(const int values[6], const unsigned int digests[3])
{
    printf("alphaville: develop: %.1f s: results: stage %d time %d hp %d events %08x ok %d rank %d "
           "log %08x slot %08x shared %08x\n",
           develop_ms() / 1000.0, values[0], values[1], values[2], values[3], values[4], values[5], digests[0],
           digests[1], digests[2]);
}

void alphaville_develop_results_slot(int money, int points, int play_time, unsigned int kills,
                                     unsigned int times, unsigned int rest, int shared_play,
                                     unsigned int best)
{
    printf("alphaville: develop: %.1f s: results: slot money %d points %d play %d kills %08x times %08x "
           "rest %08x; shared play %d best %08x\n", develop_ms() / 1000.0, money, points, play_time, kills,
           times, rest, shared_play, best);
}

void alphaville_develop_results_track(const int xz[], int n)
{
    int i;

    printf("alphaville: develop: %.1f s: results: track", develop_ms() / 1000.0);
    for (i = 0; i < n; i++)
        printf(" %d,%d", xz[i] & 0xFF, xz[i] >> 8);
    printf("\n");
}

void alphaville_develop_replays(int n, unsigned int frame)
{
    if (n)
        printf("alphaville: develop: %.1f s: mission %d replays, frame drawn %u\n",
               develop_ms() / 1000.0, n, frame);
    else
        printf("alphaville: develop: %.1f s: the demo plays, frame drawn %u\n", develop_ms() / 1000.0,
               frame);
}

static int map_box_columns, map_box_rows;

void alphaville_develop_map_box(int columns, int rows)
{
    if (columns > map_box_columns)
        map_box_columns = columns;
    if (rows > map_box_rows)
        map_box_rows = rows;
}

/* --- Logs of the flight ------------------------------------------------ */

int alphaville_develop_log;

int alphaville_develop_dt_num, alphaville_develop_dt_den;
extern unsigned int alphaville_logic_steps, alphaville_logic_idle; /* src/game/replace/dat00/flt_main.c */

/* --logic-dt display:...: the display's frames (develop.h). */
int alphaville_develop_dt_display;
#define FRAME_RATES 8
static int frame_rates[FRAME_RATES], frame_rate_count;
/* what the display does besides its rate (develop.h) */
enum
{
    FRAMES_STEADY,
    FRAMES_JITTER,
    FRAMES_VRR,
    FRAMES_FREE,
    FRAMES_SLOW,
    FRAMES_STALL
};
static const char *const frame_kinds[] = { "", "jitter", "vrr", "free", "slow", "stall" };
static int frame_kind;
static double *frame_file;
static int frame_file_count, frame_file_next;
static double frame_clock;      /* the frames' time so far, in seconds */
static unsigned int frame_seed = 0x2545F491u;
static int frame_burst;         /* frames left of a run that take no time */

/* The next of a fixed sequence of numbers, from 0 to 1. */
static double frame_random(void)
{
    frame_seed ^= frame_seed << 13;
    frame_seed ^= frame_seed >> 17;
    frame_seed ^= frame_seed << 5;
    return (frame_seed >> 8) / 16777216.0;
}

/* A frame of a display of `period` seconds, as a host's display takes
   them now and then: mostly on time, give or take the swap's own; some
   late or early by more (a display whose rate varies, a busy host);
   frames dropped, two or three periods; a hitch longer than a game step
   (a file loaded, the host busy); a wait of half a second (the window
   moved); and runs of frames that took no time (vertical sync off). */
static double frame_jittered(double period)
{
    double u = frame_random();

    if (frame_burst > 0)
    {
        frame_burst--;
        return 0.0002;
    }
    if (u < 1.0 / 900)
        return 0.5;
    if (u < 1.0 / 300)
        return 0.045 + 0.06 * frame_random();
    if (u < 1.0 / 300 + 1.0 / 150)
    {
        frame_burst = 2 + (int)(frame_random() * 8);
        return 0.0002;
    }
    if (u < 0.05)
        return period * (2 + (frame_random() < 0.7 ? 0 : 1)) * (0.97 + 0.06 * frame_random());
    if (u < 0.17)
        return period * (0.5 + 1.1 * frame_random());
    return period * (0.95 + 0.1 * frame_random());
}

/* A frame of a display whose rate varies (variable refresh: G-Sync,
   FreeSync), up to `top` a second, the rate SDL reports: the frames come
   as the game has them ready, from 48 a second to the top, the rate
   drifting toward another every half second to two seconds (a scene that
   costs more or less), give or take 1% a frame. */
static double frame_vrr(int top)
{
    static double hz, toward, until;

    if (hz == 0)
        hz = toward = top;
    if (frame_clock >= until)
    {
        toward = 48 + (top - 48) * frame_random();
        until = frame_clock + 0.5 + 1.5 * frame_random();
    }
    hz += (toward - hz) * 0.05;
    return 1.0 / hz * (0.99 + 0.02 * frame_random());
}

/* A frame with vertical sync off and no frame limiter: as long as it took
   to draw, from a fifth of a millisecond (a third of them under one) to
   eight, now and then 10 to 25 (the host busy). */
static double frame_free(void)
{
    double u = frame_random();

    if (u < 0.33)
        return 0.0002 + 0.0008 * frame_random();
    if (u < 0.98)
        return 0.001 + 0.007 * frame_random();
    return 0.010 + 0.015 * frame_random();
}

/* A frame of a computer too slow for the game: 20 to 29 frames a second,
   drifting, each longer than a game step. */
static double frame_slow(void)
{
    static double fps = 25;

    fps += (frame_random() - 0.5) * 1.5;
    if (fps < 20)
        fps = 20;
    if (fps > 29)
        fps = 29;
    return 1.0 / fps;
}

/* Frames on time, and every 8 seconds of them a stall (the window dragged
   or moved, the program stopped, a file loaded): of 3 seconds, a tenth,
   5 and 0.6 in turn. */
static double frame_stall(double period)
{
    static const double stalls[] = { 3.0, 0.1, 5.0, 0.6 };
    static int next;
    static double at = 8;

    if (frame_clock >= at)
    {
        at = frame_clock + 8;
        return stalls[next++ % 4];
    }
    return period;
}

int alphaville_develop_frame_time(double *seconds, int *rate)
{
    int r;

    if (!alphaville_develop_dt_display)
        return 0;
    r = frame_rates[(int)(frame_clock / 10) % frame_rate_count];
    if (frame_file_count)
        *seconds = frame_file[frame_file_next++ % frame_file_count] / 1000;
    else if (frame_kind == FRAMES_JITTER)
        *seconds = frame_jittered(1.0 / r);
    else if (frame_kind == FRAMES_VRR)
        *seconds = frame_vrr(r);
    else if (frame_kind == FRAMES_FREE)
        *seconds = frame_free();
    else if (frame_kind == FRAMES_SLOW)
        *seconds = frame_slow();
    else if (frame_kind == FRAMES_STALL)
        *seconds = frame_stall(1.0 / r);
    else
        *seconds = 1.0 / r;
    *rate = r;
    frame_clock += *seconds;
    return 1;
}

void alphaville_develop_display(double seconds, int rate, int kind, int num, int den)
{
    static const char *const kinds[] = { "on time", "measured", "a wait", "capped", "the shortest" };

    if (alphaville_develop_log & ALPHAVILLE_LOG_DISPLAY)
        printf("alphaville: display: frame %.3f ms at %d a second: %s, a step of %d/%d\n", seconds * 1000, rate,
               kinds[kind], num, den);
}

/* The display's part of --logic-dt: "display:R[,R2...][:KIND|:FILE]". */
static int frame_times_parse(const char *value)
{
    const char *p = value + strlen("display:");
    char *end;

    frame_rate_count = 0;
    do
    {
        long r = strtol(p, &end, 10);

        if (end == p || r < 20 || r > 1000 || frame_rate_count == FRAME_RATES)
            return 0;
        frame_rates[frame_rate_count++] = (int)r;
        p = end;
    } while (*p == ',' && *++p);
    if (*p == ':')
    {
        int k;

        p++;
        for (k = FRAMES_JITTER; k <= FRAMES_STALL; k++)
            if (strcmp(p, frame_kinds[k]) == 0)
                frame_kind = k;
        if (frame_kind == FRAMES_STEADY)
        {
            FILE *f = fopen(p, "r");
            char line[256];
            int room = 0;

            if (!f)
                return 0;
            while (fgets(line, sizeof line, f))
            {
                /* a time in ms at the line's start, or --log display's */
                const char *at = strstr(line, "display: frame ");
                double ms;

                at = at ? at + strlen("display: frame ") : line;
                ms = strtod(at, &end);
                if (end == at || line[0] == '#')
                    continue;
                if (frame_file_count == room)
                {
                    room = room ? 2 * room : 256;
                    frame_file = realloc(frame_file, room * sizeof *frame_file);
                }
                frame_file[frame_file_count++] = ms;
            }
            fclose(f);
            if (!frame_file_count)
                return 0;
        }
    }
    else if (*p)
        return 0;
    alphaville_develop_dt_display = 1;
    return 1;
}

void alphaville_develop_clock(const char *name, int set, int value, double time)
{
    int num, den;

    alphaville_clock_dt(&num, &den);
    printf("alphaville: clock: %s %s %d: time %.4f dt %d/%d\n", name, set ? "set" : "at", value, time, num,
           den);
}

void alphaville_develop_event(const char *name, int value, const char *how)
{
    int num, den;
    int end = strcmp(how, "frame") == 0 || strcmp(how, "between") == 0;

    if (!(alphaville_develop_log & ALPHAVILLE_LOG_EVENTS))
        return;
    alphaville_clock_dt(&num, &den);
    printf("alphaville: event: %s %d: %s time %.4f dt %d/%d\n", name, value, how,
           end ? alphaville_clock_time_end() : alphaville_clock_time(), num, den);
}

void alphaville_develop_target(int frame, int before, int after, const char *why)
{
    if (alphaville_develop_log & ALPHAVILLE_LOG_TARGET)
        printf("alphaville: target: frame %d at %.3f s: %d to %d: %s\n", frame, develop_ms() / 1000.0, before,
               after, why);
}

void alphaville_develop_target_box(int frame, int target, int listed, int x, int y)
{
    if (!(alphaville_develop_log & ALPHAVILLE_LOG_TARGET))
        return;
    if (listed)
        printf("alphaville: target box: frame %d: %d at %d %d\n", frame, target, x, y);
    else
        printf("alphaville: target box: frame %d: %d off\n", frame, target);
}

int alphaville_develop_fine_traced;
static FILE *fine_file; /* --trace-fine's */

void alphaville_develop_fine(const char *what, double time, const char *kind, int slot, int n,
                             const double *values, const double *rates)
{
    int i;

    if (!fine_file)
        return;
    fprintf(fine_file, "%s %.9f %s %d:", what, time, kind, slot);
    for (i = 0; i < n; i++)
        fprintf(fine_file, " %.14g", values[i]);
    fprintf(fine_file, " by");
    for (i = 0; i < n; i++)
        fprintf(fine_file, " %.14g", rates[i]);
    fprintf(fine_file, "\n");
}

void alphaville_develop_state(int frame, unsigned int digest)
{
    printf("alphaville: state: frame %d: %08x\n", frame, digest);
}

void alphaville_develop_camera(int frame, int mode, int target, const int forward[3],
                               const int player[3], const int place[3], int aim,
                               const int toward[3], const int up[3], const int player_up[3],
                               int whole)
{
    printf("alphaville: camera: %.2f s: frame %d: mode %d target %d forward %d %d %d "
           "player %d %d %d place %d %d %d aim %d toward %d %d %d up %d %d %d player up %d %d %d "
           "whole %d\n",
           develop_ms() / 1000.0, frame, mode, target, forward[0], forward[1], forward[2], player[0], player[1],
           player[2], place[0], place[1], place[2], aim, toward[0], toward[1], toward[2], up[0], up[1],
           up[2], player_up[0], player_up[1], player_up[2], whole);
}

void alphaville_develop_drawn(int frame, int between, int share, const int camera[3],
                              const int forward[3], const int player[3], const int box[3],
                              const int angles[3], int turned, int actor, const int at[3],
                              const int box_at[2], const int nose[2], const double shift[2])
{
    static const int none[3];

    if (!at)
        at = none;
    printf("alphaville: drawn: frame %d: %s share %d camera %d %d %d forward %d %d %d "
           "player %d %d %d box %d %d %d hud %d %d %d turned %d actor %d %d %d %d boxat %.3f %.3f "
           "nose %d %d %.3f %.3f\n",
           frame, between ? "between" : "update", share, camera[0], camera[1], camera[2],
           forward[0], forward[1], forward[2], player[0], player[1], player[2], box[0],
           box[0] < 0 ? 0 : box[1], box[0] < 0 ? 0 : box[2], angles[0], angles[1], angles[2],
           turned, actor, at[0], at[1], at[2], box[0] < 0 ? 0.0 : box_at[0] / 256.0,
           box[0] < 0 ? 0.0 : box_at[1] / 256.0, nose[0], nose[0] ? nose[1] : 0, nose[0] ? shift[0] : 0.0,
           nose[0] ? shift[1] : 0.0);
}

void alphaville_develop_player_step(int frame, const int place[3], const int angles[3], int speed,
                                   const int rates[3])
{
    printf("alphaville: player: frame %d: place %d %d %d angles %d %d %d speed %d rates %d %d %d\n", frame,
           place[0], place[1], place[2], angles[0], angles[1], angles[2], speed, rates[0], rates[1],
           rates[2]);
}

void alphaville_develop_player_drawn(double time, double logic, int shown, const double place[3],
                                     const double turn[3], const int camera[3], const int forward[3])
{
    printf("alphaville: player: drawn %.4f logic %.4f %s: place %.2f %.2f %.2f turn %.3f %.3f %.3f "
           "camera %d %d %d forward %d %d %d ms %.2f\n",
           time, logic, shown ? "clock" : "poses", place[0], place[1], place[2], turn[0], turn[1], turn[2],
           camera[0], camera[1], camera[2], forward[0], forward[1], forward[2], develop_step_ms());
}

void alphaville_develop_others(const char *kind, const char *what, int frame, double logic, double shows, int phase, int how,
                               const int camera[3], const int forward[3], const int player[3],
                               const int player_rot[3], int n, const int *actors)
{
    int i;

    printf("alphaville: %s: %s %d logic %.4f shows %.4f phase %x how %d camera %d %d %d forward %d %d %d "
           "player %d %d %d %d %d %d actors",
           kind, what, frame, logic, shows, phase, how, camera[0], camera[1], camera[2], forward[0], forward[1],
           forward[2], player[0], player[1], player[2], player_rot[0], player_rot[1], player_rot[2]);
    for (i = 0; i < n; i++)
    {
        const int *a = actors + 7 * i;

        printf(" %d:%d,%d,%d,%d,%d,%d", a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    }
    printf("\n");
}

/* --movie and --log trace (develop.h). */
int alphaville_develop_trace_every = 15;
int alphaville_develop_trace_dump = -1;
int alphaville_develop_trace_own;

typedef struct
{
    int step;
    unsigned char record[8];
} MovieLine;

static MovieLine *movie;
static int movie_lines;
static int movie_seeded;           /* the movie has a start line */
static unsigned int movie_seed;
/* its init lines: records word for word, to start from */
typedef struct
{
    char kind[8]; /* "actor", "tgt" */
    int index;
    int count;
    int *at;             /* each word's place in the record, in words */
    unsigned int *words;
} MovieInit;
static MovieInit *movie_inits;
static int movie_init_count;

/* A trace's lines, anywhere in a line: its `pad` lines ("trace: STEP pad
   RECORD", in the order of their steps), its `start` line's seed and its
   `init` lines' words. */
static int movie_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[4096]; /* an init line: a record's 93 words */
    int room = 0;

    if (!f)
    {
        alphaville_error("--movie: cannot read %s", path);
        return 0;
    }
    while (fgets(line, sizeof line, f))
    {
        const char *t = strstr(line, "trace: ");
        char hex[17];
        int step, i;
        unsigned int b;

        if (!strchr(line, '\n') && !feof(f))
        {
            alphaville_error("--movie: %s has a line longer than %d characters", path, (int)sizeof line - 1);
            fclose(f);
            return 0;
        }
        if (t && sscanf(t, "trace: %d start seed=%x", &step, &b) == 2)
        {
            movie_seeded = 1;
            movie_seed = b;
            continue;
        }
        {
            char kind[8];
            int index, n = 0;
            const char *w;
            MovieInit *in;

            if (t && sscanf(t, "trace: %d init%7[a-z]%d", &step, kind, &index) == 3)
            {
                movie_inits = (MovieInit *)realloc(movie_inits, (movie_init_count + 1) * sizeof *movie_inits);
                in = &movie_inits[movie_init_count++];
                SDL_strlcpy(in->kind, kind, sizeof in->kind);
                in->index = index;
                in->at = (int *)malloc(128 * sizeof *in->at);
                in->words = (unsigned int *)malloc(128 * sizeof *in->words);
                for (w = strstr(t, " w"); w && n < 128; w = strstr(w + 1, " w"))
                {
                    char *eq;
                    long at = strtol(w + 2, &eq, 10);

                    if (*eq == '=' && at >= 0)
                    {
                        in->at[n] = (int)at;
                        in->words[n++] = (unsigned int)strtoul(eq + 1, NULL, 16);
                    }
                }
                in->count = n;
                continue;
            }
        }
        if (!t || sscanf(t, "trace: %d pad %16[0-9a-fA-F]", &step, hex) != 2 || strlen(hex) != 16)
            continue;
        if (movie_lines && step < movie[movie_lines - 1].step)
        {
            alphaville_error("--movie: %s goes back to step %d", path, step);
            fclose(f);
            return 0;
        }
        if (movie_lines == room)
        {
            room = room ? 2 * room : 1024;
            movie = (MovieLine *)realloc(movie, room * sizeof *movie);
        }
        movie[movie_lines].step = step;
        for (i = 0; i < 8; i++)
        {
            sscanf(hex + 2 * i, "%2x", &b);
            movie[movie_lines].record[i] = (unsigned char)b;
        }
        movie_lines++;
    }
    fclose(f);
    if (!movie_lines)
    {
        alphaville_error("--movie: %s has no \"trace: STEP pad RECORD\" line", path);
        return 0;
    }
    printf("alphaville: movie: %d lines from step %d to %d\n", movie_lines, movie[0].step,
           movie[movie_lines - 1].step);
    return 1;
}

void alphaville_develop_trace_words(int step, const char *name, int slot, const unsigned int *words, int n)
{
    int i;

    printf("alphaville: trace: %d %s%d", step, name, slot);
    for (i = 0; i < n; i++)
        printf(" w%d=%08x", i, words[i]);
    printf("\n");
}

int alphaville_develop_movie_seed(unsigned int *seed)
{
    if (movie_seeded)
        *seed = movie_seed;
    return movie_seeded;
}

int alphaville_develop_movie_init(int i, const char **kind, int *index, const int **at,
                                  const unsigned int **words)
{
    if (i < 0 || i >= movie_init_count)
        return -1;
    *kind = movie_inits[i].kind;
    *index = movie_inits[i].index;
    *at = movie_inits[i].at;
    *words = movie_inits[i].words;
    return movie_inits[i].count;
}

void alphaville_develop_trace_start(int step, unsigned int seed, const int choices[9], int heap_used,
                                    int replay)
{
    printf("alphaville: trace: %d start seed=%08x level=%d ac_set=%d stage=%d alt_route=%d mission=%d "
           "aircraft=%d wingman=%d wingman_ac=%d expert=%d\n", step, seed, choices[0], choices[1],
           choices[2], choices[3], choices[4], choices[5], choices[6], choices[7], choices[8]);
    printf("alphaville: trace: %d heap used=%d replay=%d\n", step, heap_used, replay);
}

int alphaville_develop_movie_playing(void)
{
    return movie_lines > 0;
}

int alphaville_develop_movie(int step, unsigned char record[8])
{
    static int at;
    int lo = 0, hi = movie_lines - 1;

    if (!movie_lines || step < movie[0].step)
        return 0;
    /* the last line at or before the step; the steps go on, so from the last */
    if (at < movie_lines && movie[at].step <= step && (at + 1 == movie_lines || movie[at + 1].step > step))
        lo = hi = at;
    while (lo < hi)
    {
        int mid = (lo + hi + 1) / 2;

        if (movie[mid].step <= step)
            lo = mid;
        else
            hi = mid - 1;
    }
    at = lo;
    memcpy(record, movie[at].record, 8);
    return 1;
}

void alphaville_develop_trace_pad(int step, const unsigned char record[8])
{
    printf("alphaville: trace: %d pad %02x%02x%02x%02x%02x%02x%02x%02x\n", step, record[0], record[1],
           record[2], record[3], record[4], record[5], record[6], record[7]);
}

void alphaville_develop_trace_state(int step, unsigned int seed, int phase)
{
    printf("alphaville: trace: %d state seed=%08x phase=%x\n", step, seed, (unsigned int)phase);
}

void alphaville_develop_trace_actor(int step, int slot, const int v[11], int has_hdg)
{
    printf("alphaville: trace: %d actor%d flags=%x hp=%d target=%d x=%d y=%d z=%d pitch=%d yaw=%d roll=%d "
           "speed=%d\n", step, slot, (unsigned int)v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9]);
    if (has_hdg)
        printf("alphaville: trace: %d tgt%d hdg=%d\n", step, slot, v[10]);
}

void alphaville_develop_player_input(double logic, int held, const int axes[4])
{
    printf("alphaville: player: input logic %.4f ms %.2f: held %x axes %d %d %d %d\n", logic,
           develop_step_ms(), held, axes[0], axes[1], axes[2], axes[3]);
}

void alphaville_develop_speed(int frame, int speed, int throttle)
{
    printf("alphaville: speed: %.2f s: frame %d: speed %d throttle %d\n", develop_ms() / 1000.0,
           frame, speed, throttle);
}

void alphaville_develop_view(int frame, int hud_shown, int dx, int dy, int kept, int gauges,
                             const int drawn[3], const int at[3], int backs)
{
    printf("alphaville: view: frame %d: hud %s %d %d kept %d gauges %d", frame,
           hud_shown ? "shown" : "hidden", dx, dy, kept, gauges);
    if (drawn && at)
        printf(" aircraft drawn %d %d %d at %d %d %d backs %d", drawn[0], drawn[1], drawn[2], at[0],
               at[1], at[2], backs);
    printf("\n");
}

void alphaville_develop_boxes(int frame, int listed, int shown, int added)
{
    printf("alphaville: boxes: frame %d: listed %d shown %d added %d\n", frame, listed, shown,
           added);
}

/* --- Finishing a flight ------------------------------------------------ */

static int finish_how;          /* --finish: won or lost, or 0 */
static double finish_after = 5; /* its seconds */
static int finish_key;          /* F7 or F8, until the flight takes it */
/* The game's steps flown in this flight, pauses aside: one a call of the
   flight's frame (flt_frame holds one game step at every logic rate), so
   that a flight ends at the same game step whatever the rate. */
static unsigned int finish_flown;

void alphaville_develop_keys(int key, char down)
{
    if (!down)
        return;
    if (key == SDL_SCANCODE_F7)
        finish_key = ALPHAVILLE_FINISH_WON;
    else if (key == SDL_SCANCODE_F8)
        finish_key = ALPHAVILLE_FINISH_LOST;
}

int alphaville_develop_finish(int flying)
{
    int how = 0;

    if (flying <= 0)
    {
        /* A key pressed before the player flies, in a pause or after, is
           dropped; the time flown starts again outside the flight. */
        finish_key = 0;
        if (flying < 0)
            finish_flown = 0;
        return 0;
    }
    if (finish_key)
        how = finish_key;
    else if (finish_how && ++finish_flown > finish_after * alphaville_release_steps())
        how = finish_how;
    finish_key = 0;
    if (how)
        finish_flown = 0;
    return how;
}

void alphaville_develop_finished(int how, int n, int landing)
{
    if (landing)
        printf("alphaville: develop: %.1f s: mission %d's landing ends\n", develop_ms() / 1000.0, n);
    else
        printf("alphaville: develop: %.1f s: mission %d ends as %s\n", develop_ms() / 1000.0, n,
               how == ALPHAVILLE_FINISH_WON ? "won" : "lost");
}

/* --- GPU dumps ---------------------------------------------------------- */

#define GPUDUMP_VBLANKS 4

static char gpudump_path[1024]; /* --gpudump: the file, or empty */
static double gpudump_at;       /* its game seconds */

/* At the vblank waits: the dump starts once the game's time reaches its
   seconds, between two of the game's frames. */
static void develop_gpudump(void)
{
    if (!gpudump_path[0] || develop_ms() < gpudump_at * 1000)
        return;
    if (PsyX_GPUDump_Begin(gpudump_path, GPUDUMP_VBLANKS, alphaville_release_code()))
        printf("alphaville: develop: %.1f s: GPU dump to %s\n", develop_ms() / 1000.0, gpudump_path);
    else
        alphaville_error("cannot write %s", gpudump_path);
    gpudump_path[0] = 0;
}

/* --- What the drawing writes ------------------------------------------ */

int alphaville_develop_draws;
/* The flight's frames drawn and its updates (src/game/replace/dat00/flt_main.c). */
extern unsigned int alphaville_flight_frames, alphaville_flight_updates;
extern unsigned int alphaville_flight_spread[32];
extern unsigned int alphaville_frame_kinds[]; /* frame.c */
extern unsigned int alphaville_missile_hits;  /* src/game/replace/dat00/plr_flight.c */
extern unsigned int alphaville_things_between, alphaville_things_newest;
extern unsigned int alphaville_effects_between, alphaville_effects_newest;
extern unsigned int alphaville_ground_faces, alphaville_ground_full, alphaville_ground_whole; /* its flt_main_ground.inc */
extern unsigned int alphaville_model_faces, alphaville_model_full;   /* its flt_main_models.inc */
extern unsigned int alphaville_model_replaced, alphaville_model_replaced_triangles; /* the player's own model drawn */
extern unsigned int alphaville_model_replaced_textured, alphaville_model_replaced_pixel; /* its triangles textured, lit per pixel */
extern double alphaville_model_replaced_apart, alphaville_model_replaced_least, alphaville_model_replaced_most;
extern unsigned int alphaville_model_player;                        /* the game's models of the player's aircraft drawn */
/* drawdistance=far (its flt_main.c): what was drawn past the console's distances. */
extern unsigned int alphaville_distance_cells, alphaville_distance_objects, alphaville_distance_models,
    alphaville_distance_effects, alphaville_distance_reached, alphaville_distance_faces,
    alphaville_distance_high;
extern unsigned int alphaville_shading_lit;                         /* the lit model lit per pixel */
extern unsigned int alphaville_shading_fogged;                      /* cells and map objects faded per pixel */
extern double alphaville_shading_off;
extern unsigned int alphaville_effect_shapes[6], alphaville_effect_full; /* its flt_main_effects.inc */
extern unsigned int alphaville_replayed_between, alphaville_replayed_newest;
extern int alphaville_aircraft_whole; /* its flight's player drawn from the whole model */
/* A recording's frames drawn toward its next frame, read ahead; the next
   frames read that the game's step then loaded, and those it did not. */
extern unsigned int alphaville_recorded_frames, alphaville_recorded_arrived, alphaville_recorded_off;
extern unsigned int alphaville_camera_made[5], alphaville_camera_far, alphaville_camera_shifted; /* its camera in floating point */
/* The things stepped by the clock that arrived where the game's step put
   them, and that did not: the rounds, the missiles, the debris, the
   sprites, the other actors (src/game/replace/dat00/plr_flight_fine.inc);
   the actors' places and attitudes apart, and the frames' actors drawn
   from the logic. */
extern unsigned int alphaville_fine_landed_count[5], alphaville_fine_off_count[5];
extern unsigned int alphaville_actor_place_landed, alphaville_actor_place_off;
extern unsigned int alphaville_actor_turn_landed, alphaville_actor_turn_off;
extern double alphaville_actor_place_most, alphaville_actor_turn_most;
extern unsigned int alphaville_actors_drawn, alphaville_mapobjs_drawn;
extern unsigned int alphaville_player_shares, alphaville_player_placed, alphaville_player_same,
    alphaville_player_summed, alphaville_player_left;
extern int alphaville_player_first;
extern double alphaville_fine_off_most[5];

static double trace_at;       /* --trace-draw: its game seconds, or 0 */
static int motion_on, motion_from, motion_count = 1 << 30; /* --trace-motion's frames */
static int motion_menus;                                    /* --trace-menus: the menus' */

void alphaville_develop_motion_frame(void)
{
    int frame = (int)alphaville_flight_frames;

    if (motion_on && !motion_menus)
        PsyX_Trace_Pause(!(frame >= motion_from && frame - motion_from < motion_count));
}

void alphaville_develop_motion_menus(unsigned int frame)
{
    if (motion_on && motion_menus)
        PsyX_Trace_Pause(!((int)frame >= motion_from && (int)frame - motion_from < motion_count));
}
static int trace_updates = 30; /* and how many of the game's frames */
static int trace_done;
static unsigned char *trace_before, *trace_written;
static int trace_active;

void alphaville_develop_heap(const void *block, int size, long caller)
{
    unsigned char *arena;
    unsigned long arena_size;

    if (trace_at <= 0)
        return;
    alphaville_memory_arena(&arena, &arena_size);
    printf("alphaville: draw-trace: heap %lu %d %ld\n",
           (unsigned long)((const unsigned char *)block - arena), size, caller);
}

void alphaville_develop_draw_begin(void)
{
    unsigned char *arena;
    unsigned long size;

    trace_active = 0;
    if (trace_at <= 0 || trace_done >= trace_updates || develop_ms() < trace_at * 1000)
        return;
    alphaville_memory_arena(&arena, &size);
    if (!trace_before)
    {
        trace_before = (unsigned char *)malloc(size);
        trace_written = (unsigned char *)calloc(size, 1);
        if (!trace_before || !trace_written)
            return;
    }
    memcpy(trace_before, arena, size);
    trace_active = 1;
}

void alphaville_develop_draw_end(const void *reference)
{
    unsigned char *arena;
    unsigned long size, i, start;

    if (!trace_active)
        return;
    trace_active = 0;
    alphaville_memory_arena(&arena, &size);
    for (i = 0; i < size; i++)
        trace_written[i] |= arena[i] != trace_before[i];
    if (++trace_done < trace_updates)
        return;
    printf("alphaville: draw-trace: %d updates, reference sys_frame_count %lu\n", trace_updates,
           (unsigned long)((const unsigned char *)reference - arena));
    for (i = 0; i < size;)
    {
        if (!trace_written[i])
        {
            i++;
            continue;
        }
        start = i;
        while (i < size && trace_written[i])
            i++;
        printf("alphaville: draw-trace: %lu %lu\n", start, i - start);
    }
    fflush(stdout);
}

/* --- Quitting ----------------------------------------------------------- */

static double quit_after; /* --quit: the game's seconds, or 0 */

void alphaville_develop_vsync(void)
{
    develop_gpudump();
    if (quit_after > 0 && develop_ms() >= quit_after * 1000)
    {
        unsigned int exact, total;
        PsyX_Subpixel_Counts(&exact, &total);
        printf("alphaville: develop: %u of %u polygon vertices drawn sub-pixel\n", exact, total);
        PsyX_Subpixel_PerspectiveCounts(&exact, &total);
        printf("alphaville: develop: %u of %u polygons drawn in perspective\n", exact, total);
        PsyX_Subpixel_PartialCount(&exact);
        printf("alphaville: develop: %u of %u polygons with some corners projected, not all\n", exact,
               total);
        printf("alphaville: develop: the map's ground at most %d of 32 cells across, %d of 23 rows\n",
               map_box_columns, map_box_rows);
        PsyX_VRAM_ClippedCount(&exact);
        printf("alphaville: develop: %u drawings off screen past VRAM's edges\n", exact);
        printf("alphaville: develop: the Kanji ROM's glyphs: %u given, %u with dots\n", alphaville_kanji_given,
               alphaville_kanji_dotted);
        {
            unsigned int cut, widened, projected;

            PsyX_WideKeep2DCounts(&cut, &widened, &projected);
            printf("alphaville: develop: the menus in a wide view: %u frames; their 2D cut at the display's "
                   "edges %u, widened to the margins %u; their 3D drawn past the display %u; lines past "
                   "the console's screen %u; the title's clouds to the edges %u, short %u\n",
                   alphaville_view_menu_frames, cut, widened, projected, alphaville_view_margin_lines,
                   alphaville_view_margin_clouds_reached, alphaville_view_margin_clouds_short);
        }
        {
            unsigned int between[PSYX_BETWEEN_COUNTS];

            PsyX_Between_Counts(between);
            printf("alphaville: develop: the menus at the display's rate: %u frames shown for %u of the "
                   "game's, %u of them between, %u waits drawing none; scenes kept %u, not drawn again %u, "
                   "drawn again %u, cuts %u; primitives %u, found in the scene before %u; frames between "
                   "drawn %u; primitives kept in place %u, partners refused %u, placed by their corners %u; "
                   "changes of screen %u\n",
                   alphaville_menus_frames, alphaville_menus_updates, alphaville_menus_between,
                   alphaville_menus_waited, between[PSYX_BETWEEN_SCENES], between[PSYX_BETWEEN_UNDRAWABLE],
                   between[PSYX_BETWEEN_DRAWN], between[PSYX_BETWEEN_CUTS], between[PSYX_BETWEEN_PRIMS],
                   between[PSYX_BETWEEN_FOUND], between[PSYX_BETWEEN_BETWEEN], between[PSYX_BETWEEN_STILL],
                   between[PSYX_BETWEEN_REFUSED], between[PSYX_BETWEEN_PLACED], alphaville_menus_screens);
        }
        printf("alphaville: develop: %u frames drawn for %u of the flight's;", alphaville_flight_frames,
               alphaville_flight_updates);
        for (int i = 0; i < 32; i++)
            if (alphaville_flight_spread[i])
                printf(" %u in %d", alphaville_flight_spread[i], i + 1);
        printf("\n");
        printf("alphaville: develop: %u logic steps for %u of the flight's\n", alphaville_logic_steps,
               alphaville_flight_updates);
        printf("alphaville: develop: the logic's clock at %.4f game steps; the display's frames on time %u, "
               "measured %u, waits %u, capped at a game step %u, the shortest %u; calls of the game's frame with no game step %u\n",
               alphaville_clock_time_end(), alphaville_frame_kinds[ALPHAVILLE_FRAME_ON_TIME],
               alphaville_frame_kinds[ALPHAVILLE_FRAME_MEASURED], alphaville_frame_kinds[ALPHAVILLE_FRAME_WAIT],
               alphaville_frame_kinds[ALPHAVILLE_FRAME_CAPPED],
               alphaville_frame_kinds[ALPHAVILLE_FRAME_SHORTEST_KIND], alphaville_logic_idle);
        printf("alphaville: develop: %u things placed between, %u drawn where they are; "
               "in recordings %u and %u\n",
               alphaville_things_between, alphaville_things_newest, alphaville_replayed_between,
               alphaville_replayed_newest);
        printf("alphaville: develop: %u effects placed between, %u drawn where they are\n",
               alphaville_effects_between, alphaville_effects_newest);
        printf("alphaville: develop: recordings at the logic's time: %u frames drawn toward the next frame "
               "read ahead; %u next frames loaded as read, %u not (cuts)\n",
               alphaville_recorded_frames, alphaville_recorded_arrived, alphaville_recorded_off);
        printf("alphaville: develop: stepped by the clock, arrived where the game's step put them:");
        for (int i = 0; i < 5; i++)
        {
            static const char *const kinds[] = { "rounds", "missiles", "debris", "sprites", "actors" };

            printf(" %s %u, off %u (%.1f at most)%s", kinds[i], alphaville_fine_landed_count[i],
                   alphaville_fine_off_count[i], alphaville_fine_off_most[i], i < 4 ? ";" : "\n");
        }
        printf("alphaville: develop: missiles' steps that hit, stepped to meet their targets: %u\n",
               alphaville_missile_hits);
        printf("alphaville: develop: the other actors on the clock: places arrived %u, off %u (%.1f at "
               "most); attitudes arrived %u, off %u (%.1f angle units at most); %u drawn from the logic, %u of "
               "the map's objects placed on them\n",
               alphaville_actor_place_landed, alphaville_actor_place_off, alphaville_actor_place_most,
               alphaville_actor_turn_landed, alphaville_actor_turn_off, alphaville_actor_turn_most,
               alphaville_actors_drawn, alphaville_mapobjs_drawn);
        printf("alphaville: develop: the player's aircraft on the clock: %u shares of a game step, %u "
               "frames drawn from them; game steps the game's own %u, summed over a change of the "
               "controls %u, left to the game's step %u; the first of those at step %d\n",
               alphaville_player_shares, alphaville_player_placed, alphaville_player_same,
               alphaville_player_summed, alphaville_player_left, alphaville_player_first);
        {
            unsigned int meshes, polygons, dropped;

            PsyX_Mesh_Counts(&meshes, &polygons, &dropped);
            printf("alphaville: develop: %u meshes drawn, %u polygons, %u left out\n", meshes, polygons,
                   dropped);
            printf("alphaville: develop: %u faces of the ground given as meshes, %u without a packet\n",
                   alphaville_ground_faces, alphaville_ground_full);
            printf("alphaville: develop: %u far faces of the ground with the whole picture, not its half-size copy\n",
                   alphaville_ground_whole);
            {
                unsigned int found, missed, made;

                PsyX_Mesh_FarCounts(&found, &missed, &made);
                printf("alphaville: develop: mipmapped polygons from the copies %u, none free %u; copies made %u\n",
                       found, missed, made);
            }
            {
                unsigned int switches, waits, checked, differ;
                const int textures = PsyX_Mesh_FarRing(&switches, &waits);

                PsyX_Mesh_FarCheck(&checked, &differ);
                printf("alphaville: develop: the copies' ring of %d textures, %u switches, %u waits; copies read "
                       "back from the GPU: %u differ of %u\n",
                       textures, switches, waits, differ, checked);
            }
            printf("alphaville: develop: %u faces of the models given as meshes, %u without a packet\n",
                   alphaville_model_faces, alphaville_model_full);
            printf("alphaville: develop: the player's own model drawn %u times for the game's, %u triangles; in "
                   "the camera's space its box's middle %.4f of the game model's box at most from that one's, "
                   "its size %.3f to %.3f of it; %u triangles textured, %u lit per pixel\n",
                   alphaville_model_replaced, alphaville_model_replaced_triangles, alphaville_model_replaced_apart,
                   alphaville_model_replaced ? alphaville_model_replaced_least : 0.0,
                   alphaville_model_replaced_most, alphaville_model_replaced_textured,
                   alphaville_model_replaced_pixel);
            printf("alphaville: develop: past the console's distances: %u cells of the ground (%u the high "
                   "ground's), %u faces, %u map objects, %u models, %u effects; %u cells within the setting's\n",
                   alphaville_distance_cells, alphaville_distance_high, alphaville_distance_faces,
                   alphaville_distance_objects,
                   alphaville_distance_models, alphaville_distance_effects, alphaville_distance_reached);
            printf("alphaville: develop: shading per pixel: %u corners of the lit model, a corner's colour "
                   "%.2f at most from the coprocessor's; %u cells and map objects in the fog by the pixel\n",
                   alphaville_shading_lit, alphaville_shading_off, alphaville_shading_fogged);
            printf("alphaville: develop: effects given as meshes: %u rounds, %u sprites, %u exhausts' triangles, "
                   "%u debris, %u of the rain, %u stars; %u without a packet\n",
                   alphaville_effect_shapes[0], alphaville_effect_shapes[1], alphaville_effect_shapes[2],
                   alphaville_effect_shapes[3], alphaville_effect_shapes[4], alphaville_effect_shapes[5],
                   alphaville_effect_full);
            printf("alphaville: develop: the camera in floats: %u updates from the player's attitude, "
                   "%u from the direction to a place, %u from its whole angles, %u the look's turn, "
                   "%u the game's matrix; %u placed by it; %u frames drawn with the game's\n",
                   alphaville_camera_made[2], alphaville_camera_made[3], alphaville_camera_made[1],
                   alphaville_camera_made[4], alphaville_camera_made[0], alphaville_camera_shifted,
                   alphaville_camera_far);
        }
        printf("alphaville: develop: %.1f s: quit\n", develop_ms() / 1000.0);
        PsyX_GPUDump_End();
        fflush(stdout);
        exit(0);
    }
}

/* --- The sound's output ------------------------------------------------ */

/* --audio-out FILE.wav: every frame the SPU puts out (the voices, the CD
   input, the master volume), 16-bit stereo at 44100 Hz, from the start; with
   --fast the game's own time's, the same for each run. The header's sizes
   are written after each part, so the file is whole whenever the game
   quits. */
static FILE *audio_file;
static unsigned int audio_frames;

static void audio_put32(unsigned char *p, unsigned int v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

static void audio_header(void)
{
    static const unsigned char head[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
                                            16, 0, 0, 0, 1, 0, 2, 0, 0x44, 0xAC, 0, 0, 0x10, 0xB1, 2, 0,
                                            4, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0 };
    unsigned char h[44];

    memcpy(h, head, sizeof h);
    audio_put32(h + 4, 36 + audio_frames * 4);
    audio_put32(h + 40, audio_frames * 4);
    fseek(audio_file, 0, SEEK_SET);
    fwrite(h, 1, sizeof h, audio_file);
    fseek(audio_file, 0, SEEK_END);
}

static void audio_tap(const short *frames, int count, void *user)
{
    unsigned char buf[1024 * 4];
    int i, n;

    (void)user;
    while (count > 0)
    {
        n = count > 1024 ? 1024 : count;
        /* little-endian, whatever the host */
        for (i = 0; i < n * 2; i++)
        {
            buf[i * 2] = (unsigned char)frames[i];
            buf[i * 2 + 1] = (unsigned char)((unsigned short)frames[i] >> 8);
        }
        fwrite(buf, 4, (size_t)n, audio_file);
        audio_frames += (unsigned int)n;
        frames += n * 2;
        count -= n;
    }
    audio_header();
    fflush(audio_file);
}

/* --- Pressing buttons -------------------------------------------------- */

#define PRESS_MAX 8
#define PRESS_HOLD_MS 100
#define SCRIPT_MAX 4096

/* The buttons pressed every so often (--press, or a script's "every"). */
typedef struct
{
    unsigned int bit;
    Uint32 period;
} Press;

static Press press[PRESS_MAX];
static int press_count;
static Uint32 press_since;
static Press press_saved[PRESS_MAX]; /* while a script is read */

/* --script: what it does at its times, in order (ms since the start). */
typedef struct
{
    Uint32 at;
    unsigned int bit; /* a button pressed once, or 0 for "every" or "pad" */
    char *every;      /* the new list of buttons pressed every so often */
    int pad;          /* "pad": the script's game controller (below) */
    int pad_axis;     /* 1 for an axis, 0 for a button */
    int pad_index;    /* SDL's */
    int pad_value;    /* the joystick's axis, -32768 to 32767, or 0 or 1 for a button */
    int window_w;     /* "window": the window's new size, or 0 */
    int window_h;
    int key;          /* "key": SDL's scancode of the key pressed, or 0 */
    char *set;        /* "set": "KEY=VALUE", a setting changed as during play, or NULL */
    int steer;        /* "steer": 1 on, 2 off (below) */
    int touch;        /* "touch": 1 a finger down or moved, 2 lifted, 0 none */
    int touch_id;     /* the finger */
    float touch_x, touch_y; /* where, as fractions of the window, or */
    char *touch_name; /* the middle of the touch control of that name (touch.h) */
    int lose;         /* "context lose": the GL context lost and made again */
    int mouse;        /* "mouse": 1 the pointer moved to mouse_x, mouse_y, 0 none */
    float mouse_x, mouse_y; /* as fractions of the window */
} ScriptLine;

static ScriptLine script[SCRIPT_MAX];
static int script_count;
static int script_next;

static int develop_press_args(const char *list);

unsigned int alphaville_develop_pressed(void)
{
    Uint32 now = develop_ms();
    unsigned int held = 0;
    int i;

    for (; script_next < script_count && script[script_next].at <= now; script_next++)
    {
        if (script[script_next].every)
        {
            press_count = 0;
            develop_press_args(script[script_next].every);
            press_since = script[script_next].at;
        }
    }
    for (i = 0; i < script_count && script[i].at <= now; i++)
    {
        if (script[i].bit && now - script[i].at < PRESS_HOLD_MS)
            held |= script[i].bit;
    }
    for (i = 0; i < press_count; i++)
    {
        Uint32 t = now - press_since;

        if (t >= press[i].period && t % press[i].period < PRESS_HOLD_MS)
            held |= press[i].bit;
    }
    return held;
}

/* --- The script's game controller ---------------------------------------

   A script's "pad" lines move a game controller of its own, which SDL
   makes (a virtual one: every button and axis of SDL's game controller)
   and the input takes in the place of any other (src/platform/input.c): what a
   player's controller does goes through controls.cfg as it would. */

static int script_pad;         /* the script has "pad" lines */
static int script_pad_next;    /* the next one to apply */
static SDL_Joystick *pad_joystick;

/* A script's "touch" lines: the finger as a touch screen tells it, at the
   time a "pad" line's is (develop_pad): the event pushed at the read the
   line's time falls before, and seen by the game from the next frame's
   events on. */
static void develop_touch_lines(double now)
{
    static int next;
    SDL_Window *window = SDL_GL_GetCurrentWindow();
    SDL_Event e;

    for (; next < script_count && script[next].at <= now; next++)
    {
        static unsigned int down; /* the fingers down, by their numbers' bits */
        const ScriptLine *l = &script[next];
        const unsigned int bit = 1u << (l->touch_id & 31);
        float x = l->touch_x, y = l->touch_y;

        if (!l->touch)
            continue;

        if (l->touch_name && !alphaville_touch_place(l->touch_name, &x, &y))
        {
            alphaville_error("--script: no touch control is called \"%s\"", l->touch_name);
            continue;
        }
        SDL_zero(e);
        e.type = l->touch == 2 ? SDL_FINGERUP : down & bit ? SDL_FINGERMOTION : SDL_FINGERDOWN;
        e.tfinger.touchId = ALPHAVILLE_TOUCH_SCRIPT;
        e.tfinger.fingerId = l->touch_id;
        e.tfinger.x = x;
        e.tfinger.y = y;
        e.tfinger.pressure = l->touch == 2 ? 0.0f : 1.0f;
        e.tfinger.windowID = window ? SDL_GetWindowID(window) : 0;
        if (l->touch == 2)
            down &= ~bit;
        else
            down |= bit;
        SDL_PushEvent(&e);
    }
}

/* A script's "steer on" and "steer off" lines: from one to the other the
   script's left stick turns the player's aircraft toward its target
   (src/game/develop/dat00/flt_main.c, alphaville_develop_steer), read
   from the game's state at each of the game's steps, in eighths of the
   stick's travel, and the script's B fires a missile when the HUD is
   locked on (one each STEER_FIRE ms at most); each change printed as a
   script's pad line at its time (alphaville: steer: SECONDS pad leftx
   VALUE). With the console's logic
   only: its state at the game's steps is the game's. The printed lines,
   put in a script in the place of the steer lines, fly the same flight
   with any logic (tests/scripts/hits-*.txt, tools/steer.py). */
static int steer_on, steer_held;
static double steer_stick[2], steer_fired = -1;
#define STEER_FIRE 1500
#define STEER_HOLD 200
int alphaville_develop_steer(double stick[2], double at[3], int *target);
int alphaville_hud_locked(void); /* replace/dat00/hud_targets.c, through release.c */

#if SDL_VERSION_ATLEAST(2, 24, 0)
static int develop_steer(double now)
{
    static int said;
    double stick[2] = { 0, 0 }, at[3];
    int target = -1, k, set = 0;

    if (step_parts)
    {
        if (!said++)
            alphaville_error("--script: \"steer\" lines fly with the console's logic only");
        return 0;
    }
    alphaville_develop_steer(stick, at, &target);
    for (k = 0; k < 2; k++)
    {
        double v = floor(stick[k] * 8 + 0.5) / 8;

        if (v == steer_stick[k])
            continue;
        steer_stick[k] = v;
        SDL_JoystickSetVirtualAxis(pad_joystick, k ? SDL_CONTROLLER_AXIS_LEFTY : SDL_CONTROLLER_AXIS_LEFTX,
                                   (Sint16)(v * 32767));
        printf("alphaville: steer: %.3f pad %s %g\n", floor(now) / 1000, k ? "lefty" : "leftx", v);
        set = 1;
    }
    /* a missile when locked on, held a fifth of a second, one each
       STEER_FIRE ms at most */
    if (steer_fired >= 0 && now - steer_fired >= STEER_HOLD && steer_held)
    {
        SDL_JoystickSetVirtualButton(pad_joystick, SDL_CONTROLLER_BUTTON_B, 0);
        printf("alphaville: steer: %.3f pad b 0\n", floor(now) / 1000);
        steer_held = 0;
        set = 1;
    }
    if (alphaville_hud_locked() > 0 && (steer_fired < 0 || now - steer_fired >= STEER_FIRE))
    {
        SDL_JoystickSetVirtualButton(pad_joystick, SDL_CONTROLLER_BUTTON_B, 1);
        printf("alphaville: steer: %.3f pad b 1\n", floor(now) / 1000);
        steer_fired = now;
        steer_held = 1;
        set = 1;
    }
    if (set && (alphaville_develop_log & ALPHAVILLE_LOG_AIM))
        printf("alphaville: steer: target %d at %.0f %.0f %.0f\n", target, at[0], at[1], at[2]);
    return set;
}
#endif

int alphaville_develop_pad(void)
{
#if SDL_VERSION_ATLEAST(2, 24, 0)
    /* A line is set on the controller by the first read at or after its
       time and seen by the game from the next frame's events on: by the
       read of the game step after. With logic steps shorter than the
       game's the same game step later, to the logic step: a line's time
       may lie between two game steps, and the logic step that holds the
       time a game step after it sees it. */
    double now = develop_ms();
    int set = 0;

    if (pad_steps && step_parts)
    {
        if (pad_steps_due)
        {
            pad_steps_ms = pad_steps_next;
            pad_steps_next = develop_ms();
        }
        pad_steps_due = 0;
        now = pad_steps_ms;
    }
    else if (step_parts)
        now = develop_step_ms() - STEP_MS;

    develop_touch_lines(now);
    if (!script_pad || !SDL_WasInit(SDL_INIT_GAMECONTROLLER))
        return -1;
    if (!pad_joystick)
    {
        SDL_VirtualJoystickDesc desc;
        int index;

        SDL_zero(desc);
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        desc.naxes = SDL_CONTROLLER_AXIS_MAX;
        desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
        desc.name = "Alphaville script";
        index = SDL_JoystickAttachVirtualEx(&desc);
        pad_joystick = index < 0 ? NULL : SDL_JoystickOpen(index);
        if (!pad_joystick)
        {
            alphaville_error("--script: no game controller of its own: %s", SDL_GetError());
            script_pad = 0;
            return -1;
        }
        /* the triggers at rest */
        SDL_JoystickSetVirtualAxis(pad_joystick, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
        SDL_JoystickSetVirtualAxis(pad_joystick, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);
    }
    for (; script_pad_next < script_count && script[script_pad_next].at <= now; script_pad_next++)
    {
        const ScriptLine *l = &script[script_pad_next];

        if (l->steer)
        {
            steer_on = l->steer == 1;
            if (!steer_on)
            {
                steer_stick[0] = steer_stick[1] = 0;
                SDL_JoystickSetVirtualAxis(pad_joystick, SDL_CONTROLLER_AXIS_LEFTX, 0);
                SDL_JoystickSetVirtualAxis(pad_joystick, SDL_CONTROLLER_AXIS_LEFTY, 0);
                printf("alphaville: steer: %.3f pad leftx 0\nalphaville: steer: %.3f pad lefty 0\n", floor(now) / 1000,
                       floor(now) / 1000);
                if (steer_held)
                {
                    SDL_JoystickSetVirtualButton(pad_joystick, SDL_CONTROLLER_BUTTON_B, 0);
                    printf("alphaville: steer: %.3f pad b 0\n", floor(now) / 1000);
                    steer_held = 0;
                }
                set = 1;
            }
        }
        if (!l->pad)
            continue;
        /* SDL holds a guide button's release back until it has been down
           a quarter of a second of its own clock (its
           SDL_MINIMUM_GUIDE_BUTTON_DELAY_MS) and drops a press while it
           waits: --fast's game seconds can be shorter, so the script's
           release waits for that clock */
        if (!l->pad_axis && l->pad_index == SDL_CONTROLLER_BUTTON_GUIDE)
        {
            static Uint32 guide_down;
            Uint32 held = SDL_GetTicks() - guide_down;

            if (l->pad_value)
                guide_down = SDL_GetTicks();
            else if (held < 260)
                SDL_Delay(260 - held);
        }
        if (l->pad_axis)
            SDL_JoystickSetVirtualAxis(pad_joystick, l->pad_index, (Sint16)l->pad_value);
        else
            SDL_JoystickSetVirtualButton(pad_joystick, l->pad_index, (Uint8)l->pad_value);
        set = 1;
    }
    if (steer_on)
        set |= develop_steer(now);
    if (set && step_parts)
        SDL_JoystickUpdate();
    return (int)SDL_JoystickInstanceID(pad_joystick);
#else
    return -1;
#endif
}

#if SDL_VERSION_ATLEAST(2, 24, 0)
/* "NAME VALUE" of a "pad" line: SDL's name of a button (a, b, x, y, back,
   start, leftstick, leftshoulder, dpup...) and 1 or 0, held or not; or of
   a stick's axis (leftx, lefty, rightx, righty) and -1 to 1, up and left
   negative, or a trigger's (lefttrigger, righttrigger) and 0 to 1, at rest
   to pulled. Kept until another line changes it. SDL gives a trigger of
   the script's controller from the whole range of its joystick's axis,
   -32768 at rest. */
static int develop_pad_line(ScriptLine *l, const char *name, const char *value)
{
    char *end;
    double v = strtod(value, &end);

    if (end == value || *end)
        return 0;
    l->pad = 1;
    l->pad_index = SDL_GameControllerGetButtonFromString(name);
    if (l->pad_index != SDL_CONTROLLER_BUTTON_INVALID)
    {
        l->pad_value = v != 0;
        return v == 0 || v == 1;
    }
    l->pad_axis = 1;
    l->pad_index = SDL_GameControllerGetAxisFromString(name);
    if (l->pad_index == SDL_CONTROLLER_AXIS_TRIGGERLEFT ||
        l->pad_index == SDL_CONTROLLER_AXIS_TRIGGERRIGHT)
    {
        l->pad_value = (int)(v * 65535) - 32768;
        return v >= 0 && v <= 1;
    }
    l->pad_value = (int)(v * 32767);
    return l->pad_index != SDL_CONTROLLER_AXIS_INVALID && v >= -1 && v <= 1;
}
#endif

/* "BUTTON:SECONDS,...", or "off" for none. */
static int develop_press_args(const char *list)
{
    char item[64];
    const char *p = list;

    if (strcmp(list, "off") == 0)
        return 1;
    while (*p)
    {
        const char *comma = strchr(p, ',');
        size_t n = comma ? (size_t)(comma - p) : strlen(p);
        char name[32];
        double seconds;

        if (n >= sizeof item || press_count == PRESS_MAX)
            return 0;
        memcpy(item, p, n);
        item[n] = 0;
        develop_timed(item, name, sizeof name, &seconds, 3);
        if (seconds < 0.25)
            return 0;
        press[press_count].bit = alphaville_input_bit(name);
        press[press_count].period = (Uint32)(seconds * 1000);
        if (!press[press_count].bit)
            return 0;
        press_count++;
        p = comma ? comma + 1 : p + n;
    }
    return press_count > 0;
}

/* A script's lines: "SECONDS BUTTON" presses the button once, so many
   seconds after the start; "SECONDS every BUTTON:S,..." (or "every off")
   puts those in the place of --press from then on; "SECONDS pad NAME
   VALUE" sets a button or an axis of the script's game controller (above);
   "SECONDS touch FINGER X Y" puts a finger (a number) on the screen at X, Y
   (fractions of the window's width and height from its top left), or moves
   it there, "SECONDS touch FINGER CONTROL" to the middle of a touch control
   (touch.h: cross, start, menu...), and "SECONDS touch FINGER up" lifts it;
   "SECONDS context lose" deletes the GL context and makes another, every
   GPU object made again in it.
   # starts a comment; the times go up. */
static int develop_script_args(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[256];
    int number = 0;
    Uint32 last = 0;

    if (!f)
    {
        alphaville_error("--script: cannot read %s", path);
        return 0;
    }
    while (fgets(line, sizeof line, f))
    {
        char *hash = strchr(line, '#');
        char word[64], list[160], value[64];
        double seconds;
        int words;
        ScriptLine *l = &script[script_count];

        number++;
        if (hash)
            *hash = 0;
        words = sscanf(line, "%lf %63s %159s %63s", &seconds, word, list, value);
        if (words <= 0)
            continue;
        if (script_count == SCRIPT_MAX || words < 2 || seconds < 0 || (Uint32)(seconds * 1000) < last)
            goto bad;
        l->at = last = (Uint32)(seconds * 1000);
        if (strcmp(word, "touch") == 0)
        {
            char where[64], y[64], extra[2];
            int n = sscanf(line, "%*f %*s %d %63s %63s %1s", &l->touch_id, where, y, extra);
            char *end;

            if (n == 2 && strcmp(where, "up") == 0)
                l->touch = 2;
            else if (n == 2)
            {
                l->touch = 1;
                l->touch_name = (char *)malloc(strlen(where) + 1);
                strcpy(l->touch_name, where);
            }
            else if (n == 3)
            {
                l->touch = 1;
                l->touch_x = strtof(where, &end);
                if (*end)
                    goto bad;
                l->touch_y = strtof(y, &end);
                if (*end || l->touch_x < 0 || l->touch_x > 1 || l->touch_y < 0 || l->touch_y > 1)
                    goto bad;
            }
            else
                goto bad;
        }
        else if (strcmp(word, "mouse") == 0)
        {
            char *end;

            if (words != 4)
                goto bad;
            l->mouse = 1;
            l->mouse_x = strtof(list, &end);
            if (*end)
                goto bad;
            l->mouse_y = strtof(value, &end);
            if (*end || l->mouse_x < 0 || l->mouse_x > 1 || l->mouse_y < 0 || l->mouse_y > 1)
                goto bad;
        }
        else if (strcmp(word, "context") == 0)
        {
            if (words != 3 || strcmp(list, "lose") != 0)
                goto bad;
            l->lose = 1;
        }
        else if (strcmp(word, "pad") == 0)
        {
#if SDL_VERSION_ATLEAST(2, 24, 0)
            if (words != 4 || !develop_pad_line(l, list, value))
                goto bad;
            script_pad = 1;
            /* SDL drops a controller's input while no window of the
               program has the focus, and a --fast run hides its window. */
            SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
#else
            alphaville_error("--script: %s, line %d: a \"pad\" line needs SDL 2.24 or later",
                    path, number);
            fclose(f);
            return 0;
#endif
        }
        else if (strcmp(word, "steer") == 0)
        {
            if (words != 3 || (strcmp(list, "on") != 0 && strcmp(list, "off") != 0))
                goto bad;
            l->steer = strcmp(list, "on") == 0 ? 1 : 2;
            script_pad = 1;
            SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        }
        else if (strcmp(word, "window") == 0)
        {
            char x;

            if (words != 3 || sscanf(list, "%d%c%d", &l->window_w, &x, &l->window_h) != 3 ||
                x != 'x' || l->window_w <= 0 || l->window_h <= 0)
                goto bad;
        }
        else if (strcmp(word, "set") == 0)
        {
            const AlphavilleSettingInfo *info = words == 4 ? alphaville_settings_find(list) : NULL;
            int i;

            for (i = 0; info && i < ALPHAVILLE_SETTING_VALUES && info->values[i]; i++)
                if (strcmp(info->values[i], value) == 0)
                    break;
            if (!info || i == ALPHAVILLE_SETTING_VALUES || !info->values[i])
                goto bad;
            l->set = (char *)malloc(strlen(list) + strlen(value) + 2);
            sprintf(l->set, "%s=%s", list, value);
        }
        else if (strcmp(word, "key") == 0)
        {
            /* the rest of the line: SDL's name, which may have a space
               ("AC Back", Android's back button) */
            char name[64];
            int at = 0;
            size_t n;

            sscanf(line, "%*f %*s %n", &at);
            SDL_strlcpy(name, line + at, sizeof name);
            n = strlen(name);
            while (n && (name[n - 1] == ' ' || name[n - 1] == '\t' || name[n - 1] == '\r' || name[n - 1] == '\n'))
                name[--n] = 0;
            if (words < 3 || (l->key = SDL_GetScancodeFromName(name)) == SDL_SCANCODE_UNKNOWN)
                goto bad;
        }
        else if (strcmp(word, "every") == 0)
        {
            if (words > 3)
                goto bad;
            int saved = press_count;
            int ok;

            /* Read here to be checked, then as --press left them. */
            if (words < 3)
                goto bad;
            memcpy(press_saved, press, sizeof press);
            press_count = 0;
            ok = develop_press_args(list);
            memcpy(press, press_saved, sizeof press);
            press_count = saved;
            if (!ok)
                goto bad;
            l->every = (char *)malloc(strlen(list) + 1);
            strcpy(l->every, list);
        }
        else if (words != 2 || !(l->bit = alphaville_input_bit(word)))
            goto bad;
        script_count++;
    }
    fclose(f);
    return 1;

bad:
    alphaville_error("--script: %s, line %d: not \"SECONDS BUTTON\", "
            "\"SECONDS every BUTTON:SECONDS,...\", \"SECONDS pad NAME VALUE\", "
            "\"SECONDS window WxH\", \"SECONDS key NAME\", \"SECONDS set KEY VALUE\" or "
            "\"SECONDS touch FINGER X Y|CONTROL|up\" or \"SECONDS context lose\", in order",
            path, number);
    fclose(f);
    return 0;
}

/* --- What a frame costs ------------------------------------------------ */

/* --frame-times FROM:SECONDS: each frame drawn in that span of the game's
   time, its wall time (from the frame before to it: with --fast, what the
   host takes for a frame, the CPU's and the GPU's work overlapping), the
   main thread's CPU time and the GPU's (PsyX_FrameTimes_Gpu), summed up
   at the span's end. */
#define FRAME_TIMES_MAX 20000
static double frame_times_from, frame_times_for;
static double *frame_wall, *frame_cpu, *frame_gpu;
static int frame_wall_n, frame_cpu_n, frame_gpu_n, frame_times_done;

/* And the frame's parts (PsyX_FrameCost_Last), in milliseconds of the main
   thread's wall time: the game's drawing (flt_draw and the demo's, which
   build the ordering tables and the meshes; alphaville_frame_cost_game),
   PsyCross's parsing of the tables into vertices, the far ground's copies
   made, the vertices uploaded, the draw calls, VRAM's texture uploaded,
   pictures read back, and the frame shown (the swap); and its counts. */
enum
{
    COST_GAME, COST_PARSE, COST_FARMS, COST_UPLOAD, COST_DRAW, COST_VRAM, COST_READBACK, COST_SWAP, COST_PARTS
};
static const char *const cost_part_names[COST_PARTS] = {
    "game", "parse", "far", "upload", "draw", "vram", "readback", "swap"
};
enum
{
    COST_DRAWS, COST_VERTICES, COST_TABLES, COST_STATES, COST_UNIFORMS, COST_UPLOADS, COST_WRITES,
    COST_READBACKS, COST_FAR, COST_COUNTS
};
static const char *const cost_count_names[COST_COUNTS] = {
    "draws", "vertices", "tables", "states", "uniforms", "uploads", "writes", "readbacks", "farcopies"
};
static double *frame_parts[COST_PARTS], *frame_counts[COST_COUNTS];
static int frame_parts_n;

static void develop_cost_counts(const PsyX_FrameCost *c, double *n)
{
    n[COST_DRAWS] = c->draws;
    n[COST_VERTICES] = c->vertices;
    n[COST_TABLES] = c->tables;
    n[COST_STATES] = c->states;
    n[COST_UNIFORMS] = c->uniforms;
    n[COST_UPLOADS] = c->vramUploads;
    n[COST_WRITES] = c->vramWrites;
    n[COST_READBACKS] = c->readbacks;
    n[COST_FAR] = c->farCopies;
}

/* --log cost: each frame drawn in the flight, the replay and the demo, its
   counts (tests/frame_cost.py) */
static void develop_cost_log(const PsyX_FrameCost *c)
{
    static unsigned int logged;
    double n[COST_COUNTS];
    int i;

    /* the flight's frames, its replay's and the demo's: those that count */
    if (!(alphaville_develop_log & ALPHAVILLE_LOG_COST) || alphaville_flight_frames == logged)
        return;
    logged = alphaville_flight_frames;
    develop_cost_counts(c, n);
    printf("alphaville: cost: frame %u", alphaville_flight_frames);
    for (i = 0; i < COST_COUNTS; i++)
        printf(" %s %.0f", cost_count_names[i], n[i]);
    printf("\n");
}

static int develop_compare(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;

    return x < y ? -1 : x > y;
}

/* "name: median M, 90% P, mean A ms" of n times (sorted) */
static void develop_times_line(const char *name, double *t, int n)
{
    double sum = 0;
    int i;

    if (!n)
    {
        printf(" %s none;", name);
        return;
    }
    qsort(t, (size_t)n, sizeof *t, develop_compare);
    for (i = 0; i < n; i++)
        sum += t[i];
    printf(" %s median %.2f 90%% %.2f mean %.2f;", name, t[n / 2], t[n * 9 / 10], sum / n);
}

static void develop_frame_times(void)
{
    static Uint64 wall_before;
    static double cpu_before;
    Uint64 wall_now;
    double cpu_now, gpu;
    int in_span;

    PsyX_FrameCost cost;

    PsyX_FrameCost_Last(&cost);
    develop_cost_log(&cost);
    if (frame_times_for <= 0 || frame_times_done)
        return;
    if (!wall_before)
        PsyX_FrameTimes_Enable(1);
    wall_now = SDL_GetPerformanceCounter();
    cpu_now = PsyX_ThreadSeconds();
    in_span = develop_ms() >= frame_times_from * 1000;
    if (in_span && wall_before && frame_wall_n < FRAME_TIMES_MAX)
    {
        double n[COST_COUNTS];
        int i;

        frame_wall[frame_wall_n++] = (double)(wall_now - wall_before) * 1000 / SDL_GetPerformanceFrequency();
        frame_cpu[frame_cpu_n++] = (cpu_now - cpu_before) * 1000;
        frame_parts[COST_GAME][frame_parts_n] = alphaville_frame_cost_game_last();
        frame_parts[COST_PARSE][frame_parts_n] = cost.parseMs;
        frame_parts[COST_FARMS][frame_parts_n] = cost.farMs;
        frame_parts[COST_UPLOAD][frame_parts_n] = cost.uploadMs;
        frame_parts[COST_DRAW][frame_parts_n] = cost.drawMs;
        frame_parts[COST_VRAM][frame_parts_n] = cost.vramMs;
        frame_parts[COST_READBACK][frame_parts_n] = cost.readbackMs;
        frame_parts[COST_SWAP][frame_parts_n] = cost.swapMs;
        develop_cost_counts(&cost, n);
        for (i = 0; i < COST_COUNTS; i++)
            frame_counts[i][frame_parts_n] = n[i];
        frame_parts_n++;
    }
    wall_before = wall_now;
    cpu_before = cpu_now;
    /* the GPU's times come a few frames late: those of frames before the
       span are dropped until the span starts */
    while (PsyX_FrameTimes_Gpu(&gpu))
    {
        if (in_span && frame_gpu_n < FRAME_TIMES_MAX)
            frame_gpu[frame_gpu_n++] = gpu;
    }
    if (develop_ms() < (frame_times_from + frame_times_for) * 1000)
        return;
    frame_times_done = 1;
    {
        int w = 0, h = 0;
        SDL_Window *window = SDL_GL_GetCurrentWindow();

        if (window)
            SDL_GL_GetDrawableSize(window, &w, &h);
        printf("alphaville: develop: frame times at %dx%d, %d frames:", w, h, frame_wall_n);
    }
    develop_times_line("frame", frame_wall, frame_wall_n);
    develop_times_line("cpu", frame_cpu, frame_cpu_n);
    develop_times_line("gpu", frame_gpu, frame_gpu_n);
    printf("\n");
    {
        int i;

        printf("alphaville: develop: frame parts:");
        for (i = 0; i < COST_PARTS; i++)
            develop_times_line(cost_part_names[i], frame_parts[i], frame_parts_n);
        printf("\n");
        printf("alphaville: develop: frame counts:");
        for (i = 0; i < COST_COUNTS; i++)
        {
            double *t = frame_counts[i];

            if (!frame_parts_n)
                continue;
            qsort(t, (size_t)frame_parts_n, sizeof *t, develop_compare);
            printf(" %s median %.0f max %.0f;", cost_count_names[i], t[frame_parts_n / 2], t[frame_parts_n - 1]);
        }
        printf("\n");
    }
}

/* --- Pictures of the frames -------------------------------------------- */

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
static char shots_dir[1024];
static double shots_every = 1;
static Uint32 shots_next;
static Uint32 shots_from; /* DIR:SECONDS:FROM */
static int shots_count;
#endif

/* A script's "window" lines: the window resized as a player resizes it,
   the renderer told as by the window system. Its "key" lines: the key
   pressed and let go, as the window system tells it; its "mouse" lines, the
   menu's pointer moved to a place given as fractions of the window
   (alphaville_overlay_pointer), there from then on; its "touch" lines, a finger as a touch screen tells it. */
static void develop_window_lines(void)
{
    static int next;
    Uint32 now = develop_ms();

    for (; next < script_count && script[next].at <= now; next++)
    {
        SDL_Window *window = SDL_GL_GetCurrentWindow();
        SDL_Event e;

        if (script[next].set)
        {
            char key[64];
            const char *eq = strchr(script[next].set, '=');

            SDL_strlcpy(key, script[next].set, (size_t)(eq - script[next].set) + 1 < sizeof key
                                                   ? (size_t)(eq - script[next].set) + 1
                                                   : sizeof key);
            alphaville_setting_change(key, eq + 1);
            continue;
        }
        if (script[next].touch)
            continue; /* develop_touch_lines */
        if (script[next].lose)
        {
            /* the GL context deleted and another made, as a device that
               loses it does: every object made again (PsyX_LoseContext) */
            if (!PsyX_LoseContext())
                alphaville_error("--script: the GL context could not be lost and made again");
            continue;
        }
        if (script[next].mouse)
        {
            int w = 0, h = 0;

            if (!window)
                continue;
            SDL_GetWindowSize(window, &w, &h);
            alphaville_overlay_pointer(script[next].mouse_x * (float)w, script[next].mouse_y * (float)h);
            continue;
        }
        if (script[next].key)
        {
            SDL_zero(e);
            e.type = SDL_KEYDOWN;
            e.key.state = SDL_PRESSED;
            e.key.keysym.scancode = (SDL_Scancode)script[next].key;
            e.key.keysym.sym = SDL_GetKeyFromScancode(e.key.keysym.scancode);
            e.key.windowID = window ? SDL_GetWindowID(window) : 0;
            SDL_PushEvent(&e);
            e.type = SDL_KEYUP;
            e.key.state = SDL_RELEASED;
            SDL_PushEvent(&e);
            continue;
        }
        if (!script[next].window_w || !window)
            continue;
        SDL_SetWindowSize(window, script[next].window_w, script[next].window_h);
        SDL_zero(e);
        e.type = SDL_WINDOWEVENT;
        e.window.event = SDL_WINDOWEVENT_RESIZED;
        e.window.windowID = SDL_GetWindowID(window);
        e.window.data1 = script[next].window_w;
        e.window.data2 = script[next].window_h;
        SDL_PushEvent(&e);
    }
}

/* --log settings: for each frame drawn (counted from the first), the
   settings in effect as it was drawn, and what they changed in it: the
   meshes drawn, the polygons' vertices placed between the console's pixels
   and the polygons in perspective (of all), the samples of a pixel of the
   screen's render target, the ground's far faces with their whole picture,
   the cells and map objects given to fade by the pixel,
   the view's size, the HUD's corners at the window's and its lines' width,
   the 2D primitives whose textures were drawn sharp (PsyX_Sharp2DCount),
   the drawing environment's background fills (PsyX_EnvFillCount), the
   player's aircraft from its whole model, the sound's resampling
   (PsyX_SPU_GetResample: 0 the console's, 1 linear, 2 sinc); what
   drawdistance=far drew past the console's distances (the ground's cells,
   their and the map objects' faces, the map's objects, the models, the
   effects); the flight's frames, its updates and its logic steps so
   far; and the 2D primitives drawn filtered: the pictures
   (PsyX_PictureFilterCount), the text (PsyX_TextFilterCount) and the
   movies' quads (PsyX_RGBAFilterCount); the game's models of the
   player's aircraft drawn, and the player's own model drawn for them
   (docs/models.md), its triangles, those textured and those lit per
   pixel. */
static void develop_settings_frame(void)
{
    static unsigned int frame, meshes0, exact0, total0, persp0, ptotal0, whole0, fogged0, sharp0, fills0;
    static unsigned int cells0, faces0, objects0, models0, effects0, pictures0, text0, movie0;
    static unsigned int player0, replaced0, triangles0, textured0, pixel0;
    unsigned int meshes, polygons, dropped, exact, total, persp, ptotal, sharp, fills;
    int width, height, anchored, i;
    float line;

    if (!(alphaville_develop_log & ALPHAVILLE_LOG_SETTINGS))
        return;
    PsyX_Mesh_Counts(&meshes, &polygons, &dropped);
    PsyX_Subpixel_Counts(&exact, &total);
    PsyX_Subpixel_PerspectiveCounts(&persp, &ptotal);
    sharp = PsyX_Sharp2DCount();
    fills = PsyX_EnvFillCount();
    alphaville_view_drawn(&width, &height, &anchored, &line);
    printf("alphaville: settings: frame %u at %.3f s:", frame++, develop_ms() / 1000.0);
    for (i = 0; i < alphaville_settings_count(); i++)
    {
        const AlphavilleSettingInfo *info = alphaville_settings_info(i);

        printf(" %s=%s", info->key, alphaville_setting_applied(info));
    }
    printf("; meshes %u subpixel %u of %u perspective %u of %u samples %d whole %u fogged %u view %dx%d "
           "anchored %d line %.2f sharp %u fills %u aircraft whole %d trace %d resample %d "
           "past cells %u faces %u objects %u models %u effects %u; frames %u updates %u logic %u; "
           "pictures %u text %u movie %u; player %u replaced %u triangles %u textured %u pixel %u\n",
           meshes - meshes0, exact - exact0, total - total0, persp - persp0, ptotal - ptotal0,
           PsyX_GetScreenSamples(), alphaville_ground_whole - whole0, alphaville_shading_fogged - fogged0,
           width, height, anchored, line, sharp - sharp0, fills - fills0,
           alphaville_aircraft_whole, alphaville_trace_kept(), PsyX_SPU_GetResample(),
           alphaville_distance_cells - cells0,
           alphaville_distance_faces - faces0, alphaville_distance_objects - objects0,
           alphaville_distance_models - models0, alphaville_distance_effects - effects0,
           alphaville_flight_frames,
           alphaville_flight_updates, alphaville_logic_steps, PsyX_PictureFilterCount() - pictures0,
           PsyX_TextFilterCount() - text0, PsyX_RGBAFilterCount() - movie0, alphaville_model_player - player0,
           alphaville_model_replaced - replaced0, alphaville_model_replaced_triangles - triangles0,
           alphaville_model_replaced_textured - textured0, alphaville_model_replaced_pixel - pixel0);
    player0 = alphaville_model_player;
    replaced0 = alphaville_model_replaced;
    triangles0 = alphaville_model_replaced_triangles;
    textured0 = alphaville_model_replaced_textured;
    pixel0 = alphaville_model_replaced_pixel;
    pictures0 = PsyX_PictureFilterCount();
    text0 = PsyX_TextFilterCount();
    movie0 = PsyX_RGBAFilterCount();
    meshes0 = meshes;
    exact0 = exact;
    total0 = total;
    persp0 = persp;
    ptotal0 = ptotal;
    whole0 = alphaville_ground_whole;
    fogged0 = alphaville_shading_fogged;
    sharp0 = sharp;
    fills0 = fills;
    cells0 = alphaville_distance_cells;
    faces0 = alphaville_distance_faces;
    objects0 = alphaville_distance_objects;
    models0 = alphaville_distance_models;
    effects0 = alphaville_distance_effects;
}

void alphaville_develop_frame(void)
{
    develop_settings_frame();
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
    develop_window_lines();
    develop_frame_times();
#endif
    alphaville_develop_shot();
}

void alphaville_develop_shot(void)
{
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
    SDL_Window *window = SDL_GL_GetCurrentWindow();
    SDL_Surface *shot;
    unsigned char *pixels;
    char path[1100];
    Uint32 now;
    int w, h, y;

    if (!shots_dir[0] || !window)
        return;
    now = develop_ms();
    if (now < shots_from)
        return;
    /* every 0 seconds: every frame drawn, those between the game's too */
    if (shots_every > 0 && now < shots_next)
        return;
    shots_next = now + (Uint32)(shots_every * 1000);

    /* The window's buffer the frame was drawn in: what a test needs, not a
       promise of the GL's (its back buffer after the swap). */
    SDL_GL_GetDrawableSize(window, &w, &h);
    pixels = (unsigned char *)malloc((size_t)w * h * 4);
    shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ABGR8888);
    if (pixels && shot)
    {
        /* PsyCross keeps the framebuffer it bound, not asking the GL: it is
           bound again after */
        GLint bound = 0;

        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)bound);
        /* The GL's rows from the bottom up. */
        for (y = 0; y < h; y++)
            memcpy((unsigned char *)shot->pixels + (size_t)y * shot->pitch,
                   pixels + (size_t)(h - 1 - y) * w * 4, (size_t)w * 4);
        snprintf(path, sizeof path, "%s/%05d-%07u.bmp", shots_dir, shots_count++, (unsigned)now);
        if (SDL_SaveBMP(shot, path) != 0)
            alphaville_error("develop: cannot write %s", path);
    }
    SDL_FreeSurface(shot);
    free(pixels);
#endif
}

/* --- The options -------------------------------------------------------- */

int alphaville_develop_args(int argc, char **argv)
{
    const char *value;
    long mission = 0;

#ifndef __EMSCRIPTEN__
    /* --fast: the game's time no longer follows the clock (PsyCross's
       virtual time), hidden and silent, as fast as the host runs it. */
    {
        int i;

        for (i = 1; i < argc; i++)
        {
            if (strcmp(argv[i], "--fast") == 0)
                PsyX_SetVirtualTime(1);
        }
    }
#endif

    value = develop_option(argc, argv, "mission");
    if (value)
        mission = strtol(value, NULL, 10);
    if (mission && !develop_is_mission(mission))
    {
        alphaville_error("--mission takes 1 to 33, not 14, 18 or 20");
        return 0;
    }
    alphaville_develop_mission = (int)mission;

    {
        int i;

        for (i = 1; i < argc; i++)
        {
            if (strcmp(argv[i], "--fly") == 0)
                alphaville_develop_fly = 1;
            if (strcmp(argv[i], "--title") == 0)
                alphaville_develop_title = 1;
            if (strcmp(argv[i], "--save-title") == 0)
                alphaville_develop_save_title = 1;
            if (strcmp(argv[i], "--unlock") == 0)
                alphaville_develop_unlock = 1;
            if (strcmp(argv[i], "--trace-menus") == 0)
                motion_menus = 1;
            if (strcmp(argv[i], "--trace-own") == 0)
                alphaville_develop_trace_own = 1;
        }
#ifdef __EMSCRIPTEN__
        {
            char buf[8];

            if (develop_web_option("fly", buf, sizeof buf))
                alphaville_develop_fly = 1;
        }
#endif
    }
    if (alphaville_develop_fly && !mission)
    {
        alphaville_error("--fly goes with --mission N");
        return 0;
    }

    value = develop_option(argc, argv, "finish");
    if (value)
    {
        char how[16];

        develop_timed(value, how, sizeof how, &finish_after, 5);
        if (strcmp(how, "won") != 0 && strcmp(how, "lost") != 0)
        {
            alphaville_error("--finish takes won or lost, then :SECONDS if wanted");
            return 0;
        }
        finish_how = strcmp(how, "won") == 0 ? ALPHAVILLE_FINISH_WON : ALPHAVILLE_FINISH_LOST;
    }

    value = develop_option(argc, argv, "press");
    if (value && !develop_press_args(value))
    {
        alphaville_error("--press takes BUTTON:SECONDS, comma-separated (at most %d), "
                "with the buttons named as in controls.cfg and a quarter second or more",
                PRESS_MAX);
        return 0;
    }

    value = develop_option(argc, argv, "script");
    if (value && !develop_script_args(value))
        return 0;

    value = develop_option(argc, argv, "log");
    if (value)
    {
        char copy[64];
        char *name;

        SDL_strlcpy(copy, value, sizeof copy);
        for (name = strtok(copy, ","); name; name = strtok(NULL, ","))
        {
            if (strcmp(name, "state") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_STATE;
            else if (strcmp(name, "camera") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_CAMERA;
            else if (strcmp(name, "drawn") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_DRAWN;
            else if (strcmp(name, "speed") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_SPEED;
            else if (strcmp(name, "clock") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_CLOCK;
            else if (strcmp(name, "events") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_EVENTS;
            else if (strcmp(name, "player") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_PLAYER;
            else if (strcmp(name, "placed") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_PLACED;
            else if (strcmp(name, "others") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_OTHERS;
            else if (strcmp(name, "replay") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_REPLAY;
            else if (strcmp(name, "aim") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_AIM;
            else if (strcmp(name, "settings") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_SETTINGS;
            else if (strcmp(name, "display") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_DISPLAY;
            else if (strcmp(name, "cost") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_COST;
            else if (strcmp(name, "hud") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_HUD;
            else if (strcmp(name, "target") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_TARGET;
            else if (strcmp(name, "filters") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_FILTERS;
            else if (strcmp(name, "trace") == 0)
                alphaville_develop_log |= ALPHAVILLE_LOG_TRACE;
            else
            {
                alphaville_error("--log takes state, camera, speed, drawn, clock, events, player, placed, "
                                 "others, replay, aim, settings, display, cost, hud, target, filters and trace, comma-separated");
                return 0;
            }
        }
    }

    value = develop_option(argc, argv, "logic-dt");
    if (value && strncmp(value, "display:", 8) == 0)
    {
        if (!frame_times_parse(value))
        {
            alphaville_error("--logic-dt display: takes the display's rate (20 to 1000 a second; several, "
                             "comma-separated, for a change every 10 seconds), then :jitter, :vrr, :free, "
                             ":slow, :stall or :FILE, a file of frame times in ms");
            return 0;
        }
    }
    else if (value)
    {
        char *end;
        long num = strtol(value, &end, 10), den = 1;

        if (end != value && *end == '/')
        {
            const char *d = end + 1;

            den = strtol(d, &end, 10);
            if (end == d)
                den = 0;
        }
        if (end == value || *end || num < 1 || den < 1 || num > 4 * den || den > 32 * num)
        {
            alphaville_error("--logic-dt takes the logic step's length in the game's steps, "
                             "N or N/D, from 1/32 to 4, or display:...");
            return 0;
        }
        alphaville_develop_dt_num = (int)num;
        alphaville_develop_dt_den = (int)den;
    }

    value = develop_option(argc, argv, "draws");
    if (value)
    {
        char *end;

        alphaville_develop_draws = (int)strtol(value, &end, 10);
        if (end == value || *end || alphaville_develop_draws < 1 || alphaville_develop_draws > 16)
        {
            alphaville_error("--draws takes the frames drawn for each of the game's, 1 to 16");
            return 0;
        }
    }

    {
        int i;

        for (i = 1; i < argc; i++)
        {
            if (strcmp(argv[i], "--pad-steps") == 0)
                pad_steps = 1;
            if (strcmp(argv[i], "--models-polygons") == 0)
                alphaville_develop_models_polygons = 1;
            if (strcmp(argv[i], "--effects-polygons") == 0)
                alphaville_develop_effects_polygons = 1;
            if (strcmp(argv[i], "--expert") == 0)
                alphaville_develop_expert = 1;
            if (strcmp(argv[i], "--camera-game") == 0)
                alphaville_develop_camera_game = 1;
        }
    }

    value = develop_option(argc, argv, "trace-every");
    if (value)
    {
        char *end;

        alphaville_develop_trace_every = (int)strtol(value, &end, 10);
        if (end == value || *end || alphaville_develop_trace_every < 1)
        {
            alphaville_error("--trace-every takes the game steps between two traces of the actors, 1 or more");
            return 0;
        }
    }
    value = develop_option(argc, argv, "trace-dump");
    if (value)
        alphaville_develop_trace_dump = atoi(value);
    value = develop_option(argc, argv, "movie");
    if (value && !movie_load(value))
        return 0;

    value = develop_option(argc, argv, "trace-draw");
    if (value)
    {
        char *end;

        trace_at = strtod(value, &end);
        if (*end == ':')
            trace_updates = (int)strtol(end + 1, &end, 10);
        if (end == value || *end || trace_at <= 0 || trace_updates <= 0)
        {
            alphaville_error("--trace-draw takes the seconds from which to trace, and :UPDATES");
            return 0;
        }
    }

    value = develop_option(argc, argv, "trace-fine");
    if (value)
    {
        fine_file = fopen(value, "w");
        if (!fine_file)
        {
            alphaville_error("--trace-fine: could not write %s", value);
            return 0;
        }
        alphaville_develop_fine_traced = 1;
    }

    value = develop_option(argc, argv, "trace-motion");
    if (value)
    {
        static char path[1024];
        char *colon, *first;

        snprintf(path, sizeof path, "%s", value);
        /* the last two colons, each before a number: a path on Windows has
           its own after the drive's letter (C:/...) */
        colon = strrchr(path, ':');
        first = colon && colon > path ? colon - 1 : NULL;
        while (first && first > path && *first != ':')
            first--;
        if (first && first > path && *first == ':' && develop_digits(first + 1) && develop_digits(colon + 1))
        {
            *first = 0;
            motion_from = atoi(first + 1);
            motion_count = atoi(colon + 1);
            if (motion_count <= 0 || motion_from < 0)
            {
                alphaville_error("--trace-motion takes a file, and :FROM:COUNT frames drawn");
                return 0;
            }
        }
        if (!PsyX_Trace_Stream(path))
        {
            alphaville_error("--trace-motion: could not write %s", path);
            return 0;
        }
        /* until the flight's frames traced */
        PsyX_Trace_Pause(1);
        motion_on = 1;
    }

    value = develop_option(argc, argv, "menus-rate");
    if (value)
    {
        char *end;

        alphaville_menus_rate = (int)strtol(value, &end, 10);
        if (end == value || *end || alphaville_menus_rate < 60 || alphaville_menus_rate > 480)
        {
            alphaville_error("--menus-rate takes the display's frames a second, 60 to 480");
            return 0;
        }
    }

    value = develop_option(argc, argv, "frame-times");
    if (value)
    {
        char from[32];

        develop_timed(value, from, sizeof from, &frame_times_for, 5);
        frame_times_from = strtod(from, NULL);
        frame_wall = (double *)malloc(FRAME_TIMES_MAX * sizeof *frame_wall);
        frame_cpu = (double *)malloc(FRAME_TIMES_MAX * sizeof *frame_cpu);
        frame_gpu = (double *)malloc(FRAME_TIMES_MAX * sizeof *frame_gpu);
        {
            int i;

            for (i = 0; i < COST_PARTS; i++)
                if (!(frame_parts[i] = (double *)malloc(FRAME_TIMES_MAX * sizeof(double))))
                    frame_wall = NULL;
            for (i = 0; i < COST_COUNTS; i++)
                if (!(frame_counts[i] = (double *)malloc(FRAME_TIMES_MAX * sizeof(double))))
                    frame_wall = NULL;
        }
        if (alphaville_frame_report_on())
        {
            alphaville_error("--frame-times and --frame-report time the same frames: give one");
            return 0;
        }
        if (frame_times_from < 0 || frame_times_for <= 0 || !frame_wall || !frame_cpu || !frame_gpu)
        {
            alphaville_error("--frame-times takes the game's seconds from which to time the frames, "
                             "and :SECONDS");
            return 0;
        }
    }

    value = develop_option(argc, argv, "audio-out");
    if (value)
    {
        audio_file = fopen(value, "wb");
        if (!audio_file)
        {
            alphaville_error("--audio-out: could not write %s", value);
            return 0;
        }
        audio_header();
        PsyX_SPU_SetTap(audio_tap, NULL);
    }

    value = develop_option(argc, argv, "quit");
    if (value)
    {
        char *end;

        quit_after = strtod(value, &end);
        if (end == value || *end || quit_after <= 0)
        {
            alphaville_error("--quit takes the seconds after which to quit");
            return 0;
        }
    }

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
    value = develop_option(argc, argv, "window");
    if (value)
    {
        int w = 0, h = 0;

        if (sscanf(value, "%dx%d", &w, &h) != 2 || w < 64 || h < 48 || w > 16384 || h > 16384)
        {
            alphaville_error("--window takes WIDTHxHEIGHT, as 1280x960");
            return 0;
        }
        alphaville_develop_window_w = w;
        alphaville_develop_window_h = h;
    }

    value = develop_option(argc, argv, "gpudump");
    if (value)
        develop_timed(value, gpudump_path, sizeof gpudump_path, &gpudump_at, 0.001);

    value = develop_option(argc, argv, "shots");
    if (value)
    {
        char spec[1100];
        double from = 0;

        /* DIR:SECONDS:FROM: the frames from FROM seconds on */
        develop_timed(value, spec, sizeof spec, &from, -1);
        if (from >= 0 && strchr(spec, ':') && develop_timed_number(strrchr(spec, ':') + 1))
            shots_from = (Uint32)(from * 1000);
        else
            SDL_strlcpy(spec, value, sizeof spec);
        develop_timed(spec, shots_dir, sizeof shots_dir, &shots_every, 1);
    }
#endif

    /* A test reads the messages as they come: a line at a time. MSVC's C
       library has no buffering by lines (_IOLBF is by blocks there) and
       takes a size of 0 with it for an invalid parameter, which ends the
       program at once (0xc0000409, before anything is written): there,
       none, each printf one write. */
#ifdef _WIN32
    setvbuf(stdout, NULL, _IONBF, 0);
#else
    setvbuf(stdout, NULL, _IOLBF, 0);
#endif
    return 1;
}
