/* A development build's options (develop.h). */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE /* ucontext's registers */
#endif
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#if defined(__APPLE__) || (defined(__linux__) && !defined(__ANDROID__))
#define DEVELOP_BACKTRACE
#include <execinfo.h>
#include <signal.h>
#ifdef __linux__
#include <ucontext.h>
#endif
#include <unistd.h>
#endif

#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
#include "PsyX/common/glad.h"
#endif

#include "develop.h"
#include "../input.h"

int alphaville_develop_mission;
int alphaville_develop_fly;
int alphaville_develop_window_w, alphaville_develop_window_h;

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

/* The game's time since the start, in ms: its vblanks, sixty a second. The
   same as the clock's in a normal run, and the time a --fast run has played
   (the clock's is then much shorter). */
static Uint32 develop_ms(void)
{
    return (Uint32)((Uint64)PsyX_GetVBlanks() * 1000 / 60);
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

        if (end != colon + 1 && !*end && s > 0)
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

void alphaville_develop_flies(int n)
{
    printf("alphaville: develop: %.1f s: mission %d flies\n", develop_ms() / 1000.0, n);
}

static int map_box_columns, map_box_rows;

void alphaville_develop_map_box(int columns, int rows)
{
    if (columns > map_box_columns)
        map_box_columns = columns;
    if (rows > map_box_rows)
        map_box_rows = rows;
}

/* --- Finishing a flight ------------------------------------------------ */

static int finish_how;          /* --finish: won or lost, or 0 */
static double finish_after = 5; /* its seconds */
static int finish_key;          /* F7 or F8, until the flight takes it */
static Uint32 finish_flown;     /* ms flown in this flight, pauses aside */
static Uint32 finish_last;      /* the time of the last frame flown */

static void develop_keys(int key, char down)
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
    Uint32 now = develop_ms();
    int how = 0;

    if (flying <= 0)
    {
        /* A key pressed before the player flies, in a pause or after, is
           dropped; the time flown starts again outside the flight. */
        finish_key = 0;
        finish_last = 0;
        if (flying < 0)
            finish_flown = 0;
        return 0;
    }
    if (finish_last)
        finish_flown += now - finish_last;
    finish_last = now;

    if (finish_key)
        how = finish_key;
    else if (finish_how && finish_flown >= finish_after * 1000)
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
    if (PsyX_GPUDump_Begin(gpudump_path, GPUDUMP_VBLANKS, "SLUS-00404"))
        printf("alphaville: develop: %.1f s: GPU dump to %s\n", develop_ms() / 1000.0, gpudump_path);
    else
        fprintf(stderr, "alphaville: cannot write %s\n", gpudump_path);
    gpudump_path[0] = 0;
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
        printf("alphaville: develop: the map's ground at most %d of 32 cells across, %d of 23 rows\n",
               map_box_columns, map_box_rows);
        printf("alphaville: develop: %.1f s: quit\n", develop_ms() / 1000.0);
        PsyX_GPUDump_End();
        fflush(stdout);
        exit(0);
    }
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
    unsigned int bit; /* a button pressed once, or 0 for "every" */
    char *every;      /* the new list of buttons pressed every so often */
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
   puts those in the place of --press from then on. # starts a comment;
   the times go up. */
static int develop_script_args(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[256];
    int number = 0;
    Uint32 last = 0;

    if (!f)
    {
        fprintf(stderr, "alphaville: --script: cannot read %s\n", path);
        return 0;
    }
    while (fgets(line, sizeof line, f))
    {
        char *hash = strchr(line, '#');
        char word[64], list[160];
        double seconds;
        int words;
        ScriptLine *l = &script[script_count];

        number++;
        if (hash)
            *hash = 0;
        words = sscanf(line, "%lf %63s %159s", &seconds, word, list);
        if (words <= 0)
            continue;
        if (script_count == SCRIPT_MAX || words < 2 || seconds < 0 || (Uint32)(seconds * 1000) < last)
            goto bad;
        l->at = last = (Uint32)(seconds * 1000);
        if (strcmp(word, "every") == 0)
        {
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
    fprintf(stderr, "alphaville: --script: %s, line %d: not \"SECONDS BUTTON\" or "
            "\"SECONDS every BUTTON:SECONDS,...\", in order\n", path, number);
    fclose(f);
    return 0;
}

/* --- Pictures of the frames -------------------------------------------- */

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
static char shots_dir[1024];
static double shots_every = 1;
static Uint32 shots_next;
static int shots_count;
#endif

void alphaville_develop_frame(void)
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
    if (now < shots_next)
        return;
    shots_next = now + (Uint32)(shots_every * 1000);

    /* The window's buffer the frame was drawn in: what a test needs, not a
       promise of the GL's (its back buffer after the swap). */
    SDL_GL_GetDrawableSize(window, &w, &h);
    pixels = (unsigned char *)malloc((size_t)w * h * 4);
    shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ABGR8888);
    if (pixels && shot)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        /* The GL's rows from the bottom up. */
        for (y = 0; y < h; y++)
            memcpy((unsigned char *)shot->pixels + (size_t)y * shot->pitch,
                   pixels + (size_t)(h - 1 - y) * w * 4, (size_t)w * 4);
        snprintf(path, sizeof path, "%s/%05d-%07u.bmp", shots_dir, shots_count++, (unsigned)now);
        if (SDL_SaveBMP(shot, path) != 0)
            fprintf(stderr, "alphaville: develop: cannot write %s\n", path);
    }
    SDL_FreeSurface(shot);
    free(pixels);
