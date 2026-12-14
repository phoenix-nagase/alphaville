/* What the port does once a frame (frame.h). */
#define ALPHAVILLE_FRAME_C

#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"
#include <SDL.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef ALPHAVILLE_SOUND_LOG
#include <stdio.h>

#include "PsyX/PsyX_audio.h"

/* A test's ears (the build option ALPHAVILLE_SOUND_LOG): once a second, the
   levels of what the sound put out since the last line: peak and RMS (of
   32767) of the voices and of the CD input, and the voices sounding. */
static void sound_log(int vblanks)
{
    static int last;
    PsyX_SPUStats stats;

    if (vblanks / alphaville_release_vblanks() == last)
        return;
    last = vblanks / alphaville_release_vblanks();

    PsyX_SPU_GetStats(&stats);
    printf("sound %d: frames %d voices %d peak %d rms %d cd peak %d rms %d queued %d ms\n",
           last, stats.frames, stats.voicesOn, stats.voicePeak, stats.voiceRms,
           stats.cdPeak, stats.cdRms, PsyX_SPU_CDAudioQueued());
}
#endif

#include "clock.h"
#include "extras.h"
#include "frame.h"
#include "frame_report.h"
#include "release.h"
#include "view.h"
#include "../platform/settings.h"
#include <stdio.h>
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

/* The game builds its packets and environments by the console's sizes and
   offsets, inside structures of its own (docs/architecture.md,
   "Primitives"): the SDK's types must have the console's layout. PsyCross's
   header checks the primitives. */
_Static_assert(sizeof(OT_TAG) == 4, "an ordering table entry is one word");
_Static_assert(sizeof(DR_ENV) == 0x40, "DR_ENV as the console's");
_Static_assert(sizeof(DRAWENV) == 0x5C, "DRAWENV as the console's");
_Static_assert(sizeof(DISPENV) == 0x14, "DISPENV as the console's");

/* --- The flight at the display's rate ------------------------------------ */

static int vsync_waits = 1; /* whether the game's VSync waits */
static int paced;

void alphaville_frame_paced(int on)
{
    paced = on;
    vsync_waits = !on;
    /* The window's swap waits for the display (PsyX_BeginScene, at the
       next frame's start). */
    g_cfg_swapInterval = on;
}

void alphaville_frame_unwaited(int on)
{
    vsync_waits = !on && !paced;
}

/* The time owed to the game, in seconds: what passed since the last
   update, less the updates' 30ths (25ths for PAL). An update is due when
   it reaches one. */
#define UPDATE_TIME (1.0 / alphaville_release_steps())
static double owed;
static double since; /* from the update's frame to the one to draw */
static Uint64 last;

static int frame_between_every(int first, int *share, double update_time);

int alphaville_frame_between(int first, int *share)
{
    return frame_between_every(first, share, UPDATE_TIME);
}

static int frame_between_every(int first, int *share, double update_time)
{
    Uint64 now = SDL_GetPerformanceCounter();
    double passed = last ? (double)(now - last) / SDL_GetPerformanceFrequency() : 0;
    double refresh = 0;
    SDL_DisplayMode mode;
    SDL_Window *window = SDL_GL_GetCurrentWindow();

    last = now;
    /* A frame of the display's, close enough, counts as exactly one: the
       swap's wait for it comes back a little early or late, which would
       otherwise add up into a frame more or less now and then. */
    if (window && SDL_GetWindowDisplayMode(window, &mode) == 0 && mode.refresh_rate > 0)
    {
        refresh = 1.0 / mode.refresh_rate;
        if (passed > refresh * 0.9 && passed < refresh * 1.1)
            passed = refresh;
    }
    /* A wait longer than a few updates (the flight's start, the window
       moved): the clock starts again. */
    if (passed > 4 * update_time)
        passed = update_time;
    owed += passed;
    since = first ? passed : since + passed;
    if (first)
    {
        owed -= update_time;
        /* Behind by more than an update (frames slower than the
           game's): the next update comes at once, and the rest is let go,
           the game slower, as the console's. */
        if (owed > update_time)
            owed = update_time;
    }
    if (owed >= update_time - 1e-6)
        return 0;
    /* Frames that took no time (the swap did not wait: vertical sync off,
       the window hidden) are held to 250 a second. */
    if (passed < 0.002)
        SDL_Delay(2);
    *share = since >= update_time ? 4095 : (int)(since / update_time * 4096);
    return 1;
}

