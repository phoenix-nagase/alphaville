/* The target boxes with the look (19078.c, 1CEC8.c): hud_update_targets
   picks the targets and places their boxes from the camera the game put;
   while the look turns the view, each box is put where the turned camera
   shows its target, the game's projection the same, or off the screen
   when it does not. Every box is still drawn, for the lock timer the
   drawing steps. The boxes keep that place when the rest of the HUD
   moves with the aircraft's nose (1CEC8.c). */
REPLACES(hud_draw_markers)

extern int alphaville_cam_turned;
extern CamObj alphaville_cam_game, alphaville_cam_view;
void alphaville_hud_keep(const void *packet); /* 1CEC8.c */

/* The game's projection (hud_update_targets) from camera c. */
static void markers_project(const CamObj *c)
{
    short ang[4];
    int mat[8];

    ang[0] = -c->m.rot.pitch;
    ang[1] = -c->m.rot.yaw;
    ang[2] = -c->m.rot.roll;
    ang[3] = 0;
    gte_matrix_yxz(ang, (Blk32 *)mat);
    SetRotMatrix((MATRIX *)mat);
    SetTransMatrix((MATRIX *)hud_targets_zero_trans_matrix);
}

void hud_draw_markers(HudMarker *r, int count)
{
    int i;

    if (alphaville_cam_turned)
    {
        markers_project(&alphaville_cam_view);
        for (i = 0; i < count; i++)
        {
            Actor *o = obj_table[hud_target_nodes[1 + i].idx];
            short sv[4], sxy[2];
            long p, flag;
            int x = (o->m.pos.vx - alphaville_cam_view.m.pos.vx) >> 11;
            int y = (o->m.pos.vy - alphaville_cam_view.m.pos.vy) >> 11;
            int z = (o->m.pos.vz - alphaville_cam_view.m.pos.vz) >> 11;

            if (abs(x) > 0x7FFF || abs(y) > 0x7FFF || abs(z) > 0x7FFF)
            {
                x >>= 2;
                y >>= 2;
                z >>= 2;
            }
            sv[0] = (short)x;
            sv[1] = (short)y;
            sv[2] = (short)z;
            sv[3] = 0;
            if (RotTransPers((SVECTOR *)sv, (int *)sxy, &p, &flag) <= 0 ||
                abs(sxy[0] - 0xA0) >= 0x91 || abs(sxy[1] - 0x78) >= 0x69)
            {
                r[i].x = -0x400;
                r[i].y = -0x400;
            }
            else
            {
                r[i].x = sxy[0] - 7;
                r[i].y = sxy[1] - 7;
            }
        }
        {
            /* the boxes, where the turned view shows them, stay there when
               the rest of the HUD follows the aircraft's nose (1CEC8.c) */
            void *before = nextPrim(hud_ot);
            void *q;
            int n = 0;

            BELLISSIMA(hud_draw_markers)(r, count);
            for (q = nextPrim(hud_ot); q != before && n < 0x400; q = nextPrim(q), n++)
                alphaville_hud_keep(q);
        }
        /* the rest of hud_update_targets projects from the game's camera */
        markers_project(&alphaville_cam_game);
        return;
    }
    BELLISSIMA(hud_draw_markers)(r, count);
}
