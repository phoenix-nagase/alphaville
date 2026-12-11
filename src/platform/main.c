/* Alphaville: opens the player's disc image (src/platform/disc.c), starts PsyCross's
   window, reads the controls (src/platform/input.c), then starts the game's boot
   program, which starts the others (src/game/programs.c).

   --disc IMAGE names the disc image (a .cue, .bin, .iso or .chd), which is
   then remembered; on the web the player chooses it in the page.

   --frames N opens the window and clears it for N frames instead, without
   the game or a disc: the smoke test CI runs.

   --version prints the version, --help the options. A development build
   has its own (src/game/develop.h). */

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
#include "log.h"
#include "input.h"
#include "prefs.h"
#include "settings.h"
#include "programs.h"
#include "memory.h"
#include "assets.h"
#include "alphaville_version.h"
#include "trace.h"
#include "overlay.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

/* The keys the game does not read as the controller's: F9 (trace=on,
   trace.c) and, in a development build, F7 and F8. The settings' keys and
   the menu's are the overlay's (overlay.cpp), which sees them first. */
static void keys(int key, char down)
{
    alphaville_trace_key(key, down);
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_keys(key, down);
#endif
}

static const char usage[] =
    "Alphaville " ALPHAVILLE_VERSION ", a native port of Ace Combat 2 (USA) that\n"
    "plays from your own disc image.\n"
    "\n"
    "  alphaville [--disc IMAGE]\n"
    "\n"
    "  --disc IMAGE   the disc image (.cue, .bin, .iso or .chd), remembered\n"
    "                 for the next runs; a single argument without -- is\n"
    "                 taken as one too (an image dropped on the program)\n"
    "  --frames N     open the window for N frames, without the game\n"
#ifdef ALPHAVILLE_DEVELOPMENT
    "  --mission N    (development build) start mission N, 1 to 33 in the\n"
    "                 order of the game's FREE MISSION list\n"
    "  --fly          (development build) with --mission: straight into\n"
    "                 the flight, without the briefing and the menus\n"
    "  --finish won|lost[:S]  (development build) end every flight so once\n"
    "                 flown S seconds (5); F7 and F8 end one now\n"
    "  --press BUTTON:S[,...]  (development build) press the controller's\n"
    "                 button (as controls.cfg names it) every S seconds\n"
    "  --script FILE  (development build) press buttons at the times FILE\n"
    "                 gives (docs/release.md)\n"
    "  --shots DIR[:S]  (development build) write the frame shown to DIR\n"
    "                 every S seconds (1)\n"
    "  --window WxH   (development build) the window's size at the start\n"
    "  --gpudump FILE[:S]  (development build) write what the game sends\n"
    "                 the GPU to FILE, as a GPU dump, at S seconds (0)\n"
    "  --models-polygons  (development build) with vertices=native, the\n"
    "                 models still the game's polygons, the ground meshes\n"
    "  --effects-polygons  (development build) with vertices=native, the\n"
    "                 effects still the game's polygons, lines and tiles\n"
    "  --fast         (development build) run as fast as the computer can,\n"
    "                 hidden and silent, on the game's own time\n"
    "  --quit S       (development build) quit once the game has run S\n"
    "                 seconds\n"
#endif
    "  --version      print the version\n"
    "  --help         print this\n";

/* The window's title, with the version. PsyCross names its window after
   the name it is given, which therefore stays the bare name. */
static void set_window_title(void)
{
    SDL_Window *window = SDL_GL_GetCurrentWindow();

    if (window)
        SDL_SetWindowTitle(window, "Alphaville " ALPHAVILLE_VERSION);
}

/* A Windows build is a window, without a console (CMakeLists.txt): its
   messages go to the console it was started from, if there is one. */
#ifdef _WIN32
/* As <windows.h> declares it, whose RECT would clash with the SDK's. */
__declspec(dllimport) int __stdcall AttachConsole(unsigned long process);
#define ATTACH_PARENT_PROCESS ((unsigned long)-1)
#endif

static void attach_console(void)
{
#ifdef _WIN32
    if (AttachConsole(ATTACH_PARENT_PROCESS))
    {
        freopen("CONOUT$", "w", stdout);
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

int main(int argc, char **argv)
{
    long frames = -1;
    int i;

    attach_console();

    for (i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--version") == 0)
        {
            printf("Alphaville %s\n", ALPHAVILLE_VERSION);
            return 0;
        }
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
        {
            fputs(usage, stdout);
            return 0;
        }
    }

    for (i = 1; i < argc - 1; i++)
    {
        if (strcmp(argv[i], "--frames") == 0)
            frames = strtol(argv[i + 1], NULL, 10);
    }

    /* The log first: what goes wrong from here is in it. */
    alphaville_log_open();

#ifdef ALPHAVILLE_DEVELOPMENT
    if (!alphaville_develop_args(argc, argv))
        return 1;
#endif

    /* main() is ours, not SDL_main: tell SDL so (needed on Windows). */
    SDL_SetMainReady();

    if (frames < 0 && (!alphaville_disc_open(argc, argv) || !alphaville_load_assets()))
        return 1;

#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_window_w)
        PsyX_Initialise("Alphaville", alphaville_develop_window_w, alphaville_develop_window_h, 0);
    else
#endif
        PsyX_Initialise("Alphaville", 640, 480, 0);
    set_window_title();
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
        alphaville_memory_init();
        alphaville_run_programs();
    }

    PsyX_Shutdown();
    return 0;
}
