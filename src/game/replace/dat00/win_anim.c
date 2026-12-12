/* The menus' lines in a wide view.

   Why: menu_line_update leaves out a line with an end off the console's
   screen (past 320 across or 480 down, or before 0: its ends are compared
   unsigned). The grids behind the briefing's menus and the hangar are such
   lines, 17 a way, 30 and 60 apart about the screen's middle, some of them
   past its sides; with widescreen=on the window's margins show them, as far
   as the wide view reaches, the rest still left out (docs/architecture.md,
   "Widescreen"). Without a wide view the edges are the console's and every
   line is left out as the game leaves it.

   Past the grids' last lines, in a window wider (or taller) than they
   reach, the grid goes on: the outermost line of each way is drawn again
   further out at the grid's spacing there, to the shown area's edges
   (grid_extend), from packets of the port's own, so the game's 128 are
   left for its lines. */
REPLACES(menu_line_update)

#include "view.h"

/* The lines past the grids' ends: two buffers, as the game's packets. */
#define GRID_MORE 256
static LINE_F2 grid_more[2][GRID_MORE];
static int grid_more_count;
static unsigned int grid_more_frame;

/* The grids of menu_line_recs: 17 lines across the screen, records 0 to
   16, and 17 down it, 17 to 33 (menu_lines_init, msel_lines_reset). For the
   first and the last of either, which ends the grid, the lines that go on
   past it at the spacing of its target and its neighbour's (the records'
   to_ ends: the grid as it settles, so the copies move with the line as
   it slides), up to the shown area's edges. */
static void grid_extend(const MenuLine *p, LINE_F2 *drawn, int left, int right, int top, int bottom)
{
    const MenuLine *recs = (const MenuLine *)menu_line_recs;
    int i = (int)(p - recs);
    const MenuLine *q;
    int across, d, k;

    if (i == 0 || i == 16)
        across = 1, q = i == 0 ? recs + 1 : recs + 15;
    else if (i == 17 || i == 33)
        across = 0, q = i == 17 ? recs + 18 : recs + 32;
    else
        return;
    if (across) {
        if ((s16)p->x0 != (s16)p->x1 || p->to_x0 != p->to_x1 || q->to_x0 != q->to_x1)
            return;
        d = p->to_x0 - q->to_x0;
    } else {
        if ((s16)p->y0 != (s16)p->y1 || p->to_y0 != p->to_y1 || q->to_y0 != q->to_y1)
            return;
        d = p->to_y0 - q->to_y0;
    }
    /* Outward, and a grid's spacing (a line that has not reached its
       place yet, or lines on top of each other, give none). */
    if ((i == 0 || i == 17) ? d > -8 : d < 8)
        return;

    if (grid_more_frame != alphaville_view_menu_frames) {
        grid_more_frame = alphaville_view_menu_frames;
        grid_more_count = 0;
    }
    alphaville_view_margin_packets(2 + disp_buf, grid_more[disp_buf], grid_more[disp_buf] + GRID_MORE);
    for (k = 1; grid_more_count < GRID_MORE; k++) {
        LINE_F2 *l = &grid_more[disp_buf][grid_more_count];
        int at = (across ? (s16)p->x0 : (s16)p->y0) + k * d;

        if (across ? at < left || at > right : at < top || at > bottom)
            break;
        *l = *drawn;
        if (across)
            l->x0 = l->x1 = at;
        else
            l->y0 = l->y1 = at;
        addPrim((u32 *)((intptr_t)((DispSlot *)disp_cur_slot)->ot[disp_buf] + (p->layer == 0 ? 0x1FFC : 0x8)),
                (u32 *)l);
        grid_more_count++;
        alphaville_view_margin_line();
    }
}

void menu_line_update(char *arg)
{
    MenuLine *p = (MenuLine *)arg;
    LINE_F2 *prim;
    int left, right, top, bottom;

    if (p->step != 0) {
        if (p->step == 16) {
            p->step = 0;
            p->x0 = p->to_x0;
            p->x1 = p->to_x1;
            p->y0 = p->to_y0;
            p->y1 = p->to_y1;
        } else {
            p->x0 = p->from_x0 + (p->to_x0 - p->from_x0) * p->step / 16 + (p->to_x0 - p->from_x0) * (16 - p->step) / 32;
            p->x1 = p->from_x1 + (p->to_x1 - p->from_x1) * p->step / 16 + (p->to_x1 - p->from_x1) * (16 - p->step) / 32;
            p->y0 = p->from_y0 + (p->to_y0 - p->from_y0) * p->step / 16 + (p->to_y0 - p->from_y0) * (16 - p->step) / 32;
            p->y1 = p->from_y1 + (p->to_y1 - p->from_y1) * p->step / 16 + (p->to_y1 - p->from_y1) * (16 - p->step) / 32;
            p->step = p->step + 1;
        }
    }

    /* The game's test, (u16)y >= 0x1E1 and (u16)x >= 0x141, as the
       shown area's edges: 0 to 480 and 0 to 320 on the console. */
    alphaville_view_shown(0x140, 0x1E0, &left, &right, &top, &bottom);
    if ((s16)p->y0 < top || (s16)p->y0 > bottom)
        return;
    if ((s16)p->y1 < top || (s16)p->y1 > bottom)
        return;
    if ((s16)p->x0 < left || (s16)p->x0 > right)
        return;
    if ((s16)p->x1 < left || (s16)p->x1 > right)
        return;

    /* The lines the margins add, within the 128 packets of a buffer. */
    if (menu_line_count >= 128)
        return;

    prim = (LINE_F2 *)(menu_line_prims[disp_buf] + menu_line_count);
    /* The lines' packets go on into the margins (two buffers, two slots). */
    alphaville_view_margin_packets(disp_buf, menu_line_prims[disp_buf], menu_line_prims[disp_buf] + 128);

    if ((u16)p->y0 >= 0x1E1 || (u16)p->y1 >= 0x1E1 || (u16)p->x0 >= 0x141 || (u16)p->x1 >= 0x141)
        alphaville_view_margin_line();

    prim->x0 = p->x0;
    prim->y0 = p->y0;
    prim->x1 = p->x1;
    prim->y1 = p->y1;
    prim->r0 = p->r << 4;
    prim->g0 = p->g << 4;
    prim->b0 = p->b << 4;

    if (p->layer == 0) {
        addPrim((u32 *)((intptr_t)((DispSlot *)disp_cur_slot)->ot[disp_buf] + 0x1FFC), (u32 *)prim);
    }
    if (p->layer == 1) {
        addPrim((u32 *)((intptr_t)((DispSlot *)disp_cur_slot)->ot[disp_buf] + 0x8), (u32 *)prim);
    }

    menu_line_count = menu_line_count + 1;

    /* The grid on past its last lines, in a wide view only (the console's
       edges leave no room past them). */
    if ((left < 0 || top < 0) && (p->layer == 0 || p->layer == 1))
        grid_extend(p, prim, left, right, top, bottom);
}