unsigned int alphaville_frame_kinds[ALPHAVILLE_FRAME_KINDS];

int alphaville_frame_step(int *num, int *den)
{
    static Uint64 before;
    Uint64 now;
    double passed, freq = (double)SDL_GetPerformanceFrequency();
    int rate = 60, kind;
    SDL_DisplayMode mode;
    SDL_Window *window = SDL_GL_GetCurrentWindow();

#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_frame_time(&passed, &rate))
    {
        kind = alphaville_clock_frame(passed, rate, num, den);
        alphaville_frame_kinds[kind]++;
        alphaville_develop_display(passed, rate, kind, *num, *den);
        return kind;
    }
#endif
    now = SDL_GetPerformanceCounter();
    passed = before ? (double)(now - before) / freq : 0;
    /* Frames that took no time (the swap did not wait) are held to 500 a
       second, the wait counted in the step. */
    if (before && passed < 0.002)
    {
        SDL_Delay(2);
        now = SDL_GetPerformanceCounter();
        passed = (double)(now - before) / freq;
    }
    before = now;
    if (window && SDL_GetWindowDisplayMode(window, &mode) == 0 && mode.refresh_rate > 0)
        rate = mode.refresh_rate;
    kind = alphaville_clock_frame(passed, rate, num, den);
    alphaville_frame_kinds[kind]++;
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_display(passed, rate, kind, *num, *den);
#endif
    return kind;
}

/* --- The menus at the display's rate -------------------------------------- */

/* The menus update 60 times a second (VSync(0); 50 for PAL). With framerate=display each
   of their frames is drawn again by PsyCross between the last two (the
   PsyX_Between_* calls, docs/refresh-rate.md), at the time of each frame the
   display shows: the update's own frame at the display's next frame, then
   as many as the display shows before the next update. */
#define MENUS_RATE alphaville_release_vblanks()
#define MENUS_UPDATE_TIME (1.0 / MENUS_RATE)
#define MENUS_BETWEEN_MOST 16

static int menus_on;
static int menus_next, menus_share;   /* the display's: a frame between due, its share */
static unsigned int menus_update;     /* a display of its own (--fast): the updates, */
static long long menus_j, menus_j_end; /* and its frames between of this one */
int alphaville_menus_rate = 120;
unsigned int alphaville_menus_updates, alphaville_menus_frames, alphaville_menus_between,
    alphaville_menus_waited, alphaville_menus_screens;

void alphaville_frame_menus(int on)
{
    if (on == menus_on)
        return;
    menus_on = on;
    menus_next = 0;
    PsyX_Between_Record(on);
    if (!PsyX_IsVirtualTime() && !on)
        alphaville_frame_paced(0);
}

int alphaville_frame_menus_on(void)
{
    return menus_on;
}

/* A display of a given rate under virtual time (--fast): its frame j is at
   j / rate seconds, the menus' update k at k / 60 (50 for PAL), and the frame shows the
   last two updates' frames at its share of the way between them. */
static int menus_counted_share(long long j, unsigned int k)
{
    const long long rate = alphaville_menus_rate;

    return (int)((j * MENUS_RATE - (long long)k * rate) * 4096 / rate);
}

/* That display's first frame at or after the menus' update k. */
static long long menus_first_frame(unsigned int k)
{
    const long long rate = alphaville_menus_rate;

    return ((long long)k * rate + MENUS_RATE - 1) / MENUS_RATE;
}

