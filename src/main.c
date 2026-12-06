/* Alphaville: opens PsyCross's window and clears it each frame until the
   window is closed. The game comes later (docs/roadmap.md).

   --frames N exits after N frames, for a smoke test in CI. */

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <stdlib.h>
#include <string.h>

#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"

#define OT_LEN 8

int main(int argc, char **argv)
{
    DRAWENV draw;
    DISPENV disp;
    /* An entry is an OT_TAG: with PsyCross's wider tags (a host pointer and
       a length) that is more than the console's one word. */
    OT_TAG ot[OT_LEN];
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
    while (frames != 0)
    {
        ClearOTagR((u_long *)ot, OT_LEN);
        PutDrawEnv(&draw);
        DrawOTag((u_long *)&ot[OT_LEN - 1]);
        DrawSync(0);
        VSync(0);
        PutDispEnv(&disp);

        if (frames > 0)
            frames--;
    }

    PsyX_Shutdown();
    return 0;
}
