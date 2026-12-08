/* The HUD with the look (19078.c): the HUD picks the player's targets, and
   keeps or drops them, by what the camera sees; while the look turns the
   camera, the HUD is drawn from the camera the game put, so that it picks
   as the game would, and only the target boxes are moved to where the
   turned view shows them (hud_targets.c). The rest of the HUD stays where
   the aircraft points. */
REPLACES(hud_frame)

extern int alphaville_cam_turned;
extern CamObj alphaville_cam_game;

void hud_frame(int *arg)
{
    CamObj turned;

    if (!alphaville_cam_turned)
    {
        BELLISSIMA(hud_frame)(arg);
        return;
    }
    turned = cam_obj;
    cam_obj = alphaville_cam_game;
    BELLISSIMA(hud_frame)(arg);
    cam_obj = turned;
    alphaville_cam_turned = 0;
}
