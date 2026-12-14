/* The title's sky in a wide view.

   Why: behind the title's menu a plane of 48 tiles of clouds scrolls,
   projected by the GTE; title_project_tile leaves out a tile wholly past
   the console's screen, before 0 or after 320 across. With widescreen=on
   the window's margins show the tiles there too, past the wide view's
   edges (docs/architecture.md, "Widescreen"); without, the edges are the
   console's.

   The clouds over the sky, three 2D strips at the top that repeat every
   255 pixels as they scroll, reach only from 0 to 320 across: past them,
   in a wide view's margins, title_draw_tiles adds the same strips at the
   same scroll, to the shown area's edges, from packets of the port's
   own. */
REPLACES(title_project_tile)
REPLACES(title_draw_tiles)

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

/* The clouds' strips in the margins: two buffers, as the game's packets,
   at most CLOUD_MORE a side (a strip is 255 wide; the widest view's
   margins, 48:9, are 480 across). */
#define CLOUD_MORE 8
static POLY_FT4 cloud_more[2][2 * CLOUD_MORE];

/* A piece of the clouds from x0 to x1 (no wider than one repeat, inside
   one), as the game's strips are: its u where the repeat that began at
   `start` has got to. */
static POLY_FT4 *cloud_piece(POLY_FT4 *p, int x0, int x1, int start, int shade)
{
    int u = x0 - start;

    *p = title_strip_prims[disp_buf][0];
    p->r0 = shade;
    p->g0 = shade;
    p->b0 = shade;
    p->x0 = x0; p->y0 = 0; p->x1 = x1; p->y1 = 0; p->x2 = x0; p->y2 = 0x80; p->x3 = x1; p->y3 = 0x80;
    p->u0 = u; p->v0 = 0xC0; p->u1 = u + (x1 - x0); p->v1 = 0xC0;
    p->u2 = u; p->v2 = 0xFF; p->u3 = u + (x1 - x0); p->v3 = 0xFF;
    addPrim(((DispSlot *)disp_cur_slot)->ot[disp_buf] + 2, p);
    return p + 1;
}

void title_draw_tiles(void)
{
    int left, right, top, bottom;
    int scroll, shade, start, reach, x;
    POLY_FT4 *p = cloud_more[disp_buf];
    POLY_FT4 *end = p + 2 * CLOUD_MORE;

    BELLISSIMA(title_draw_tiles)();

    /* The scroll and the shade the game's strips were placed with: it has
       moved the scroll on since, and shades them a quarter of the tiles'. */
    scroll = title_strip_scroll == 0 ? 0x1FD : title_strip_scroll - 1;
    shade = title_fade - 0x100;
    if (shade < 0)
        shade = 0;
    if (shade >= 0x41)
        shade = 0x40;
    shade >>= 2;

    alphaville_view_shown(0x140, 0x1E0, &left, &right, &top, &bottom);
    if (left == 0 && right == 0x140)
        return;
    /* drawn into the margins on purpose: not cut at the display's edges */
    alphaville_view_margin_packets(4, cloud_more[0], cloud_more[2]);
    /* The repeats begin at the scroll, every 255 pixels: to the left from
       the one at or before the shown area's edge up to 0, to the right
       from 320 to its edge. */
    start = scroll % 0xFF;
    while (start > left)
        start -= 0xFF;
    for (; start < 0 && p < end; start += 0xFF) {
        x = start + 0xFF < 0 ? start + 0xFF : 0;
        if (x > left)
            p = cloud_piece(p, start, x, start, shade);
    }
    reach = start >= 0; /* to 0: not cut short by the packets' end */
    start = scroll % 0xFF;
    while (start + 0xFF <= 0x140)
        start += 0xFF;
    for (x = 0x140; x < right && p < end; start += 0xFF) {
        p = cloud_piece(p, x, start + 0xFF, start, shade);
        x = start + 0xFF;
    }
    alphaville_view_margin_clouds(reach && x >= right);
}