static void menus_label(char *label, size_t size, int between, int share)
{
    snprintf(label, size, "menu %u %s share %d", alphaville_menus_frames, between ? "between" : "update", share);
}

/* Before the update's frame is shown (ResetGraph, PutDispEnv): its share. */
static void menus_shown(void)
{
    char label[64];
    int share = 0;

    if (PsyX_IsVirtualTime())
        share = menus_counted_share(menus_first_frame(menus_update), menus_update);
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_motion_menus(alphaville_menus_frames);
#endif
    menus_label(label, sizeof label, 0, share);
    PsyX_Between_Shown(share, label);
}

/* After it was shown: the frames between until the next is due, by the
   display's clock. */
static void menus_after_shown(void)
{
    if (PsyX_IsVirtualTime())
    {
        menus_j = menus_first_frame(menus_update) + 1;
        menus_j_end = menus_first_frame(menus_update + 1);
    }
    alphaville_menus_updates++;
    alphaville_menus_frames++;
    menus_update++;
    if (!PsyX_IsVirtualTime())
        menus_next = frame_between_every(1, &menus_share, MENUS_UPDATE_TIME);
}

/* In the game's wait for the next update (VSync): the frames between. 0 if
   none could be drawn, for the wait to be the console's. */
static int menus_between(void)
{
    char label[64];
    int i, failed = 0;

    if (PsyX_IsVirtualTime())
    {
        for (; menus_j < menus_j_end; menus_j++)
        {
            const int share = menus_counted_share(menus_j, menus_update - 1);

#ifdef ALPHAVILLE_DEVELOPMENT
            alphaville_develop_motion_menus(alphaville_menus_frames);
#endif
            menus_label(label, sizeof label, 1, share);
            if (!PsyX_Between_Draw(share, label))
                return 1; /* the time passes all the same */
#ifdef ALPHAVILLE_DEVELOPMENT
            alphaville_develop_shot();
#endif
            alphaville_menus_frames++;
            alphaville_menus_between++;
        }
        return 1;
    }
    for (i = 0; menus_next && i < MENUS_BETWEEN_MOST; i++)
    {
#ifdef ALPHAVILLE_DEVELOPMENT
        alphaville_develop_motion_menus(alphaville_menus_frames);
#endif
        menus_label(label, sizeof label, 1, menus_share);
        if (!PsyX_Between_Draw(menus_share, label))
        {
            failed = 1;
            break;
        }
#ifdef ALPHAVILLE_DEVELOPMENT
        alphaville_develop_shot();
#endif
        alphaville_menus_frames++;
        alphaville_menus_between++;
        menus_next = frame_between_every(0, &menus_share, MENUS_UPDATE_TIME);
    }
    menus_next = 0;
    return !failed;
}

/* A scene ends (PutDispEnv, ResetGraph): the menus' drawn again by PsyCross
   at its share, if still in the menus. */
static void menus_scene_end(void (*end)(void))
{
    static int menus_screen = -1;
    unsigned int before[PSYX_BETWEEN_COUNTS], after[PSYX_BETWEEN_COUNTS];
    int screen;

    if (menus_on && !alphaville_view_menus_now())
        alphaville_frame_menus(0);
    if (!menus_on)
    {
        menus_screen = -1;
        PsyX_Between_Counts(before);
        end();
        PsyX_Between_Counts(after);
        /* The console's frames in the menus: counted, and in the motion
           trace as the display's are, to be compared. */
        if (alphaville_view_in_menus() && after[PSYX_BETWEEN_ENDED] != before[PSYX_BETWEEN_ENDED])
        {
            alphaville_menus_updates++;
            alphaville_menus_frames++;
#ifdef ALPHAVILLE_DEVELOPMENT
            {
                char label[64];

                alphaville_develop_motion_menus(alphaville_menus_frames);
                menus_label(label, sizeof label, 0, 0);
                PsyX_Trace_Scene(label);
            }
#endif
        }
        return;
    }
    /* A change of screen (the title's to the opening's, a briefing's to
       the hangar's): the scene is drawn as it is, with no frames between
       it and the last. */
    screen = alphaville_view_screen();
    if (screen != menus_screen)
    {
        PsyX_Between_Cut();
        alphaville_menus_screens++;
    }
    menus_screen = screen;
    PsyX_Between_Counts(before);
    menus_shown();
    end();
    PsyX_Between_Counts(after);
    if (after[PSYX_BETWEEN_ENDED] != before[PSYX_BETWEEN_ENDED])
        menus_after_shown();
}