#endif
}

/* --- A crash ------------------------------------------------------------ */

#ifdef DEVELOP_BACKTRACE
/* Says where the game crashed, on the standard error: the address it
   reached for, where it was (the stack leaves out a function that keeps no
   frame), and the stack; then crashes as it would have. */
static void develop_crashed(int sig, siginfo_t *info, void *context)
{
    void *frames[64];
    char text[128];
    int n;
    void *pc = NULL;

#if defined(__APPLE__) && defined(__aarch64__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext->__ss.__pc;
#elif defined(__APPLE__) && defined(__x86_64__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext->__ss.__rip;
#elif defined(__linux__) && defined(__x86_64__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext.gregs[REG_RIP];
#elif defined(__linux__) && defined(__i386__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext.gregs[REG_EIP];
#endif
    (void)context;
    n = snprintf(text, sizeof text, "alphaville: develop: crashed (signal %d) at %p, reaching %p; the stack:\n",
                 sig, pc, info ? info->si_addr : NULL);
    write(2, text, (size_t)n);
    if (pc)
        backtrace_symbols_fd(&pc, 1, 2);
    n = backtrace(frames, 64);
    backtrace_symbols_fd(frames, n, 2);
    signal(sig, SIG_DFL);
    raise(sig);
}
#endif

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
        fprintf(stderr, "alphaville: --mission takes 1 to 33, not 14, 18 or 20\n");
        return 0;
    }
    alphaville_develop_mission = (int)mission;

    {
        int i;

        for (i = 1; i < argc; i++)
        {
            if (strcmp(argv[i], "--fly") == 0)
                alphaville_develop_fly = 1;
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
        fprintf(stderr, "alphaville: --fly goes with --mission N\n");
        return 0;
    }

    value = develop_option(argc, argv, "finish");
    if (value)
    {
        char how[16];

        develop_timed(value, how, sizeof how, &finish_after, 5);
        if (strcmp(how, "won") != 0 && strcmp(how, "lost") != 0)
        {
            fprintf(stderr, "alphaville: --finish takes won or lost, then :SECONDS if wanted\n");
            return 0;
        }
        finish_how = strcmp(how, "won") == 0 ? ALPHAVILLE_FINISH_WON : ALPHAVILLE_FINISH_LOST;
    }

    value = develop_option(argc, argv, "press");
    if (value && !develop_press_args(value))
    {
        fprintf(stderr, "alphaville: --press takes BUTTON:SECONDS, comma-separated (at most %d), "
                "with the buttons named as in controls.cfg and a quarter second or more\n",
                PRESS_MAX);
        return 0;
    }

    value = develop_option(argc, argv, "script");
    if (value && !develop_script_args(value))
        return 0;

    value = develop_option(argc, argv, "quit");
    if (value)
    {
        char *end;

        quit_after = strtod(value, &end);
        if (end == value || *end || quit_after <= 0)
        {
            fprintf(stderr, "alphaville: --quit takes the seconds after which to quit\n");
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
            fprintf(stderr, "alphaville: --window takes WIDTHxHEIGHT, as 1280x960\n");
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
        develop_timed(value, shots_dir, sizeof shots_dir, &shots_every, 1);
#endif

    /* A test reads the messages as they come. */
    setvbuf(stdout, NULL, _IOLBF, 0);
#ifdef DEVELOP_BACKTRACE
    {
        struct sigaction action;
        static const int signals[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
        size_t i;

        memset(&action, 0, sizeof action);
        action.sa_sigaction = develop_crashed;
        action.sa_flags = SA_SIGINFO;
        for (i = 0; i < sizeof signals / sizeof signals[0]; i++)
            sigaction(signals[i], &action, NULL);
    }
#endif

    /* F7 and F8, in the flight. */
    g_dbg_gameDebugKeys = develop_keys;
    return 1;
}
