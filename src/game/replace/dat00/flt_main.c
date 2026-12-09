/* The player's aircraft behind it while the look turns the view
   (19078.c). Behind the aircraft (cam_mode 2, the camera on the player),
   obj_draw_all draws the aircraft in the camera's own space: at a fixed
   place before the camera, turned only by its controls' deflection, as
   the game's camera follows its attitude. The view turned, it would stay
   so on the screen, turning with the camera. Its parts and its exhaust
   (mdl_draw_lit, obj_draw_exhaust, drawn only there) are moved from the
   game's camera's space into the turned view's: the rotation and the
   translation they are drawn with are those of the game, then the turn.

   Seen so from where the game's camera never is (below it, ahead of it),
   the model has gaps: faces never seen behind it were not made, and the
   game draws only those facing the camera. The view turned, each face is
   drawn from its back too, lit as the side it shows, so that a gap shows
   the far side's inside rather than the sky. Those are drawn first where
   they fall in the same place as a face's front (the order table's
   entries draw the last linked first), so the front covers them.

   With model=replay (alphaville.cfg), the aircraft behind it is drawn
   instead, turned or not, as the replays draw it and as every other
   aircraft is: from its whole model (the one the enemies flying it use),
   in the world, as if the camera were the game's own (cam_mode 0) for
   the call. That model has faces all round, where the one behind it has
   moving controls and the sun's light. Its exhaust, drawn only with the
   model behind it, is drawn after as obj_draw_all draws it there.

   The gun's muzzle flash, which the game puts on the screen at the nose,
   is left out while the view is turned, behind the aircraft or in the
   cockpit.

   And the flight's frame, flt_frame: frames drawn between the game's, at
   the display's rate (at the end). */
REPLACES(flt_frame)
REPLACES(obj_draw_all)
REPLACES(mdl_draw_lit)
REPLACES(mdl_draw_gt)
REPLACES(obj_draw_exhaust)

extern int alphaville_model_replay; /* src/settings.c: model=replay */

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
int alphaville_aircraft_backs; /* and how many faces' backs drawn */

/* Behind the aircraft with model=replay, this frame: whether its whole
   model was drawn (the camera log). */
static int whole_ready;
int alphaville_aircraft_whole;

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

/* The faces' backs, in packets of their own, a frame's for each display
   buffer as the game's (prim_gt3_buf). */
#define BACK_MAX 1024
static POLY_GT3 back_gt3[2][BACK_MAX];
static POLY_GT4 back_gt4[2][BACK_MAX];
static POLY_F4 back_f4[2][BACK_MAX];
static int back_n3, back_n4, back_nf;

/* The normals nv names (four bytes, a byte each), turned round. */
static void back_normals(const unsigned char *u, u32 nv, SVECTOR v[4])
{
    int k;

    for (k = 0; k < 4; k++)
    {
        const short *n = (const short *)(u + ((nv >> (k * 8)) & 0xFF) * 8);

        v[k].vx = (short)-n[0];
        v[k].vy = (short)-n[1];
        v[k].vz = (short)-n[2];
        v[k].pad = 0;
    }
}

/* The order table's entry for a face of the vertices i, as mdl_draw_lit's:
   by the farthest; 0 for none. Whether it faces away in *away. */
static int back_entry(Scratch3F24 *w, const int *i, int n, int *away)
{
    u32 m = 0;
    int k;

    gte_ldsxy3(w->s.mdl.sxy[i[0]], w->s.mdl.sxy[i[1]], w->s.mdl.sxy[i[2]]);
    gte_nclip();
    gte_stopz(&w->otz.z);
    *away = w->otz.z < 0;
    for (k = 0; k < n; k++)
        if (m < (u32)w->s.mdl.sz[i[k]])
            m = w->s.mdl.sz[i[k]];
    m >>= 6;
    return m < 0x880 ? (int)m : 0;
}

/* After mdl_draw_lit has drawn model a's faces that face the camera, with
   its vertices where it projected them: the backs of the others. */
