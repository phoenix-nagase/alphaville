/* The game program's card code: saves are files (../card.inc says how).
   Its card_init and card_stop are in card_event.c. And the model viewer's load
   and its model's drawing (below). */
REPLACES(card_check)
REPLACES(card_load_dir)
REPLACES(card_dir_count)
REPLACES(card_read_file)
REPLACES(card_write_file)
REPLACES(card_format)
REPLACES(menu_frame_hook)

#include "../card.inc"
#include "cheats.h"

void menu_frame_hook(void)
{
    if (alphaville_cheats.money && sys_mode == 3 && save_slot_rec == &game_state->slot)
        save_slot_rec->money = ALPHAVILLE_MAX_MONEY;
}

/* The model viewer's file loaded (the game's MODEL DISPLAY, which the
   Extras open: src/game/replace/dat00/title_screens.c), waiting for the
   load's callback a vertical blank at a time.

   Why: Bellissima's waits in an empty loop for the flag the callback sets
   from the vertical blank's interrupt. The port runs the vertical blank's
   callback, and with it the CD queue's update (../cd_queue.inc), in
   PsyCross's interrupt thread in real time, but under virtual time
   (--fast) and on the web only when the game waits for a vertical blank:
   there the loop never ended. Waiting with VSync takes the same vertical
   blank or so in real time. */
REPLACES(viewer_load)

void viewer_load(int arg)
{
    ViewerFile *p;
    int i;

    cdq_set_load_area((intptr_t)viewer_buf, 0, 0x100000, 0);
    menu_load_done = 0;
    viewer_entry = viewer_sel + 0xB3;
    cdq_load_list(&viewer_entry, 1, (intptr_t)menu_load_done_cb);
    while (menu_load_done == 0)
        VSync(0);
    sys_load_tim((int *)(viewer_buf + ((ViewerFile *)viewer_buf)->tim));
    p = (ViewerFile *)viewer_buf;
    viewer_model_count = p->count - 1;
    for (i = 0; i < viewer_model_count; i++)
        viewer_models[i] = (int *)(viewer_buf + p->models[i]);
    viewer_model = 0;
    viewer_show_model(0);
}

/* The viewer's model drawn as meshes with vertices=native (brief_main.c,
   mmdl_draw_gt): the game's drawing, told so about it. */
REPLACES(viewer_draw_model)

extern void alphaville_mmdl_begin(void);
extern void alphaville_mmdl_end(void);

void viewer_draw_model(void)
{
    alphaville_mmdl_begin();
    BELLISSIMA(viewer_draw_model)();
    alphaville_mmdl_end();
}

#include "save_editor.inc"
