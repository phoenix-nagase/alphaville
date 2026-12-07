/* Alphaville: opens the player's disc image (src/disc.c), starts PsyCross's
   window, reads the controls (src/input.c), then starts the game's boot
   program, which starts the others (src/game/programs.c).

   --disc IMAGE names the disc image (a .cue, .bin, .iso or .chd), which is
   then remembered; on the web the player chooses it in the page.

   --frames N opens the window and clears it for N frames instead, without
   the game or a disc: the smoke test CI runs. A 64-bit build has no game yet
   (cmake/Game.cmake) and clears the window until it is closed. */

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"

#include "disc.h"
#include "input.h"
#include "prefs.h"
#include "programs.h"
#include "memory.h"
#include "assets.h"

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

    for (i = 1; i < argc - 1; i++)
    {
        if (strcmp(argv[i], "--frames") == 0)
            frames = strtol(argv[i + 1], NULL, 10);
    }

    /* main() is ours, not SDL_main: tell SDL so (needed on Windows). */
    SDL_SetMainReady();

#ifdef ALPHAVILLE_GAME
    if (frames < 0 && (!alphaville_disc_open(argc, argv) || !alphaville_load_assets()))
        return 1;
#endif

    PsyX_Initialise("Alphaville", 640, 480, 0);

#ifdef ALPHAVILLE_GAME
    if (frames >= 0)
    {
        clear_frames(frames);
    }
    else
    {
        /* The player's folder first: the controls are read from it, and on
           the web it is read back from the browser's storage. */
        alphaville_prefs_init();
        alphaville_input_init();
        alphaville_memory_init();
        alphaville_run_programs();
    }
#else
    clear_frames(frames >= 0 ? frames : LONG_MAX);
#endif

    PsyX_Shutdown();
    return 0;
}