static void back_faces(unsigned char *a, Scratch3F24 *w)
{
    MdlHeadLit *p = (MdlHeadLit *)a;
    const MdlFaceLT3 *t;
    const MdlFaceLT4 *q;
    unsigned char *u;
    SVECTOR nv[4];
    int i, k, m, away;
    int idx[4];
    int code;

    if (p->tag != 0x5940 || p->nvert >= 0x9F)
        return;
    t = (const MdlFaceLT3 *)(a + p->faces);
    u = a + p->normals;
    for (i = 0; i < p->ntri; i++, t++)
    {
        POLY_GT3 *prim;

        for (k = 0; k < 3; k++)
            idx[k] = (t->idx >> (k * 8)) & 0xFF;
        m = back_entry(w, idx, 3, &away);
        if (!away || !m || back_n3 >= BACK_MAX)
            continue;
        prim = &back_gt3[disp_buf][back_n3++];
        setPolyGT3(prim);
        code = 0x34808080;
        gte_ldrgb(&code);
        back_normals(u, (u32)t->nv, nv);
        gte_ldv3(&nv[0], &nv[1], &nv[2]);
        gte_nct();
        gte_strgb3(&prim->r0, &prim->r1, &prim->r2);
        *(int *)&prim->u0 = t->uv[0];
        *(int *)&prim->u1 = t->uv[1];
        *(int *)&prim->u2 = t->uv[2];
        *(int *)&prim->x0 = w->s.mdl.sxy[idx[0]];
        *(int *)&prim->x1 = w->s.mdl.sxy[idx[1]];
        *(int *)&prim->x2 = w->s.mdl.sxy[idx[2]];
        addPrim(w->ot + m, prim);
    }
    q = (const MdlFaceLT4 *)t;
    for (i = 0; i < p->nquad; i++, q++)
    {
        for (k = 0; k < 4; k++)
            idx[k] = (q->idx >> (k * 8)) & 0xFF;
        m = back_entry(w, idx, 4, &away);
        if (!away || !m)
            continue;
        if (q->uv[2] & 0x2000000)
        {
            POLY_GT4 *prim;

            if (back_n4 >= BACK_MAX)
                continue;
            prim = &back_gt4[disp_buf][back_n4++];
            setPolyGT4(prim);
            code = 0x3C808080;
            gte_ldrgb(&code);
            back_normals(u, (u32)q->nv, nv);
            gte_ldv3(&nv[0], &nv[1], &nv[2]);
            gte_nct();
            gte_strgb3(&prim->r0, &prim->r1, &prim->r2);
            gte_ldv0(&nv[3]);
            gte_ncs();
            gte_strgb(&prim->r3);
            *(int *)&prim->u0 = q->uv[0];
            *(int *)&prim->u1 = q->uv[1];
            *(int *)&prim->u2 = q->uv[2];
            *(int *)&prim->u3 = q->uv[3];
            *(int *)&prim->x0 = w->s.mdl.sxy[idx[0]];
            *(int *)&prim->x1 = w->s.mdl.sxy[idx[1]];
            *(int *)&prim->x2 = w->s.mdl.sxy[idx[2]];
            *(int *)&prim->x3 = w->s.mdl.sxy[idx[3]];
            addPrim(w->ot + m, prim);
        }
        else
        {
            POLY_F4 *prim;

            if (back_nf >= BACK_MAX)
                continue;
            prim = &back_f4[disp_buf][back_nf++];
            setPolyF4(prim);
            *(u_long *)&prim->r0 = q->nv;
            *(int *)&prim->x0 = w->s.mdl.sxy[idx[0]];
            *(int *)&prim->x1 = w->s.mdl.sxy[idx[1]];
            *(int *)&prim->x2 = w->s.mdl.sxy[idx[2]];
            *(int *)&prim->x3 = w->s.mdl.sxy[idx[3]];
            addPrim(w->ot + m, prim);
        }
    }
}

/* The exhaust, as obj_draw_all draws it with the model behind the
   aircraft: in the game's camera's space, turned by the controls'
   deflection, at the place the game gives the aircraft before it. */
static void aircraft_exhaust(void)
{
    PS *ob = (PS *)obj_table[0];
    Scratch3F24 *w = FLT_SCRATCH;
    SVECTOR sv;
    MATRIX m;

    if ((ob->flags & 0x700) != 0x700 || ob->engines == 0)
        return;
    MulMatrix0((MATRIX *)gte_light_matrix, &ob->mat, &m);
    SetLightMatrix(&m);
    sv.vx = ob->pitch_defl;
    sv.vy = ob->yaw_defl;
    sv.vz = ob->roll_defl;
    RotMatrix(&sv, &m);
    SetRotMatrix(&m);
    m.t[0] = 0;
    m.t[1] = ob->part_ofs[0][1];
    m.t[2] = ob->part_ofs[0][2];
    SetTransMatrix(&m);
    obj_draw_exhaust(ob, 0, w);
    if (ob->engines >= 2)
        obj_draw_exhaust(ob, 1, w);
}

void obj_draw_all(void)
{
    int flash = 0;

    alphaville_aircraft_turned = 0;
    alphaville_aircraft_whole = 0;
    whole_ready = alphaville_model_replay && cam_mode == 2 && cam_target == 0;
    if (!alphaville_cam_turned && !whole_ready)
    {
        BELLISSIMA(obj_draw_all)();
        return;
    }
    view_ready = alphaville_cam_turned && cam_mode == 2 && cam_target == 0;
    alphaville_aircraft_turned = view_ready;
    if (view_ready)
    {
        alphaville_view_turn(&view_turn);
        aircraft_places();
        back_n3 = back_n4 = back_nf = 0;
    }
    if (alphaville_cam_turned)
    {
        flash = plr_muzzle_flash->flags & 0x100;
        plr_muzzle_flash->flags &= ~0x100;
    }
    if (whole_ready)
    {
        cam_mode = 0;
        BELLISSIMA(obj_draw_all)();
        cam_mode = 2;
        aircraft_exhaust();
    }
    else
        BELLISSIMA(obj_draw_all)();
    alphaville_aircraft_backs = back_n3 + back_n4 + back_nf;
    plr_muzzle_flash->flags |= flash;
    view_ready = 0;
    whole_ready = 0;
}

