/* What the port does once a frame (frame.h). */
#define ALPHAVILLE_FRAME_C

#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"

#include "frame.h"

/* The game builds its packets and environments by the console's sizes and
   offsets, inside structures of its own (docs/architecture.md,
   "Primitives"): the SDK's types must have the console's layout. PsyCross's
   header checks the primitives. */
_Static_assert(sizeof(OT_TAG) == 4, "an ordering table entry is one word");
_Static_assert(sizeof(DR_ENV) == 0x40, "DR_ENV as the console's");
_Static_assert(sizeof(DRAWENV) == 0x5C, "DRAWENV as the console's");
_Static_assert(sizeof(DISPENV) == 0x14, "DISPENV as the console's");

int alphaville_VSync(int mode)
{
    int count = VSync(mode);

    /* A negative mode only reads the counter, and the game does so in
       loops. */
    if (mode >= 0)
        PsyX_UpdateInput();
    return count;
}

DISPENV *alphaville_PutDispEnv(DISPENV *env)
{
    /* What was drawn since the last frame goes to the window, and to the
       part of PsyCross's video memory that was being displayed. */
    PsyX_EndScene();
    return PutDispEnv(env);
}

/* Whether the drawing environment the game put last clears its area. */
static int draw_clears;

DRAWENV *alphaville_PutDrawEnv(DRAWENV *env)
{
    draw_clears = env->isbg;
    return PutDrawEnv(env);
}

void alphaville_DrawOTag(u_long *ot)
{
    if (!draw_clears)
    {
        u_long *p = ot;

        /* Entries and primitives of no length draw nothing. */
        while (getlen(p) == 0 && !isendprim(p))
            p = (u_long *)nextPrim(p);
        if (getlen(p) == 0)
            return;
    }

    DrawOTag(ot);
}
