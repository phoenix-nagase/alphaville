/* The menus' lines in a wide view.

   Why: menu_line_update leaves out a line with an end off the console's
   screen (past 320 across or 480 down, or before 0: its ends are compared
   unsigned). The grids behind the briefing's menus and the hangar are such
   lines, 17 a way, 30 and 60 apart about the screen's middle, some of them
   past its sides; with widescreen=on the window's margins show them, as far
   as the wide view reaches, the rest still left out (docs/architecture.md,
   "Widescreen"). Without a wide view the edges are the console's and every
   line is left out as the game leaves it. */
REPLACES(menu_line_update)

#include "view.h"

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
}
