/* The Extras, the host's side (extras.h). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <stdio.h>

#include "extras.h"
#include "../platform/input.h"
#include "controls.h"

AlphavilleExtrasRequest alphaville_extras_request;
int alphaville_extras_viewing;

/* The game said at this frame that it is at the title's top menu; and at
   the frame before. */
static int extras_title, extras_title_before;

/* The viewer's turns from the mouse, not yet taken, in the game's angles. */
static int drag_yaw, drag_pitch, wheel_steps;

/* The mouse dragged across the window's width turns the model round once. */
#define DRAG_TURN 4096

int alphaville_extras_title(void)
{
    return extras_title;
}

void alphaville_extras_at_title(void)
{
    if (!extras_title_before)
        printf("alphaville: extras: at the title's menu\n");
    extras_title = 1;
}

void alphaville_extras_frame(void)
{
    extras_title_before = extras_title;
    extras_title = 0;
}

int alphaville_extras_start(int mission, int level, int aircraft, int fly)
{
    if (!alphaville_extras_mission_name(mission) || level < 0 || level > 2 || aircraft < -1 ||
        aircraft >= ALPHAVILLE_EXTRAS_AIRCRAFT)
        return 0;
    if (!extras_title)
        return 0;
    alphaville_extras_request.mission = mission;
    alphaville_extras_request.level = level;
    alphaville_extras_request.aircraft = aircraft;
    alphaville_extras_request.fly = fly != 0;
    alphaville_extras_request.viewer = 0;
    return 1;
}

int alphaville_extras_viewer(void)
{
    if (!extras_title)
        return 0;
    alphaville_extras_request.mission = 0;
    alphaville_extras_request.viewer = 1;
    return 1;
}

static const char *const level_names[] = { "easy", "normal", "hard" };

void alphaville_extras_started(int mission, const char *name, int level, int aircraft, const char *aircraft_name,
                               int fly, int trial)
{
    char chosen[64];

    if (aircraft < 0)
        snprintf(chosen, sizeof chosen, "the aircraft chosen in the selection");
    else
        snprintf(chosen, sizeof chosen, "aircraft %d (%s)", aircraft, aircraft_name ? aircraft_name : "?");
    printf("alphaville: extras: mission %d (%s), %s, %s, %s%s\n", mission, name ? name : "?",
           level >= 0 && level <= 2 ? level_names[level] : "?", chosen,
           fly ? "flown at once" : "through the briefing",
           trial ? "; not reached: the save's progress is put back at the title" : "; as FREE MISSION");
}

void alphaville_extras_restored(int changed, unsigned int digest)
{
    printf("alphaville: extras: the save's progress put back (%d bytes changed), digest %08x\n", changed, digest);
}

void alphaville_extras_viewer_said(const char *what, int entry, const char *name, int model, int count, int yaw,
                                   int pitch, int distance, int meshes)
{
    if (count <= 0)
        printf("alphaville: extras: viewer %s\n", what);
    else
        printf("alphaville: extras: viewer %s: entry %d (%s), model %d of %d, turned %d %d, distance %d, "
               "meshes %d\n", what, entry, name ? name : "?", model, count, yaw, pitch, distance, meshes);
}

void alphaville_extras_viewer_turns(int *yaw, int *pitch, int *closer)
{
    int x, y, back;

    /* The look (controls.cfg's lookx and looky: the right stick in the
       modern preset, the keypad's keys): all the way, twice the d-pad's
       32 a frame. */
    alphaville_input_look(&x, &y, &back);
    *yaw = drag_yaw + x * 64 / 4096;
    *pitch = drag_pitch + y * 64 / 4096;
    *closer = wheel_steps;
    drag_yaw = drag_pitch = wheel_steps = 0;
}

int alphaville_extras_event(const void *event)
{
    const SDL_Event *e = (const SDL_Event *)event;
    int w = 0, h = 0;
    SDL_Window *window;

    if (!alphaville_extras_viewing)
    {
        drag_yaw = drag_pitch = wheel_steps = 0;
        return 0;
    }
    switch (e->type)
    {
    case SDL_MOUSEMOTION:
        if (!(e->motion.state & SDL_BUTTON_LMASK))
            return 0;
        window = SDL_GetWindowFromID(e->motion.windowID);
        if (window)
            SDL_GetWindowSize(window, &w, &h);
        if (w <= 0)
            w = 640;
        drag_yaw += e->motion.xrel * DRAG_TURN / w;
        drag_pitch += e->motion.yrel * DRAG_TURN / w;
        return 1;
    case SDL_MOUSEWHEEL:
        wheel_steps += e->wheel.y;
        return 1;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        return 1;
    }
    return 0;
}
