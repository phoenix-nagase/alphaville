/* What the port does once a frame (frame.h). */
#define ALPHAVILLE_FRAME_C

#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_public.h"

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

#ifdef ALPHAVILLE_SOUND_LOG
    sound_log(VSync(-1));
#endif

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
