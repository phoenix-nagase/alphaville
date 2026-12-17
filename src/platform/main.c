/* Alphaville: has the game register what is its own (game.h), opens the
   player's disc image (disc.c), starts PsyCross's window, reads the
   settings and the controls (settings.c, input.c), starts the overlay
   (overlay.cpp), then runs the game.

   --disc IMAGE names the disc image (a .cue, .bin, .iso or .chd), which is
   then remembered; on the web the player chooses it in the page.

   --frames N opens the window and clears it for N frames instead, without
   the game or a disc: the smoke test CI runs.

   --version prints the version, --help the options, the game's own with
   them (alphaville_game_options). */

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"

#include "disc.h"
#include "game.h"
#include "log.h"
#include "input.h"
#include "prefs.h"
#include "settings.h"
#include "alphaville_version.h"
#include "trace.h"
#include "overlay.h"
#ifdef __ANDROID__
#include "android.h"

/* Android: the game is a library, started by the loader (android_loader.c)
   in SDL's thread by this name, in a process of its own each time
   (docs/android.md). */
#define main alphaville_main
__attribute__((visibility("default"))) int alphaville_main(int argc, char **argv);
#endif

/* The keys the game does not read as the controller's: F9 (trace=on,
   trace.c), then the game's (in a development build, F7 and F8). The
   settings' keys and the menu's are the overlay's (overlay.cpp), which sees
   them first. */
static void keys(int key, char down)
{
    alphaville_trace_key(key, down);
    alphaville_game_key(key, down);
}

/* --help: the platform's options, the game's, then --version and --help. */
static void usage(void)
{
    const AlphavilleDiscInfo *disc = alphaville_disc_expected();

    printf("Alphaville %s, a native port of %s that\n"
           "plays from your own disc image.\n",
           ALPHAVILLE_VERSION, disc->title);
    fputs("\n"
          "  alphaville [--disc IMAGE]\n"
          "\n"
          "  --disc IMAGE   the disc image (.cue, .bin, .iso or .chd), remembered\n"
          "                 for the next runs; a single argument without -- is\n"
          "                 taken as one too (an image dropped on the program)\n"
          "  --frames N     open the window for N frames, without the game\n",
          stdout);
    fputs(alphaville_game_options(), stdout);
    fputs("  --version      print the version\n"
          "  --help         print this\n",
          stdout);
}

/* The window's title, with the version. PsyCross names its window after
   the name it is given, which therefore stays the bare name. */
static void set_window_title(void)
{
    SDL_Window *window = SDL_GL_GetCurrentWindow();

    if (window)
        SDL_SetWindowTitle(window, "Alphaville " ALPHAVILLE_VERSION);
}

/* A Windows build is a window, without a console (CMakeLists.txt): its
   messages go to the console it was started from, if there is one. Those
   of a stream it was given, a pipe or a file (a test's, or `> file`), stay
   there: a program that reads them, as tests/run.cmake does, would
   otherwise read nothing. */
#ifdef _WIN32
/* As <windows.h> declares them, whose RECT would clash with the SDK's. */
__declspec(dllimport) int __stdcall AttachConsole(unsigned long process);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long which);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *file);
#define ATTACH_PARENT_PROCESS ((unsigned long)-1)
#define STD_OUTPUT_HANDLE ((unsigned long)-11)
#define STD_ERROR_HANDLE ((unsigned long)-12)
#define FILE_TYPE_DISK 1
#define FILE_TYPE_PIPE 3

static int given_stream(unsigned long which)
{
    unsigned long type = GetFileType(GetStdHandle(which));

    return type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE;
}
#endif

static void attach_console(void)
{
#ifdef _WIN32
    int out = !given_stream(STD_OUTPUT_HANDLE), err = !given_stream(STD_ERROR_HANDLE);

    if ((out || err) && AttachConsole(ATTACH_PARENT_PROCESS))
    {
        if (out)
            freopen("CONOUT$", "w", stdout);
        if (err)
            freopen("CONOUT$", "w", stderr);
    }
#endif
}

#define OT_LEN 8

