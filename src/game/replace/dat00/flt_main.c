/* The player's aircraft behind it while the look turns the view
   (19078.c). Behind the aircraft (cam_mode 2, the camera on the player),
   obj_draw_all draws the aircraft in the camera's own space: at a fixed
   place before the camera, turned only by its controls' deflection, as
   the game's camera follows its attitude. The view turned, it would stay
   so on the screen, turning with the camera. Its parts and its exhaust
   (mdl_draw_lit, obj_draw_exhaust, drawn only there) are moved from the
   game's camera's space into the turned view's: the rotation and the
   translation they are drawn with are those of the game, then the turn.

   The gun's muzzle flash, which the game puts on the screen at the nose,
   is left out while the view is turned, behind the aircraft or in the
   cockpit. */
REPLACES(obj_draw_all)
REPLACES(mdl_draw_lit)
REPLACES(obj_draw_exhaust)

extern int alphaville_cam_turned;                         /* 19078.c */
extern CamObj alphaville_cam_view;                        /* 19078.c */

void alphaville_view_turn(MATRIX *turn); /* 19078.c */

/* The turn into the view's space, this frame, while the aircraft is drawn
   in the game's camera's space. */
static int view_ready;
static MATRIX view_turn;

/* The GTE's rotation and translation turned into the view's, the game's
   kept in *saved; 0 when the view is not turned. */
static int view_apply(MATRIX *saved)
{
    MATRIX turned;
    int i, j;

    if (!view_ready)
        return 0;
    gte_ReadRotMatrix(saved);
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
            turned.m[i][j] = (short)((view_turn.m[i][0] * saved->m[0][j] +
                                      view_turn.m[i][1] * saved->m[1][j] +
                                      view_turn.m[i][2] * saved->m[2][j]) >> 12);
        turned.t[i] = ((view_turn.m[i][0] * saved->t[0] + view_turn.m[i][1] * saved->t[1] +
                        view_turn.m[i][2] * saved->t[2]) >> 12) + view_turn.t[i];
    }
    SetRotMatrix(&turned);
    SetTransMatrix(&turned);
    return 1;
}

static void view_restore(MATRIX *saved)
{
    SetRotMatrix(saved);
    SetTransMatrix(saved);
}

/* Behind the aircraft with the view turned, this frame: where the
   aircraft was drawn in the turned view (its parts' origin, the place the
   game gives it before its camera, turned), and where the world puts it
   in that view; for the camera log (src/game/develop/). */
int alphaville_aircraft_turned;
int alphaville_aircraft_drawn[3], alphaville_aircraft_at[3];

static void aircraft_places(void)
{
    const MATRIX *v = &alphaville_cam_view.mat;
    const PS *ob = (const PS *)obj_table[0];
    int s[3], d[3];
    int i;

    s[0] = 0;
    s[1] = ob->part_ofs[0][1];
    s[2] = ob->part_ofs[0][2];
    d[0] = (ob->m.pos.vx - alphaville_cam_view.m.pos.vx) >> 10;
    d[1] = (ob->m.pos.vy - alphaville_cam_view.m.pos.vy) >> 10;
    d[2] = (ob->m.pos.vz - alphaville_cam_view.m.pos.vz) >> 10;
    for (i = 0; i < 3; i++)
    {
        alphaville_aircraft_drawn[i] = ((view_turn.m[i][0] * s[0] + view_turn.m[i][1] * s[1] +
                                         view_turn.m[i][2] * s[2]) >> 12) + view_turn.t[i];
        alphaville_aircraft_at[i] = (v->m[0][i] * d[0] + v->m[1][i] * d[1] + v->m[2][i] * d[2]) >> 12;
    }
}

void obj_draw_all(void)
{
    int flash;

    alphaville_aircraft_turned = 0;
    if (!alphaville_cam_turned)
    {
        BELLISSIMA(obj_draw_all)();
        return;
    }
    view_ready = cam_mode == 2 && cam_target == 0;
    alphaville_aircraft_turned = view_ready;
    if (view_ready)
    {
        alphaville_view_turn(&view_turn);
        aircraft_places();
    }
    flash = plr_muzzle_flash->flags & 0x100;
    plr_muzzle_flash->flags &= ~0x100;
    BELLISSIMA(obj_draw_all)();
    plr_muzzle_flash->flags |= flash;
    view_ready = 0;
}

void mdl_draw_lit(unsigned char *a, Scratch3F24 *w)
{
    MATRIX saved;
    int turned = view_apply(&saved);

    BELLISSIMA(mdl_draw_lit)(a, w);
    if (turned)
        view_restore(&saved);
}

void obj_draw_exhaust(PS *o, int k, Scratch3F24 *w)
{
    MATRIX saved;
    int turned = view_apply(&saved);

    BELLISSIMA(obj_draw_exhaust)(o, k, w);
    if (turned)
        view_restore(&saved);
}
