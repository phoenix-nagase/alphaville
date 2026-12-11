/* The title's sky in a wide view.

   Why: behind the title's menu a plane of 48 tiles of clouds scrolls,
   projected by the GTE; title_project_tile leaves out a tile wholly past
   the console's screen, before 0 or after 320 across. With widescreen=on
   the window's margins show the tiles there too, past the wide view's
   edges (docs/architecture.md, "Widescreen"); without, the edges are the
   console's. */
REPLACES(title_project_tile)

#include "view.h"

int title_project_tile(short *s, int x, int y)
{
    int left, right, top, bottom;

    BELLISSIMA(title_project_tile)(s, x, y);
    alphaville_view_shown(0x140, 0x1E0, &left, &right, &top, &bottom);
    if (s[16] < left || s[12] > right)
        return 1;
    return 0;
}