/* The window test: clears the window each frame for the given number. */
static void clear_frames(long frames)
{
    DRAWENV draw;
    DISPENV disp;
    /* An entry is an OT_TAG: one word, the console's tag
       (docs/architecture.md, "Primitives"). */
    OT_TAG ot[OT_LEN];

    /* The table is all that is drawn: its tags' addresses are found from
       it (PsyCross's nextPrim). */
    PsyX_SetPrimBase(ot);

    ResetGraph(0);
    SetVideoMode(MODE_NTSC);
    SetDefDrawEnv(&draw, 0, 0, 320, 240);
    SetDefDispEnv(&disp, 0, 0, 320, 240);
    draw.isbg = 1;
    setRGB0(&draw, 16, 24, 48);
    PutDrawEnv(&draw);
    PutDispEnv(&disp);
    SetDispMask(1);

    /* PsyCross polls the window's events while drawing and exits when it is
       closed. */
    while (frames > 0)
    {
        ClearOTagR((u_long *)ot, OT_LEN);
        PutDrawEnv(&draw);
        DrawOTag((u_long *)&ot[OT_LEN - 1]);
        DrawSync(0);
        VSync(0);
        PutDispEnv(&disp);
        frames--;
    }
}

/* The GL context lost and made again (PsyX_SetContextHook): the overlay's
   objects, and on Android the context kept for a test's loss. */
static void context_made(int made)
{
    alphaville_overlay_context(made);
#ifdef __ANDROID__
    alphaville_android_context(made);
#endif
    if (made)
        printf("alphaville: the GL context made again (%u), every object with it\n", PsyX_ContextsMade());
}

int main(int argc, char **argv)
{
    long frames = -1;
    int width = 640, height = 480;
    int i;

    attach_console();
    /* What the game's own is: the disc, the settings, the controls, the
       menu's kinds and groups, the trace's groups. */
    alphaville_game_register();

    for (i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--version") == 0)
        {
            printf("Alphaville %s\n", ALPHAVILLE_VERSION);
            return 0;
        }
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
        {
            usage();
            return 0;
        }
    }

    for (i = 1; i < argc - 1; i++)
    {
        if (strcmp(argv[i], "--frames") == 0)
            frames = strtol(argv[i + 1], NULL, 10);
    }

#ifdef __ANDROID__
    /* The image's files the activity opened for the game. */
    alphaville_android_init(argc, argv);
#endif

    /* The log first: what goes wrong from here is in it. */
    alphaville_log_open();

    if (!alphaville_game_args(argc, argv))
        return 1;

    /* main() is ours, not SDL_main: tell SDL so (needed on Windows). */
    SDL_SetMainReady();

    if (frames < 0 && (!alphaville_disc_open(argc, argv) || !alphaville_game_load()))
        return 1;

    alphaville_game_window(&width, &height);
#ifdef ALPHAVILLE_POISON
    PsyX_SetPoison(1); /* every texture and buffer made without contents a pattern (CMakeLists.txt) */
#endif
    PsyX_Initialise("Alphaville", width, height, 0);
    set_window_title();
    PsyX_SetContextHook(context_made);
#ifdef __ANDROID__
    alphaville_android_context(1);
#endif
    g_dbg_gameDebugKeys = keys;
#ifndef ALPHAVILLE_DEVELOPMENT
    /* PsyCross's own debug keys (F3 to F6, F12, Backspace) only in a
       development build: a player's keys do nothing the port does not
       document. */
    g_dbg_keys = 0;
#endif
    /* PsyCross's own crash handler, on Windows, in the log's place. */
    alphaville_log_crashes();

    if (frames >= 0)
    {
        clear_frames(frames);
    }
    else
    {
        /* The player's folder first: the controls are read from it, and on
           the web it is read back from the browser's storage. */
        alphaville_prefs_init();
        alphaville_settings_apply();
        alphaville_input_init();
        /* The settings' keys and menu, over the game's picture. */
        alphaville_overlay_init();
        alphaville_game_run();
    }

    PsyX_Shutdown();
    return 0;
}
