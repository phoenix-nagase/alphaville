/* Alphaville: starts PsyCross's window, then the game's boot program, which
   starts the others (src/game/programs.c).

   --frames N opens the window and clears it for N frames instead, without
   the game: the smoke test CI runs, which has no disc. A 64-bit build has no
   game yet (cmake/Game.cmake) and clears the window until it is closed. */

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"

#include "programs.h"

#define OT_LEN 8

/* The window test: clears the window each frame for the given number. */
static void clear_frames(long frames)
{
    DRAWENV draw;
    DISPENV disp;
    /* An entry is an OT_TAG: with PsyCross's wider tags (a host pointer and
       a length) that is more than the console's one word. */
    OT_TAG ot[OT_LEN];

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
    PsyX_Initialise("Alphaville", 640, 480, 0);

#ifdef ALPHAVILLE_GAME
    if (frames >= 0)
        clear_frames(frames);
    else
        alphaville_run_programs();
#else
    clear_frames(frames >= 0 ? frames : LONG_MAX);
#endif

    PsyX_Shutdown();
    return 0;
}
