/* The radar and the map, between the game's frames (flt_main.c): for an
   update's frame the HUD runs with the newest poses, for the game; these
   two only draw, from where the player and the others are, so they draw
   from the frame's poses, as the rest of the frame. */
REPLACES(hud_draw_map)
REPLACES(hud_draw_radar)

void alphaville_poses_frame(int on); /* flt_main.c */

void hud_draw_map(void)
{
    alphaville_poses_frame(1);
    BELLISSIMA(hud_draw_map)();
    alphaville_poses_frame(0);
}

void hud_draw_radar(int mode, int tgt, int lock, int sel)
{
    alphaville_poses_frame(1);
    BELLISSIMA(hud_draw_radar)(mode, tgt, lock, sel);
    alphaville_poses_frame(0);
}
