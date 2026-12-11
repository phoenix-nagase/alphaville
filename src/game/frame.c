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

    if (vblanks / 60 == last)
        return;
    last = vblanks / 60;

    PsyX_SPU_GetStats(&stats);
    printf("sound %d: frames %d voices %d peak %d rms %d cd peak %d rms %d queued %d ms\n",
           last, stats.frames, stats.voicesOn, stats.voicePeak, stats.voiceRms,
           stats.cdPeak, stats.cdRms, PsyX_SPU_CDAudioQueued());
}
#endif

#include "clock.h"
#include "extras.h"
#include "frame.h"
#include "view.h"
#include "../platform/settings.h"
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
   update, less the updates' 30ths. An update is due when it reaches one. */
#define UPDATE_TIME (1.0 / 30)
static double owed;
static double since; /* from the update's frame to the one to draw */
static Uint64 last;

int alphaville_frame_between(int first, int *share)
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
    if (passed > 4 * UPDATE_TIME)
        passed = UPDATE_TIME;
    owed += passed;
    since = first ? passed : since + passed;
    if (first)
    {
        owed -= UPDATE_TIME;
        /* Behind by more than an update (frames slower than 30 a
           second): the next update comes at once, and the rest is let go,
           the game slower, as the console's. */
        if (owed > UPDATE_TIME)
            owed = UPDATE_TIME;
    }
    if (owed >= UPDATE_TIME - 1e-6)
        return 0;
    /* Frames that took no time (the swap did not wait: vertical sync off,
       the window hidden) are held to 250 a second. */
    if (passed < 0.002)
        SDL_Delay(2);
    *share = since >= UPDATE_TIME ? 4095 : (int)(since / UPDATE_TIME * 4096);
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

int alphaville_VSync(int mode)
{
    int count = mode >= 0 && !vsync_waits ? VSync(-1) : VSync(mode);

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

    PsyX_EndScene();
    /* The settings menu, drawn over it, has seen whether the title is at
       its top menu, where the Extras start (extras.h). */
    alphaville_extras_frame();
#ifdef __EMSCRIPTEN__
    if (paced)
        frame_web_shown();
#endif
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_frame();
#endif
    /* Between two frames: the settings changed during play that take
       effect so (src/platform/settings.h). */
    alphaville_settings_frame();
    shown = PutDispEnv(env);
    /* Whether the next frame is wide, for its culling and its drawing. */
    alphaville_view_frame();
    return shown;
}
