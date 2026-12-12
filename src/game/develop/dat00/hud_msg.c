/* --log events (src/game/develop.h): the radio's messages and the banners
   the game starts, each said when it is taken (a message of no higher
   priority than the one showing is not), with what started it: the game's
   step, or its HUD as a step's frame or a frame between is drawn. */
REPLACES(hud_msg_post)
REPLACES(hud_banner_play)

#include "develop.h"

extern int alphaville_drawing_between; /* src/game/replace/dat00/flt_main.c */
extern int alphaville_hud_running;     /* src/game/replace/dat00/hud_init.c */

static const char *event_how(void)
{
    if (alphaville_drawing_between)
        return "between";
    return alphaville_hud_running ? "frame" : "step";
}

void hud_msg_post(int arg)
{
    int prio = hud_msg_prio;

    BELLISSIMA(hud_msg_post)(arg);
    if (arg != 0 && hud_msg_prio != prio)
        alphaville_develop_event("message", arg, event_how());
}

void hud_banner_play(int n)
{
    int taken = n == 0 || hud_banner_prio < hud_banner_seqs[n].prio;

    BELLISSIMA(hud_banner_play)(n);
    if (taken && n != 0)
        alphaville_develop_event("banner", n, event_how());
}
