#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>

#include "view.h"

/* The game program's mode (Bellissima's sys.h): 4 the flight, 5 the demo
   after the title, which flies a mission too. */
extern int sys_mode;

#define VIEW_FLIGHT 4
#define VIEW_DEMO 5
#define VIEW_WIDTH 320

int alphaville_view_left = 0;
int alphaville_view_right = VIEW_WIDTH;

static int view_wide;

void alphaville_view_init(int wide)
{
    view_wide = wide;
    /* Every screen at its shape, the console's 4:3 or the flight's wider
       one, rather than stretched to the window. */
    PsyX_SetKeepAspect(1);
}

void alphaville_view_frame(void)
{
    int margin = 0;

    if (view_wide && (sys_mode == VIEW_FLIGHT || sys_mode == VIEW_DEMO))
    {
        PsyX_SetWideView(1);
        margin = PsyX_GetWideMargin();
    }
    else
    {
        PsyX_SetWideView(0);
    }

    alphaville_view_left = -margin;
    alphaville_view_right = VIEW_WIDTH + margin;
}