static void frame_reset_end(void)
{
    ResetGraph(1);
}

int alphaville_ResetGraph(int mode)
{
    /* The title's and the menus' frames are shown here (ResetGraph(1)
       before PutDispEnv), what was drawn being cancelled. */
    if (mode == 1)
    {
        menus_scene_end(frame_reset_end);
        return 0;
    }
    return ResetGraph(mode);
}

int alphaville_VSync(int mode)
{
    int count;

    /* The menus at the display's rate: the frames between in the wait,
       which the clock keeps, the game's wait not waiting; as the console's
       when none can be drawn. */
    if (menus_on && mode >= 0 && !PsyX_IsVirtualTime())
    {
        /* (the flight's last frame may have ended its pacing since) */
        alphaville_frame_paced(1);
        if (menus_between())
            count = VSync(-1);
        else
        {
            alphaville_menus_waited++;
            count = VSync(mode);
        }
    }
    else
    {
        if (menus_on && mode >= 0)
            menus_between();
        count = mode >= 0 && !vsync_waits ? VSync(-1) : VSync(mode);
    }

#ifdef ALPHAVILLE_SOUND_LOG
    sound_log(VSync(-1));
#endif

    /* A negative mode only reads the counter, and the game does so in
       loops. */
    if (mode >= 0)
    {
        PsyX_UpdateInput();
#ifdef ALPHAVILLE_DEVELOPMENT
        alphaville_develop_vsync();
#endif
    }
    return count;
}

#ifdef __EMSCRIPTEN__
/* The web: the page shows a frame, and takes the player's input, only when
   the program gives the browser its turn. The game's VSync does when it
   waits (PsyCross's wait for the vertical blank sleeps); a paced frame
   (framerate=display, logic=display) does not wait there, and the window's
   swap does not wait for the display in a browser, so the flight ran its
   frames back to back without a turn: the page showed few of them and
   answered no input for seconds. A paced frame shown waits for the
   browser's next frame (requestAnimationFrame), which is the display's:
   the frames come at its rate, as vertical sync gives them elsewhere. */
EM_ASYNC_JS(void, frame_web_shown, (void), {
    await new Promise(resolve => requestAnimationFrame(() => resolve()));
});
#endif

DISPENV *alphaville_PutDispEnv(DISPENV *env)
{
    /* What was drawn since the last frame goes to the window, and to the
       part of PsyCross's video memory that was being displayed. */
    DISPENV *shown;

    menus_scene_end(PsyX_EndScene);
    /* The settings menu, drawn over it, has seen whether the title is at
       its top menu, where the Extras start (extras.h). */
    alphaville_extras_frame();
#ifdef __EMSCRIPTEN__
    if (paced)
        frame_web_shown();
#endif
    alphaville_frame_report_frame();
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_frame();
#endif
    /* Between two frames: the settings changed during play that take
       effect so (src/platform/settings.h). */
    alphaville_settings_frame();
    /* framerate and logic wait for a step of the flight's; in the title's
       and the briefings' screens they take effect here, at once. */
    if (alphaville_view_in_menus())
        alphaville_settings_step();
    shown = PutDispEnv(env);
    /* Whether the next frame is wide, for its culling and its drawing. */
    alphaville_view_frame();
    return shown;
}