/* Counts the player's whole model drawn, for the camera log. */
void mdl_draw_gt(unsigned char *a, Scratch3F24 *w)
{
    if (whole_ready && a == obj_model_lods[obj_table[0]->lod_slot].lod_near)
        alphaville_aircraft_whole = 1;
    BELLISSIMA(mdl_draw_gt)(a, w);
}

void mdl_draw_lit(unsigned char *a, Scratch3F24 *w)
{
    MATRIX saved;
    int turned = view_apply(&saved);

    BELLISSIMA(mdl_draw_lit)(a, w);
    if (turned)
    {
        back_faces(a, w);
        view_restore(&saved);
    }
}

void obj_draw_exhaust(PS *o, int k, Scratch3F24 *w)
{
    MATRIX saved;
    int turned = view_apply(&saved);

    BELLISSIMA(obj_draw_exhaust)(o, k, w);
    if (turned)
        view_restore(&saved);
}

/* --- The flight at the display's rate (docs/refresh-rate.md) ------------

   flt_frame is the game's frame: it updates the world (unless paused),
   draws it and shows it, 30 times a second. With framerate=display the
   port then draws more frames before the next update, as many as the
   display shows until it is due (src/game/frame.c,
   alphaville_frame_between); a development build's --draws N draws N - 1,
   by count, and so does framerate=display under virtual time (--fast), 1.

   A frame between is the game's frame with its update left out, as when
   paused (sys_paused, which the HUD's counters and blinking heed too), but
   without the pause's menu; with no button new (pad_pressed, which pauses;
   pad_raw_repeat, which moves the pause menu's cursor); the camera where
   the update left it (19078.c, cam_follow); and the BIOS's random numbers,
   which the radar's jamming noise draws from, put back after. The game
   then goes on from what its update left, as with one frame for each (the
   hfr test, docs/testing.md). */

int alphaville_drawing_between;
unsigned int alphaville_flight_updates, alphaville_flight_frames;
/* The most frames between two updates: 16 in all at 480 Hz. */
#define BETWEEN_MAX 15
/* How many updates were drawn in 1 frame, 2, ... (a development build
   prints it when it quits). */
unsigned int alphaville_flight_spread[BETWEEN_MAX + 1];

extern int alphaville_framerate_display; /* src/settings.c */
extern int PsyX_IsVirtualTime(void);

#ifdef ALPHAVILLE_DEVELOPMENT
/* The development build's part (src/game/develop/dat00/flt_main.c). */
static void develop_frame_update(void);
static void develop_frame_logged(void);
extern int alphaville_develop_draws;
#endif

static void draw_between(void)
{
    int paused = sys_paused;
    int pressed = pad_pressed;
    int repeat = pad_raw_repeat;
    unsigned int seed = psx_rand_seed();

    alphaville_drawing_between = 1;
    if (paused == 0)
        sys_paused = 2;
    pad_pressed = 0;
    pad_raw_repeat = 0;
    BELLISSIMA(flt_frame)();
    sys_paused = paused;
    pad_pressed = pressed;
    pad_raw_repeat = repeat;
    psx_srand(seed);
    alphaville_drawing_between = 0;
    alphaville_flight_frames++;
}

void flt_frame(void)
{
    int counted = 0; /* the frames for each update, by count; 0 by the clock */
    int i = 1;

#ifdef ALPHAVILLE_DEVELOPMENT
    develop_frame_update();
    counted = alphaville_develop_draws;
#endif
    if (!counted && alphaville_framerate_display && PsyX_IsVirtualTime())
        counted = 2;
    alphaville_frame_paced(alphaville_framerate_display && !counted);
    BELLISSIMA(flt_frame)();
    alphaville_flight_updates++;
    alphaville_flight_frames++;
#ifdef ALPHAVILLE_DEVELOPMENT
    develop_frame_logged();
#endif
    if (counted)
    {
        alphaville_frame_unwaited(1);
        for (; i < counted; i++)
            draw_between();
        alphaville_frame_unwaited(0);
    }
    else if (alphaville_framerate_display)
    {
        for (; i <= BETWEEN_MAX && alphaville_frame_between(i == 1); i++)
            draw_between();
    }
    alphaville_flight_spread[i - 1]++;
    alphaville_frame_paced(0);
}
