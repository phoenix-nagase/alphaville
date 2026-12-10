/* The motion trace: names, notes, and trace=on (trace.h). */
#include <SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "PsyX/PsyX_public.h"

#include "log.h"
#include "prefs.h"
#include "trace.h"

/* The frames kept with trace=on: five seconds at 120 a second, about 15 MB
   in a flight. */
#define TRACE_KEPT 600

static int trace_kept;

void alphaville_trace_apply(int on)
{
    static int named;

    if (!named)
    {
        PsyX_Trace_Name(ALPHAVILLE_TRACE_SKY, "sky");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_GROUND, "ground");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_BUILDINGS, "buildings");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_OBJECTS, "objects");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_PLAYER, "player");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_HUD, "hud");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_EFFECTS, "effects");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_LIST + 1, "sky");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_LIST + 2, "text");
        PsyX_Trace_Name(ALPHAVILLE_TRACE_LIST + 3, "world");
        named = 1;
    }
#ifdef __EMSCRIPTEN__
    on = 0; /* no folder to write it to */
#endif
    trace_kept = on ? TRACE_KEPT : 0;
    PsyX_Trace_Keep(trace_kept);
}

int alphaville_trace_kept(void)
{
    return trace_kept;
}

void alphaville_trace_key(int key, char down)
{
    char name[64];
    char *path;
    time_t now = time(NULL);
    struct tm *t = localtime(&now);

    if (!down || key != SDL_SCANCODE_F9 || !trace_kept)
        return;
    if (!t || !strftime(name, sizeof name, "trace-%Y%m%d-%H%M%S.txt", t))
        snprintf(name, sizeof name, "trace.txt");
    path = alphaville_prefs_path(name);
    if (path && PsyX_Trace_Save(path))
        alphaville_error("trace: the last %d frames drawn written to %s", trace_kept, path);
    else
        alphaville_error("trace: could not write %s", path ? path : name);
    free(path);
}

void alphaville_trace_scene(int frame, int between, int share)
{
    char label[64];

    snprintf(label, sizeof label, "frame %d %s share %d", frame, between ? "between" : "update", share);
    PsyX_Trace_Scene(label);
}
