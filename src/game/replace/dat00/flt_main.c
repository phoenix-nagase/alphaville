/* The player's aircraft behind it while the look turns the view
   (fx_spawn.c). Behind the aircraft (cam_mode 2, the camera on the player),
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
   the display's rate; and the sky's corners and the ground's cells where
   they fall between the console's pixels (at the end).

   With vertices=native (docs/settings.md) the ground and the models are
   not projected by the GTE at all: they are given to PsyCross as meshes
   (flt_main_ground.inc, flt_main_models.inc), the aircraft behind it
   turned into the look's view in floating point, its backs meshes too;
   and so are the effects: the gun's rounds, the smoke, the explosions,
   the shadow, the exhausts, the rain, the stars and the debris
   (flt_main_effects.inc). As meshes they can be drawn further out than
   the console draws them (distance=far, flt_main_distance.inc). */
REPLACES(flt_frame)
REPLACES(flt_draw)
REPLACES(obj_draw_all)
REPLACES(mdl_draw_lit)
REPLACES(mdl_draw_gt)
REPLACES(mdl_draw_ft)
REPLACES(obj_set_part_trans)
REPLACES(obj_draw_exhaust)
REPLACES(obj_draw_lines)
REPLACES(obj_draw_sprites)
REPLACES(sky_draw)
REPLACES(map_draw)
REPLACES(map_draw_rows)
REPLACES(map_draw_rows_high)
REPLACES(map_draw_objs)

extern int alphaville_model_replay; /* src/game/config.c: model=replay or remastered */
extern int alphaville_model_remastered;

/* The motion trace (src/platform/trace.h, PsyCross): what the GTE's projections
   that follow belong to, for each group by its object. */
#include "../../../platform/trace.h"
#include "trace_groups.h"
void PsyX_Trace_Object(int group, int object); /* PsyCross */
#define TRACE_NONE (-1) /* an object not numbered */

/* --- Draw distance (docs/draw-distance.md; flt_main_distance.inc)

   The scale of the scene being drawn: 1, the console's distances, or
   distance=far's 2 or farther's 4 (src/game/config.c), read when map_draw
   begins a scene, so that a change of the setting falls between two.

   The scene's order table (display slot 3's) has 0x880 entries of 16
   units, 34816 units of depth. What is drawn deeper goes to a table of the
   port's that goes on from there, as many entries again for each step of
   the scale, linked in at the game's last entry when the scene begins:
   drawn after what the game adds at that entry later (the stars, behind
   everything) and before the rest of it. */
extern int alphaville_distance_scale; /* src/game/config.c */

#define DISTANCE_ENTRIES 0x880 /* the game's table's */
#define DISTANCE_MOST 4        /* the largest scale */
/* The game's limits of the squared distance: of the ground's cells and the
   map's objects in their two-unit steps, of all else in units. */
#define DISTANCE_SQUARED 0x120F7800

static u32 distance_table[2][DISTANCE_ENTRIES * (DISTANCE_MOST - 1)];
static int distance_now = 1;

/* What was drawn past the console's distances since the start: the
   ground's cells, the map's objects, the models (aircraft, ground units,
   missiles) and the effects; and the cells given as far as the scale
   reaches, the console's among them. */
unsigned int alphaville_distance_cells, alphaville_distance_objects, alphaville_distance_models,
    alphaville_distance_effects, alphaville_distance_reached;
/* The faces of those cells and objects (each fades by the fog moved back),
   and those of the cells that are the high ground's pattern's. */
unsigned int alphaville_distance_faces, alphaville_distance_high;

static int distance_scale(void)
{
    return distance_now;
}

/* The squared distance d (a double) past the scale's limit. */
static int distance_past(double d)
{
    return d > (double)DISTANCE_SQUARED * distance_now * distance_now;
}

/* The entries of the scene's table and the port's after it. */
static int distance_entries(void)
{
    return DISTANCE_ENTRIES * distance_now;
}

/* The largest depth of a thing in units, whole: the GTE's 65535, times the
   scale. */
static int distance_depth(void)
{
    return 0x10000 * distance_now - 1;
}

static u32 *distance_entry(Scratch3F24 *w, int entry)
{
    return entry < DISTANCE_ENTRIES ? w->ot + entry : &distance_table[disp_buf][entry - DISTANCE_ENTRIES];
}

/* A scene begins (map_draw, which the flight's and the demo's frames call
   before obj_draw_all). */
static void distance_begin(void)
{
    u32 *ot = ((DispSlot *)disp_cur_slot)->ot[disp_buf];
    int n;

    distance_now = alphaville_distance_scale;
    if (distance_now < 1 || distance_now > DISTANCE_MOST)
        distance_now = 1;
    if (distance_now == 1)
        return;
    n = DISTANCE_ENTRIES * (distance_now - 1);
    ClearOTagR((u_long *)distance_table[disp_buf], n);
    addPrims(ot + DISTANCE_ENTRIES - 1, &distance_table[disp_buf][n - 1], &distance_table[disp_buf][0]);
}

static void distance_cells(Scratch3F24 *w, int h, int high);
static void distance_objects(const int *pos, Scratch3F24 *w);
static void distance_models(void);

extern int alphaville_cam_turned;                         /* fx_spawn.c */
extern CamObj alphaville_cam_view;                        /* fx_spawn.c */

void alphaville_view_turn(MATRIX *turn); /* fx_spawn.c */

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

/* PsyCross's meshes (PsyX_public.h; docs/architecture.md): the ground's
   (flt_main_ground.inc) and the models' (flt_main_models.inc). */
typedef struct
{
    float x, y, z;
    unsigned char r, g, b, pad;
    unsigned char u, v;
    unsigned short n;
} PsyX_MeshVertex;
void PsyX_Mesh_Begin(void *packet);
void PsyX_Mesh_Add(int code, int tpage, int clut, const PsyX_MeshVertex *v);
void PsyX_Mesh_End(void);
void PsyX_Mesh_Polygon(void *packet, int code, int tpage, int clut, const PsyX_MeshVertex *v);
void PsyX_Mesh_Depth(int mode, float nearer);
int PsyX_Mesh_ShadingAvailable(void);
void PsyX_Mesh_Normals(const short *n);
void PsyX_Mesh_Fog(const float *rgb, float start, float end, float ease, int cut);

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

static void objects_draw(void);
static void models_begin(void);
static int part_placed, model_backs;

/* For the motion trace: the models drawn this frame, each the trace's
   object by the order the game draws them in (the missiles, the other
   aircraft), and the player's aircraft's parts. */
static int trace_models, trace_parts;

/* The effects as meshes (flt_main_effects.inc). */
static int effects_native(void);
static void effects_begin(void);
static void effects_game(void (*game)(void));
static void effects_rounds(Scratch3F24 *w);
static void effects_sprites(FxSprite *a0, const MATRIX *roll, Scratch3F24 *w);
static void effects_exhaust(PS *o, int k, Scratch3F24 *w, int turned);

void obj_draw_all(void)
{
    trace_models = trace_parts = 0;
    part_placed = 0;
    models_begin();
    effects_begin();
    PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, TRACE_NONE);
    objects_draw();
    PsyX_Trace_Object(ALPHAVILLE_TRACE_HUD, TRACE_NONE);
}

/* --- The missiles and the other aircraft between the console's pixels

   obj_draw_all places each missile and actor it draws as a model from its
   place less the camera's, each coordinate shifted down by 12 (4096 of the
   world's; a near model's vertices at four times that scale), bent by the
   earth's curve for some (flag 0x1000000), turned by the view and rounded
   again (rtv0, its shift by 12). The model's every vertex moves by those
   roundings, up to half a pixel near the camera, a different fraction
   each frame, as the ground's cells did (map_draw, below): the aircraft a
   replay's camera circles close by shook. The models it draws are listed
   beforehand, in its order and by its rules (models_list), and each is
   given its translation without the roundings for PsyCross's projections
   to the sub-pixel (model_precise); the GTE's own, and the whole pixels
   the game reads, are the game's. */

#include <math.h>

void PsyX_GTE_SetPreciseTranslation(double x, double y, double z); /* PsyCross */

typedef struct
{
    const VECTOR *pos;
    int near, curve;
} ModelPlaced;

#define MODELS_MAX (0x10 + 0x40) /* the missiles and the actors */
static ModelPlaced models[MODELS_MAX];
static int models_count, models_listed;

/* x * x + y * y + z * z as the game's int works it out (wrapping). */
static int dist_of(int x, int y, int z)
{
    return (int)((unsigned int)x * (unsigned int)x + (unsigned int)y * (unsigned int)y +
                 (unsigned int)z * (unsigned int)z);
}

static int diff_of(int a, int b)
{
    return (int)((unsigned int)a - (unsigned int)b);
}

static void models_list(void)
{
    const int *cam = &cam_obj.m.pos.vx;
    int i, x, y, z, d;

    models_count = 0;
    for (i = 0; i < 0x10; i++)
    {
        const Missile *b = &wpn_missiles[i];

        if (!(b->flags & 0x100))
            continue;
        x = diff_of(b->pos.vx, cam[0]) >> 12;
        y = diff_of(b->pos.vy, cam[1]) >> 12;
        z = diff_of(b->pos.vz, cam[2]) >> 12;
        if (abs(x) + abs(y) + abs(z) > 0xAFFF || (d = dist_of(x, y, z)) > 0x120F7800)
            continue;
        models[models_count].pos = &b->pos;
        models[models_count].near = d <= 0xF423F;
        models[models_count].curve = 0;
        models_count++;
    }
    for (i = cam_mode == 1 || (cam_mode == 2 && cam_target == 0) ? 1 : 0; i < 0x40; i++)
    {
        const Actor *o = obj_table[i];

        if ((o->flags & 0x500) != 0x500)
            continue;
        x = diff_of(o->m.pos.vx, cam[0]) >> 12;
        y = diff_of(o->m.pos.vy, cam[1]) >> 12;
        z = diff_of(o->m.pos.vz, cam[2]) >> 12;
        if (abs(x) + abs(y) + abs(z) > 0xAFFF || (d = dist_of(x, y, z)) > 0x120F7800)
            continue;
        models[models_count].pos = &o->m.pos;
        models[models_count].near = d < obj_model_lods[o->lod_slot].dist2_near;
        models[models_count].curve = (o->flags & 0x1000000) != 0;
        models_count++;
    }
}

static void objects_all(void)
{
    BELLISSIMA(obj_draw_all)();
    distance_models(); /* those past the game's distance (distance=far) */
}

/* The game's obj_draw_all, its models listed. */
static void objects_game(void)
{
    models_list();
    models_listed = 1;
    effects_game(objects_all);
    models_listed = 0;
}

/* The model about to be drawn (the k-th): its translation without the
   roundings into t, when it is the one listed (the game's translation,
   view.m's, within the roundings of it), and given to PsyCross for the
   GTE's projections; 0 when it is not. */
static int model_precise(Scratch3F24 *w, int k, double t[3])
{
    const ModelPlaced *e;
    const MATRIX *v = (const MATRIX *)w->view.m;
    const int *cam = &cam_obj.m.pos.vx;
    double sv[3];
    int i;

    if (!models_listed || k >= models_count)
        return 0;
    e = &models[k];
    for (i = 0; i < 3; i++)
        sv[i] = diff_of((&e->pos->vx)[i], cam[i]) / 4096.0;
    if (e->curve)
    {
        double dist = sqrt(sv[0] * sv[0] + sv[1] * sv[1] + sv[2] * sv[2]);

        sv[0] -= sv[0] / 128.0;
        sv[1] += dist / 128.0;
        sv[2] -= sv[2] / 128.0;
    }
    for (i = 0; i < 3; i++)
    {
        if (e->near)
            sv[i] *= 4.0;
    }
    for (i = 0; i < 3; i++)
    {
        t[i] = (v->m[i][0] * sv[0] + v->m[i][1] * sv[1] + v->m[i][2] * sv[2]) / 4096.0;
        if (fabs(t[i] - v->t[i]) > 16)
            return 0; /* not the model listed */
    }
    PsyX_GTE_SetPreciseTranslation(t[0], t[1], t[2]);
    return 1;
}

/* The models as meshes (flt_main_models.inc). */
enum { MODEL_FT, MODEL_GT, MODEL_LIT };
static int models_native(void);
static void models_begin(void);
static int model_sun;
/* model=remastered: the player's near model drawn for its middle or far
   one, since the start. */
unsigned int alphaville_model_nearer;
static void model_draw(const unsigned char *a, Scratch3F24 *w, int kind, const double *place, int turned);

static void objects_draw(void)
{
    int flash = 0;

    alphaville_aircraft_turned = 0;
    alphaville_aircraft_whole = 0;
    whole_ready = alphaville_model_replay && cam_mode == 2 && cam_target == 0;
    if (!alphaville_cam_turned && !whole_ready)
    {
        objects_game();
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
        objects_game();
        cam_mode = 2;
        aircraft_exhaust();
    }
    else
        objects_game();
    alphaville_aircraft_backs = back_n3 + back_n4 + back_nf + model_backs;
    plr_muzzle_flash->flags |= flash;
    view_ready = 0;
    whole_ready = 0;
}

/* model=remastered: the player's whole model a (its near one) lit by the
   sun (flt_main_models.inc), the light turned into the aircraft's axes as
   obj_draw_all turns it for the model seen from behind: the game's light
   matrix times the aircraft's attitude, here the one the model is drawn
   by. The GTE's rotation is the model's and is left alone. */
static void model_draw_sun(const unsigned char *a, Scratch3F24 *w, const double *place)
{
    const short *sun = gte_light_matrix;
    const PS *ob = (const PS *)obj_table[0];
    MATRIX light, own, saved;
    SVECTOR sv;
    int i, j;

    sv.vx = ob->m.rot.pitch;
    sv.vy = ob->m.rot.yaw;
    sv.vz = ob->m.rot.roll;
    RotMatrixYXZ(&sv, &own);
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            light.m[i][j] = (short)((sun[i * 3] * own.m[0][j] + sun[i * 3 + 1] * own.m[1][j] +
                                     sun[i * 3 + 2] * own.m[2][j]) >> 12);
    gte_ReadLightMatrix(&saved);
    SetLightMatrix(&light);
    model_sun = 1;
    model_draw(a, w, MODEL_GT, place, 0);
    model_sun = 0;
    SetLightMatrix(&saved);
}

/* Counts the player's whole model drawn, for the camera log. */
void mdl_draw_gt(unsigned char *a, Scratch3F24 *w)
{
    double place[3];
    int placed;

    if (whole_ready && a == obj_model_lods[obj_table[0]->lod_slot].lod_near)
        alphaville_aircraft_whole = 1;
    placed = model_precise(w, trace_models, place);
    PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, trace_models++);
    if (!models_native())
    {
        BELLISSIMA(mdl_draw_gt)(a, w);
        return;
    }
    if (alphaville_model_remastered && a == obj_model_lods[obj_table[0]->lod_slot].lod_near)
    {
        model_draw_sun(a, w, placed ? place : NULL);
        return;
    }
    model_draw(a, w, MODEL_GT, placed ? place : NULL, 0);
}

void mdl_draw_ft(unsigned char *a, Scratch3F24 *w)
{
    double place[3];
    int placed = model_precise(w, trace_models, place);

    PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, trace_models++);
    if (!models_native())
    {
        BELLISSIMA(mdl_draw_ft)(a, w);
        return;
    }
    if (alphaville_model_remastered && placed)
    {
        /* model=remastered: the player's aircraft from its near model at
           every distance, lit, where the game changes to its middle and
           far models with their fixed shades 1000 and 3000 units away: at
           its place in the near model's quarter units */
        const ModelLods *t = &obj_model_lods[obj_table[0]->lod_slot];

        if ((a == t->lod_mid || a == t->lod_far) && t->lod_near)
        {
            double near_place[3];
            int i;

            for (i = 0; i < 3; i++)
                near_place[i] = place[i] * 4.0;
            alphaville_model_nearer++;
            model_draw_sun(t->lod_near, w, near_place);
            return;
        }
    }
    model_draw(a, w, MODEL_FT, placed ? place : NULL, 0);
}

/* A part of the aircraft behind it: where obj_set_part_trans puts it,
   without its rounding to a quarter unit (the part's offset turned by the
   controls' deflection), for the part's mesh. */
static double part_place[3];
static int part_placed;

void obj_set_part_trans(int *pos, int *vec, int *out)
{
    MATRIX r;
    int i;

    BELLISSIMA(obj_set_part_trans)(pos, vec, out);
    gte_ReadRotMatrix(&r);
    for (i = 0; i < 3; i++)
        part_place[i] = pos[i] - (r.m[i][0] * (short)vec[0] + r.m[i][1] * (short)vec[1] +
                                  r.m[i][2] * (short)vec[2]) / 4096.0;
    part_placed = 1;
}

void mdl_draw_lit(unsigned char *a, Scratch3F24 *w)
{
    MATRIX saved;
    int turned;

    PsyX_Trace_Object(ALPHAVILLE_TRACE_PLAYER, trace_parts++);
    if (models_native())
    {
        /* the part's place: obj_set_part_trans's, when it is the GTE's
           within its rounding (the body's is whole) */
        int placed = part_placed;
        int i;

        gte_ReadRotMatrix(&saved);
        for (i = 0; i < 3; i++)
            if (fabs(part_place[i] - saved.t[i]) > 1)
                placed = 0;
        part_placed = 0;
        model_draw(a, w, MODEL_LIT, placed ? part_place : NULL, view_ready);
        PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, TRACE_NONE);
        return;
    }
    part_placed = 0;
    turned = view_apply(&saved);
    BELLISSIMA(mdl_draw_lit)(a, w);
    if (turned)
    {
        back_faces(a, w);
        view_restore(&saved);
    }
    PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, TRACE_NONE);
}

int obj_draw_lines(Scratch3F24 *w)
{
    /* the game's are the trace's effects too, with no object of their own */
    PsyX_Trace_Object(ALPHAVILLE_TRACE_EFFECTS, TRACE_NONE);
    if (!effects_native())
        BELLISSIMA(obj_draw_lines)(w);
    else
        effects_rounds(w);
    PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, TRACE_NONE);
    return 0;
}

void obj_draw_sprites(FxSprite *a0, void *a1, Scratch3F24 *w)
{
    PsyX_Trace_Object(ALPHAVILLE_TRACE_EFFECTS, TRACE_NONE);
    if (!effects_native())
        BELLISSIMA(obj_draw_sprites)(a0, a1, w);
    else
        effects_sprites(a0, (const MATRIX *)a1, w);
    PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, TRACE_NONE);
}

void obj_draw_exhaust(PS *o, int k, Scratch3F24 *w)
{
    MATRIX saved;
    int turned;

    if (effects_native())
    {
        effects_exhaust(o, k, w, view_ready);
        return;
    }
    turned = view_apply(&saved);

    if (turned)
    {
        /* the turned translation without view_apply's rounding to a
           quarter unit, for PsyCross's projections: the exhaust stays in
           the nozzles of the aircraft's mesh, which is turned so
           (flt_main_models.inc) */
        double t[3];
        int i;

        for (i = 0; i < 3; i++)
            t[i] = (view_turn.m[i][0] * (double)saved.t[0] + view_turn.m[i][1] * (double)saved.t[1] +
                    view_turn.m[i][2] * (double)saved.t[2]) / 4096.0 + view_turn.t[i];
        PsyX_GTE_SetPreciseTranslation(t[0], t[1], t[2]);
    }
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
   the update left it (fx_spawn.c, cam_follow); and the BIOS's random numbers,
   which the radar's jamming noise draws from, put back after, as are the
   HUD's targeting results (below). The game
   then goes on from what its update left, as with one frame for each (the
   hfr test, docs/testing.md).

   Each frame, the update's and those between, is drawn with the camera,
   the player, the other actors, the shadow and the map's scroll placed
   between their last two poses (the missiles, the gun's rounds, the
   smoke, the explosions and the debris where their own finer state was
   at that time: plr_flight.c, alphaville_fine_place), by the time since
   the update (share, of 4096): the update's own frame shows the pose
   before, the frames after it go on towards the newest, which the next
   update's frame then shows. The picture is so one update behind the
   game, and never shows a place the game did not reach. flt_draw keeps
   the poses as the update leaves them (the camera's once cam_follow has
   run, which it calls itself first), places them for the drawing, and
   puts the newest back after it, so that the game goes on from exactly
   what it left. A pose is placed between only when the two are of the
   same view: the camera's mode and its target (and a replay's view) the
   same, not much further
   apart than an aircraft flies in an update, and turned by less than a
   quarter turn; otherwise, as at a cut (the look back), the newest is
   drawn; a thing, when it is the same at both (things_place). With
   framerate=console, the newest always.

   The HUD (hud_frame) works out some of the game's targeting as it draws:
   for an update's frame it runs with the newest poses
   (alphaville_poses_newest), and a frame between puts what it wrote back
   (flight_between).

   The replays play recorded poses: the flight's replay after a mission
   (flt_phase 0x40) in this frame, the title's demo in its own
   (demo_main.c, demo_frame and demo_draw), each update a frame of the
   recording loaded (demo_replay_load_frame, demo_replay.c) and the camera
   placed from it (demo_replay_camera). They are drawn between the same
   way, through alphaville_frames and alphaville_poses_draw; the frames of
   a recording one after the other are of one piece, its start, its loop
   and the flight's switch to it a cut (poses_continue); the camera's
   views (demo_replay_view) cut when they change; and the things, which
   the recording puts in the slots in the order recorded, are found in the
   frame before by where they were (things_place_replayed). With logic
   steps shorter than the game's (logic_recorded) the next recorded frame
   is read ahead on a copy of what loading it changes (recorded_next), and
   each frame between placed toward it by the logic's part of the game
   step (place_a, place_b; things_place_recorded), so a recording too
   shows the logic's time; the game's step then loads it, checked against
   what was read (recorded_arrived). */

int alphaville_drawing_between;
unsigned int alphaville_flight_updates, alphaville_flight_frames;
/* The most frames between two updates: 32 in all at 960 Hz, a logic step
   of the shortest (ALPHAVILLE_FRAME_SHORTEST, src/game/clock.h). */
#define BETWEEN_MAX 31
/* How many updates were drawn in 1 frame, 2, ... (a development build
   prints it when it quits). */
unsigned int alphaville_flight_spread[BETWEEN_MAX + 1];
/* The share of the frame being drawn (a development build logs it). */
int alphaville_drawn_share = 4096;

extern int alphaville_framerate_display; /* src/game/config.c */
extern int alphaville_logic_display;     /* src/game/config.c */
/* src/platform/settings.h: changes of framerate and logic during play, put in
   effect at a call of the game's frame that begins at a whole step of the
   game's (frames_run). */
extern int alphaville_settings_step_waits(void);
extern void alphaville_settings_step(void);
extern int PsyX_IsVirtualTime(void);

#ifdef ALPHAVILLE_DEVELOPMENT
/* The development build's part (src/game/develop/dat00/flt_main.c). */
static void develop_frame_update(void);
static void develop_frame_logged(void);
static void develop_demo_frame(void);
static void develop_draw_begin(void);
static void develop_draw_end(void);
static void develop_drawn(void);
static void develop_logic_step(void);
static void develop_logic_stepped(int whole);
static void develop_logic_ended(int fine, int ran);
extern int alphaville_develop_draws;
extern int alphaville_develop_dt_num, alphaville_develop_dt_den, alphaville_develop_dt_display;
#endif

/* --- Poses */

#include <math.h>
#include <stddef.h>
#include "clock.h"
#include "frame_report.h"
#include "memory.h"
#include "timed.h"
#include "dat00/hud.h"
#include "dat00/tgt.h"

/* What the drawing reads of the camera and of the player's record from
   its motion on: position and angles, then the matrices built from them.
   The player's record is laid out as the camera from there. */
typedef CamObj Pose;
_Static_assert(offsetof(PS, path_mat) - offsetof(PS, m) == offsetof(CamObj, path_mat),
               "the player's record from its motion laid out as the camera");

#define POSE_PLAYER() ((Pose *)&plr_actor->m)

/* Further apart than this between two updates (a coordinate), a pose is a
   cut: some 30 times what an aircraft flies in one (0x22000 at its cruise
   in mission 1). */
#define POSE_CUT 0x400000

/* Another actor's (obj_table, from 1), a missile's or a gun round's:
   whether it is there and drawn, what tells it from another in its slot
   (an actor's model, a shot's age), its place and its angles. */
typedef struct
{
    int live, which;
    VECTOR pos;
    Angles rot;    /* a gun round's: the line's other end (tail_x, ...) */
} Thing;

#define ACTORS 0x40
#define MISSILES 0x10
#define ROUNDS 64
#define SPRITES 32
#define DEBRIS 0x40

/* A rotation in floating point: a camera's axes in the world, a column
   each, as the game's matrices have them. */
typedef struct
{
    double m[3][3];
} Turn;

typedef struct
{
    Pose camera, game, player; /* the view, the game's camera, the player */
    Turn turn;                 /* the view's rotation without its roundings (camera_float) */
    Turn game_turn;            /* the game's camera's, the same, while the look turns the view */
    double shift[3];           /* the view's place by its rotation, less the game's (camera_shift) */
    int shifted;               /* the view is placed by its rotation, behind the aircraft */
    int mode, target;          /* cam_mode, cam_target */
    int turned;                /* the look's view turned from the game's camera (fx_spawn.c) */
    Thing actors[ACTORS], missiles[MISSILES], rounds[ROUNDS];
    /* the smoke, the explosions and the shadow (which: the age; rot.pitch:
       its step), and the debris (which: the life left; rot.pitch: its
       step): their places */
    Thing sprites[SPRITES], debris[DEBRIS];
    int scroll[2];             /* map_scroll_x, map_scroll_z */
    int replay;                /* the recorded frame the update loaded, plus 1; 0 for none */
    int loops;                 /* demo_loops: a recording started or looped */
    int view;                  /* demo_replay_view, the replay's camera */
} Poses;

/* The recorded frame demo_replay_load_frame loaded since the poses were
   last kept, plus 1 (demo_replay.c). */
extern int alphaville_replay_loaded;

/* Things placed between (a development build counts them, and those drawn
   where they are). */
unsigned int alphaville_things_between, alphaville_things_newest;
/* The same for the smoke, the explosions, the shadow and the debris: one
   is drawn where it is at its first update, having no place before. */
unsigned int alphaville_effects_between, alphaville_effects_newest;
/* Of the things, those in a recording's frames (the replays, the demo). */
unsigned int alphaville_replayed_between, alphaville_replayed_newest;

static Poses poses_last, poses_before;
static int poses_kept;   /* the updates kept, up to 2 */
/* The two the frame being drawn is placed between: the last two, or the
   last and a recording's next (alphaville_poses_recorded). */
static const Poses *place_a = &poses_before, *place_b = &poses_last;
static int share_next = 4096; /* where flt_frame wants the next frame drawn */

/* The amounts per step the clock runs (plr_flight.c): the gun's rounds,
   the missiles, the debris, the smoke and the explosions move by the logic
   step's share of their amounts, and are drawn from that. */
void alphaville_fine_logic(int whole);
void alphaville_fine_kept(void);
void alphaville_fine_unplaced(void);
void alphaville_fine_place(int share, unsigned int *between, unsigned int *newest,
                           unsigned int *effects_between, unsigned int *effects_newest);
void alphaville_fine_put(int placed);
/* The player's aircraft on the clock (plr_flight.c): for a frame, its
   record given the aircraft as the logic has it now, not placed between
   its last two poses; and the camera that follows it, from that
   (fx_spawn.c). */
int alphaville_fine_actors_now(void);
int alphaville_fine_stood(void);
int alphaville_player_place(double *parts);
void alphaville_player_put(int placed);
int alphaville_player_shown(void);
int alphaville_camera_place(double step);
extern double alphaville_look_step;
/* The logic step under way, in game steps (logic_run). */
static double logic_step_length = 1;
/* The logic's steps are shorter than the game's, and the frames show the
   time they come to (logic_run). */
static int logic_fine;
/* The same, the flight's or a recording's: the logic's steps are the
   display's frames or shorter than the game's (a display's step of a whole
   game step, a hitch, is on the clock with the others), read by the
   player's step and the things stepped in finer units (plr_flight.c). */
int alphaville_logic_short;
/* The same, in the flight's replay or the title's demo too: a
   recording's frames drawn toward its next (recorded_next). */
static int logic_recorded;
/* The frame being drawn shows the logic's time with the poses placed
   ahead of the last, along the way from the one before (poses_draw):
   while the player's aircraft is not on the clock. */
int alphaville_poses_ahead;

/* The game's camera while the look turns the view (fx_spawn.c), else the
   camera itself. */
extern int alphaville_cam_turned;
extern CamObj alphaville_cam_game;
extern int alphaville_camera_held; /* fx_spawn.c: cam_follow leaves the camera */

static void things_keep(Poses *p)
{
    int i;

    for (i = 1; i < ACTORS; i++)
    {
        Actor *o = obj_table[i];
        Thing *t = &p->actors[i];

        t->live = o && (o->flags & 0x500) == 0x500;
        if (!t->live)
            continue;
        /* a recording sets the model's entry (lod_slot) alone */
        t->which = p->replay ? o->lod_slot : (o->model << 8) ^ o->lod_slot;
        t->pos = o->m.pos;
        t->rot = o->m.rot;
    }
    for (i = 0; i < MISSILES; i++)
    {
        Missile *b = &wpn_missiles[i];
        Thing *t = &p->missiles[i];

        t->live = (b->flags & 0x100) != 0;
        t->which = b->age;
        t->pos = b->pos;
        t->rot = b->rot;
    }
    for (i = 0; i < ROUNDS; i++)
    {
        Bullet *r = &((Bullet *)wpn_bullets)[i];
        Thing *t = &p->rounds[i];

        t->live = (r->flags & 0x100) != 0;
        t->which = r->age;
        t->pos.vx = r->x;
        t->pos.vy = r->y;
        t->pos.vz = r->z;
        t->rot.pitch = r->tail_x;
        t->rot.yaw = r->tail_y;
        t->rot.roll = r->tail_z;
    }
    for (i = 0; i < SPRITES; i++)
    {
        const FxSprite *r = &((FxSprite *)fx_sprites)[i];
        Thing *t = &p->sprites[i];

        t->live = (r->flags & 0x500) == 0x500;
        t->which = r->age;
        t->rot.pitch = r->age_step;
        t->pos.vx = r->x;
        t->pos.vy = r->y;
        t->pos.vz = r->z;
    }
    for (i = 0; i < DEBRIS; i++)
    {
        const FxDebris *b = &fx_debris[i];
        Thing *t = &p->debris[i];

        t->live = i < fx_debris_count && (b->flags & 0x100) != 0;
        if (!t->live)
            continue;
        t->which = b->life;
        t->rot.pitch = b->rate;
        t->pos.vx = b->x;
        t->pos.vy = b->y;
        t->pos.vz = b->z;
    }
    p->scroll[0] = map_scroll_x;
    p->scroll[1] = map_scroll_z;
}

/* Into *p, the poses as they are now. */
static void poses_take(Poses *p)
{
    p->camera = cam_obj;
    p->game = alphaville_cam_turned ? alphaville_cam_game : cam_obj;
    p->turned = alphaville_cam_turned;
    p->player = *POSE_PLAYER();
    p->mode = cam_mode;
    p->target = cam_target;
    p->loops = demo_loops;
    p->view = demo_replay_view;
    things_keep(p);
}

static void camera_float(Turn *out, Turn *game);
static int camera_shift(const Turn *t, double shift[3]);

/* The poses placed ahead of the last (alphaville_poses_ahead) go on along
   the way from the one before; the game's next step need not: an
   aircraft that stood begins to move, one that eased its turn stops it.
   Where the camera's and the player's aircraft's places were heading at
   the end of the last game step, less where the new one puts them, is
   given back over the game step that begins (ahead_catch), so that the
   picture does not jump by it. */
static int ahead_drawn;                 /* the last frame was placed ahead */
static int ahead_camera_on, ahead_player_on;
static double ahead_catch[2][3];        /* the camera's, the player's */

static int pose_near(const Pose *a, const Pose *b);

static int camera_between(const Poses *a, const Poses *b)
{
    return a->mode == b->mode && a->target == b->target && a->view == b->view && pose_near(&a->camera, &b->camera);
}

static void poses_keep(void)
{
    const Pose *was[2] = { &poses_last.camera, &poses_last.player };
    double heading[2][3] = { { 0 } };
    int k, i, camera = 0, player = 0;

    if (ahead_drawn && poses_kept >= 2)
    {
        camera = camera_between(&poses_before, &poses_last);
        player = pose_near(&poses_before.player, &poses_last.player);
        for (k = 0; k < 2; k++)
        {
            const Pose *a = k ? &poses_before.player : &poses_before.camera;

            for (i = 0; i < 3; i++)
                heading[k][i] = 2.0 * (&was[k]->m.pos.vx)[i] - (&a->m.pos.vx)[i];
        }
    }
    poses_before = poses_last;
    poses_last.replay = alphaville_replay_loaded;
    alphaville_replay_loaded = 0;
    poses_take(&poses_last);
    camera_float(&poses_last.turn, &poses_last.game_turn);
    poses_last.shifted = camera_shift(&poses_last.turn, poses_last.shift);
    if (poses_kept < 2)
        poses_kept++;
    alphaville_fine_kept();

    ahead_camera_on = camera && camera_between(&poses_before, &poses_last);
    ahead_player_on = player && pose_near(&poses_before.player, &poses_last.player);
    for (k = 0; k < 2; k++)
    {
        const Pose *b = k ? &poses_last.player : &poses_last.camera;
        int on = k ? ahead_player_on : ahead_camera_on;

        for (i = 0; i < 3; i++)
        {
            ahead_catch[k][i] = on ? heading[k][i] - (&b->m.pos.vx)[i] : 0;
            if (fabs(ahead_catch[k][i]) >= POSE_CUT / 4)
                on = 0;
        }
        if (!on)
            ahead_catch[k][0] = ahead_catch[k][1] = ahead_catch[k][2] = 0;
    }
}

/* The catch given back by the share of the game step past the last pose
   (share - 4096 of 4096), on the place p. */
static void ahead_give(int k, int share, VECTOR *p)
{
    double rest = 1.0 - (share - 4096) / 4096.0;

    p->vx += (int)lrint(ahead_catch[k][0] * rest);
    p->vy += (int)lrint(ahead_catch[k][1] * rest);
    p->vz += (int)lrint(ahead_catch[k][2] * rest);
}

typedef struct
{
    float w, x, y, z;
} Quat;

static Quat quat_from(const float m[3][3])
{
    Quat q;
    float t = m[0][0] + m[1][1] + m[2][2];

    if (t > 0)
    {
        float s = sqrtf(t + 1) * 2;
        q.w = s / 4;
        q.x = (m[2][1] - m[1][2]) / s;
        q.y = (m[0][2] - m[2][0]) / s;
        q.z = (m[1][0] - m[0][1]) / s;
    }
    else if (m[0][0] > m[1][1] && m[0][0] > m[2][2])
    {
        float s = sqrtf(1 + m[0][0] - m[1][1] - m[2][2]) * 2;
        q.w = (m[2][1] - m[1][2]) / s;
        q.x = s / 4;
        q.y = (m[0][1] + m[1][0]) / s;
        q.z = (m[0][2] + m[2][0]) / s;
    }
    else if (m[1][1] > m[2][2])
    {
        float s = sqrtf(1 + m[1][1] - m[0][0] - m[2][2]) * 2;
        q.w = (m[0][2] - m[2][0]) / s;
        q.x = (m[0][1] + m[1][0]) / s;
        q.y = s / 4;
        q.z = (m[1][2] + m[2][1]) / s;
    }
    else
    {
        float s = sqrtf(1 + m[2][2] - m[0][0] - m[1][1]) * 2;
        q.w = (m[1][0] - m[0][1]) / s;
        q.x = (m[0][2] + m[2][0]) / s;
        q.y = (m[1][2] + m[2][1]) / s;
        q.z = s / 4;
    }
    return q;
}

static void quat_to(Quat q, float m[3][3])
{
    float n = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    float s = n > 0 ? 2 / n : 0;

    m[0][0] = 1 - s * (q.y * q.y + q.z * q.z);
    m[0][1] = s * (q.x * q.y - q.w * q.z);
    m[0][2] = s * (q.x * q.z + q.w * q.y);
    m[1][0] = s * (q.x * q.y + q.w * q.z);
    m[1][1] = 1 - s * (q.x * q.x + q.z * q.z);
    m[1][2] = s * (q.y * q.z - q.w * q.x);
    m[2][0] = s * (q.x * q.z - q.w * q.y);
    m[2][1] = s * (q.y * q.z + q.w * q.x);
    m[2][2] = 1 - s * (q.x * q.x + q.y * q.y);
}

/* The rotation share of the way from a to b, the short way (normalized
   linear interpolation of their quaternions, close enough to a slerp over
   a 30th of a second's turn); the translations in a straight line. Into
   *out and, at four times its scale (the game's int matrices), *wide. */
static void turn_between(const MATRIX *a, const MATRIX *b, int share, MATRIX *out, S36 *wide)
{
    float ma[3][3], mb[3][3], m[3][3], u = share / 4096.0f;
    Quat qa, qb, q;
    int i, j;

    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
        {
            ma[i][j] = a->m[i][j] / 4096.0f;
            mb[i][j] = b->m[i][j] / 4096.0f;
        }
    }
    qa = quat_from(ma);
    qb = quat_from(mb);
    if (qa.w * qb.w + qa.x * qb.x + qa.y * qb.y + qa.z * qb.z < 0)
    {
        qb.w = -qb.w;
        qb.x = -qb.x;
        qb.y = -qb.y;
        qb.z = -qb.z;
    }
    q.w = qa.w + (qb.w - qa.w) * u;
    q.x = qa.x + (qb.x - qa.x) * u;
    q.y = qa.y + (qb.y - qa.y) * u;
    q.z = qa.z + (qb.z - qa.z) * u;
    quat_to(q, m);
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
        {
            out->m[i][j] = (short)lrintf(m[i][j] * 4096);
            if (wide)
                wide->f[i * 3 + j] = (int)lrintf(m[i][j] * 16384);
        }
        out->t[i] = a->t[i] + (int)(((long long)(b->t[i] - a->t[i]) * share) >> 12);
    }
}

static int int_between(int a, int b, int share)
{
    return a + (int)(((long long)b - a) * share >> 12);
}

/* An angle (4096 a turn) the short way round. */
static int angle_between(int a, int b, int share)
{
    int d = b - a;

    d = ((d + 2048) & 4095) - 2048;
    if (share > 4096)
        return ((a + d * share / 4096 + 2048) & 4095) - 2048; /* ahead, as the game keeps it */
    return a + d * share / 4096;
}

static void angles_between(const Angles *a, const Angles *b, int share, Angles *out)
{
    out->pitch = angle_between(a->pitch, b->pitch, share);
    out->yaw = angle_between(a->yaw, b->yaw, share);
    out->roll = angle_between(a->roll, b->roll, share);
}

/* Whether two poses are of the same thing, close enough to draw between:
   not further apart than POSE_CUT, and turned by less than a quarter turn
   (the trace of one's matrix times the other's transpose, 1 + 2 cos of the
   angle between, above 1): the look back is a cut. */
static int pose_near(const Pose *a, const Pose *b)
{
    long long trace = 0;
    int i, j;

    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
            trace += (long long)a->mat.m[i][j] * b->mat.m[i][j];
    }
    return abs(b->m.pos.vx - a->m.pos.vx) < POSE_CUT && abs(b->m.pos.vy - a->m.pos.vy) < POSE_CUT &&
           abs(b->m.pos.vz - a->m.pos.vz) < POSE_CUT && trace > 4096LL * 4096;
}

/* Into *out (the newest pose, as the game left it), its place share of the
   way from a to b. */
static void pose_between(const Pose *a, const Pose *b, int share, Pose *out)
{
    out->m.pos.vx = int_between(a->m.pos.vx, b->m.pos.vx, share);
    out->m.pos.vy = int_between(a->m.pos.vy, b->m.pos.vy, share);
    out->m.pos.vz = int_between(a->m.pos.vz, b->m.pos.vz, share);
    angles_between(&a->m.rot, &b->m.rot, share, &out->m.rot);
    angles_between(&a->m.path, &b->m.path, share, &out->m.path);
    turn_between(&a->mat, &b->mat, share, &out->mat, &out->imat);
    turn_between(&a->path_mat, &b->path_mat, share, &out->path_mat, &out->path_imat);
}

/* Whether a thing is the same at both updates and near enough to draw
   between: there at both, the same model (an actor) or a 30th older (a
   shot), and close, turned by less than a quarter turn. */
static int thing_same(const Thing *a, const Thing *b, int aged)
{
    if (!a->live || !b->live || (aged ? b->which != a->which + 1 : b->which != a->which))
        return 0;
    return abs(b->pos.vx - a->pos.vx) < POSE_CUT && abs(b->pos.vy - a->pos.vy) < POSE_CUT &&
           abs(b->pos.vz - a->pos.vz) < POSE_CUT &&
           abs(((b->rot.pitch - a->rot.pitch + 2048) & 4095) - 2048) < 1024 &&
           abs(((b->rot.yaw - a->rot.yaw + 2048) & 4095) - 2048) < 1024 &&
           abs(((b->rot.roll - a->rot.roll + 2048) & 4095) - 2048) < 1024;
}

static void place_between(const Thing *a, const Thing *b, int share, VECTOR *pos, Angles *rot)
{
    pos->vx = int_between(a->pos.vx, b->pos.vx, share);
    pos->vy = int_between(a->pos.vy, b->pos.vy, share);
    pos->vz = int_between(a->pos.vz, b->pos.vz, share);
    if (rot)
        angles_between(&a->rot, &b->rot, share, rot);
}

/* The map's texture scroll (map_scroll_x, map_scroll_z: kept within
   0x8000 either way), the short way round. */
static int scroll_between(int a, int b, int share)
{
    int d = ((b - a + 0x4000) & 0x7FFF) - 0x4000;

    return a + (int)((long long)d * share >> 12);
}

/* A sprite or a debris piece at two updates: the same one when its age
   went on by its step (the life left, down by it) and it is not far. */
static int effect_same(const Thing *a, const Thing *b, int sign)
{
    return a->live && b->live && b->which == a->which + sign * b->rot.pitch &&
           abs(b->pos.vx - a->pos.vx) < POSE_CUT && abs(b->pos.vy - a->pos.vy) < POSE_CUT &&
           abs(b->pos.vz - a->pos.vz) < POSE_CUT;
}

/* The player's shadow placed between (the flight's). The smoke, the
   explosions and the debris are stepped by the logic's clock and drawn
   from their finer state (plr_flight.c, alphaville_fine_place); the
   shadow is a sprite the game puts under the aircraft each step. */
static void effects_place(const Poses *a, const Poses *b, int share)
{
    VECTOR pos;
    int i;

    for (i = 0; i < SPRITES; i++)
    {
        FxSprite *r = &((FxSprite *)fx_sprites)[i];

        if (!b->sprites[i].live || (r->flags & 0xF) != 3)
            continue;
        if (effect_same(&a->sprites[i], &b->sprites[i], 1))
        {
            place_between(&a->sprites[i], &b->sprites[i], share, &pos, NULL);
            r->x = pos.vx;
            r->y = pos.vy;
            r->z = pos.vz;
            alphaville_effects_between++;
        }
        else
            alphaville_effects_newest++;
    }
}

static void things_place(const Poses *a, const Poses *b, int share)
{
    int i;
    /* the other actors drawn from the logic now, with the player's
       aircraft (plr_flight.c) */
    int now = alphaville_fine_actors_now();

    for (i = 1; i < ACTORS; i++)
    {
        if (!b->actors[i].live || now)
            continue;
        if (thing_same(&a->actors[i], &b->actors[i], 0))
        {
            place_between(&a->actors[i], &b->actors[i], share, &obj_table[i]->m.pos,
                          &obj_table[i]->m.rot);
            alphaville_things_between++;
        }
        else
            alphaville_things_newest++;
    }
    /* the missiles, the rounds, the debris, the smoke and the explosions:
       from their own finer state, a game step behind the logic's
       (plr_flight.c); the player's shadow, which is not stepped there,
       between its two places */
    alphaville_fine_place(share, &alphaville_things_between, &alphaville_things_newest,
                          &alphaville_effects_between, &alphaville_effects_newest);
    effects_place(a, b, share);
    map_scroll_x = scroll_between(a->scroll[0], b->scroll[0], share);
    map_scroll_z = scroll_between(a->scroll[1], b->scroll[1], share);
}

/* --- Things in a recording's frames

   demo_replay_load_frame puts the things a frame recorded in the slots in
   the order they were recorded: one gone (or out of the recording's
   range), those after it move up a slot, and one that comes takes the
   slot another left. It sets an actor's place, attitude and model's entry,
   a missile's place and attitude, a gun round's place and line, and no
   shot's age. So a thing of the frame is the one of the frame before that
   was where it could have come from: an actor of the same model or a
   missile, the nearest within REPLAY_NEAR and turned by less than a
   quarter turn; a gun round, which flies straight along its line
   (tail_x...), the nearest behind it on that line with the same line
   (rounds fired in a stream share it; those level with it or ahead of it
   were fired before it). */

/* Some seven times what an aircraft flies in an update at its cruise */
#define REPLAY_NEAR 0x100000
/* A gun round's step off its line, at most (the sine of the angle) */
#define ROUND_ACROSS 0.05

static int turn_near(const Angles *a, const Angles *b)
{
    return abs(((b->pitch - a->pitch + 2048) & 4095) - 2048) < 1024 &&
           abs(((b->yaw - a->yaw + 2048) & 4095) - 2048) < 1024 &&
           abs(((b->roll - a->roll + 2048) & 4095) - 2048) < 1024;
}

/* The slot of from[] (n of them) whose thing t was in the frame before, or
   -1. */
static int replayed_found(const Thing *from, int n, int first, const Thing *t)
{
    int best = -1, j;
    int nearest = REPLAY_NEAR;

    for (j = first; j < n; j++)
    {
        const Thing *s = &from[j];
        int d;

        if (!s->live || s->which != t->which || !turn_near(&s->rot, &t->rot))
            continue;
        d = abs(t->pos.vx - s->pos.vx);
        if (d < abs(t->pos.vy - s->pos.vy))
            d = abs(t->pos.vy - s->pos.vy);
        if (d < abs(t->pos.vz - s->pos.vz))
            d = abs(t->pos.vz - s->pos.vz);
        if (d < nearest)
        {
            nearest = d;
            best = j;
        }
    }
    return best;
}

/* The slot of from[] whose round t was in the frame before (ahead 0: the
   nearest behind t on its line), or will be in the frame after (ahead 1:
   the nearest ahead of it), or -1. */
static int round_found(const Thing *from, const Thing *t, int ahead)
{
    int best = -1, j;
    double nearest = POSE_CUT;

    for (j = 0; j < ROUNDS; j++)
    {
        const Thing *s = &from[j];
        double d[3], l[3], along, dd, ll, across;

        if (!s->live || s->rot.pitch != t->rot.pitch || s->rot.yaw != t->rot.yaw ||
            s->rot.roll != t->rot.roll)
            continue;
        d[0] = (double)t->pos.vx - s->pos.vx;
        d[1] = (double)t->pos.vy - s->pos.vy;
        d[2] = (double)t->pos.vz - s->pos.vz;
        l[0] = s->rot.pitch;
        l[1] = s->rot.yaw;
        l[2] = s->rot.roll;
        along = d[0] * l[0] + d[1] * l[1] + d[2] * l[2];
        if (ahead)
            along = -along;
        dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        ll = l[0] * l[0] + l[1] * l[1] + l[2] * l[2];
        if (along <= 0 || ll == 0)
            continue;
        /* the square of the sine of the angle between, from the cross
           product: |d x l|^2 = |d|^2 |l|^2 - (d.l)^2 */
        across = (dd * ll - along * along) / (dd * ll);
        if (across > ROUND_ACROSS * ROUND_ACROSS || sqrt(dd) >= nearest)
            continue;
        nearest = sqrt(dd);
        best = j;
    }
    return best;
}

static void things_place_replayed(const Poses *a, const Poses *b, int share)
{
    int i, j;

    for (i = 1; i < ACTORS; i++)
    {
        if (!b->actors[i].live)
            continue;
        j = replayed_found(a->actors, ACTORS, 1, &b->actors[i]);
        if (j >= 0)
        {
            place_between(&a->actors[j], &b->actors[i], share, &obj_table[i]->m.pos,
                          &obj_table[i]->m.rot);
            alphaville_things_between++;
        }
        else
            alphaville_things_newest++;
    }
    for (i = 0; i < MISSILES; i++)
    {
        if (!b->missiles[i].live)
            continue;
        j = replayed_found(a->missiles, MISSILES, 0, &b->missiles[i]);
        if (j >= 0)
        {
            place_between(&a->missiles[j], &b->missiles[i], share, &wpn_missiles[i].pos,
                          &wpn_missiles[i].rot);
            alphaville_things_between++;
        }
        else
            alphaville_things_newest++;
    }
    for (i = 0; i < ROUNDS; i++)
    {
        Bullet *r = &((Bullet *)wpn_bullets)[i];
        VECTOR pos;

        if (!b->rounds[i].live)
            continue;
        j = round_found(a->rounds, &b->rounds[i], 0);
        if (j >= 0)
        {
            place_between(&a->rounds[j], &b->rounds[i], share, &pos, NULL);
            r->x = pos.vx;
            r->y = pos.vy;
            r->z = pos.vz;
            alphaville_things_between++;
        }
        else
            alphaville_things_newest++;
    }
    /* the sprites and the debris, which a recording's frame steps: from
       their own finer state (plr_flight.c) */
    alphaville_fine_place(share, &alphaville_things_between, &alphaville_things_newest,
                          &alphaville_effects_between, &alphaville_effects_newest);
    map_scroll_x = scroll_between(a->scroll[0], b->scroll[0], share);
    map_scroll_z = scroll_between(a->scroll[1], b->scroll[1], share);
}

/* --- A recording's next frame

   The replay after a mission and the title's demo play a recording, a
   frame of it each game step (demo_replay_load_frame), the camera placed
   from it (demo_replay_camera): what the next game step will load is in
   the recording already. With logic steps shorter than the game's the
   frames are drawn at the logic's time, between the frame the last game
   step loaded and the next, read ahead (recorded_next), not a game step
   behind between the last two. The next frame's poses: the player's
   aircraft from its first record; the other actors, the missiles and the
   gun's rounds from theirs, in the slots the loader would give them; the
   camera as demo_replay_camera makes it from that aircraft, run on the
   game's state with all it changes put back; and the map's scroll as the
   game's frame moves it after. The game's state stays the console's.
   Where the next game step does not go on so (the recording's loop, a
   view the player picks in the flight's replay) the frames before it
   head toward the frame read, and the game step's frame shows the newest,
   a cut, as before. */

/* The things of the frame before (a) placed share of the way to those
   of the next (b): each slot of a, which the game draws now, toward the
   thing of b it becomes (replayed_found, and round_found the other way),
   or where it is when none. */
static void things_place_recorded(const Poses *a, const Poses *b, int share)
{
    int i, j;

    for (i = 1; i < ACTORS; i++)
    {
        if (!a->actors[i].live)
            continue;
        j = replayed_found(b->actors, ACTORS, 1, &a->actors[i]);
        if (j >= 0)
        {
            place_between(&a->actors[i], &b->actors[j], share, &obj_table[i]->m.pos,
                          &obj_table[i]->m.rot);
            alphaville_things_between++;
        }
        else
            alphaville_things_newest++;
    }
    for (i = 0; i < MISSILES; i++)
    {
        if (!a->missiles[i].live)
            continue;
        j = replayed_found(b->missiles, MISSILES, 0, &a->missiles[i]);
        if (j >= 0)
        {
            place_between(&a->missiles[i], &b->missiles[j], share, &wpn_missiles[i].pos,
                          &wpn_missiles[i].rot);
            alphaville_things_between++;
        }
        else
            alphaville_things_newest++;
    }
    for (i = 0; i < ROUNDS; i++)
    {
        Bullet *r = &((Bullet *)wpn_bullets)[i];
        VECTOR pos;

        if (!a->rounds[i].live)
            continue;
        j = round_found(b->rounds, &a->rounds[i], 1);
        if (j >= 0)
        {
            place_between(&a->rounds[i], &b->rounds[j], share, &pos, NULL);
            r->x = pos.vx;
            r->y = pos.vy;
            r->z = pos.vz;
            alphaville_things_between++;
        }
        else
            alphaville_things_newest++;
    }
    /* the sprites and the debris, from their own finer state, now */
    alphaville_fine_place(share, &alphaville_things_between, &alphaville_things_newest,
                          &alphaville_effects_between, &alphaville_effects_newest);
    map_scroll_x = scroll_between(a->scroll[0], b->scroll[0], share);
    map_scroll_z = scroll_between(a->scroll[1], b->scroll[1], share);
}

static Poses poses_next;
static int next_read; /* poses_next holds the next frame, for poses_last */
static int next_wanted; /* the frames are to show the recording at the logic's time */
/* The frame being drawn is placed between poses_last and poses_next. */
int alphaville_poses_recorded;
/* Frames so placed; the next frames read whose game step then loaded the
   same poses (the camera, the player's aircraft, the scroll), and those
   it did not (a cut). */
unsigned int alphaville_recorded_frames, alphaville_recorded_arrived, alphaville_recorded_off;

static int pose_same(const Pose *a, const Pose *b)
{
    return a->m.pos.vx == b->m.pos.vx && a->m.pos.vy == b->m.pos.vy && a->m.pos.vz == b->m.pos.vz &&
           a->m.rot.pitch == b->m.rot.pitch && a->m.rot.yaw == b->m.rot.yaw && a->m.rot.roll == b->m.rot.roll;
}

/* The game step that loaded poses_last against the frame read for it. */
static void recorded_arrived(void)
{
    if (!next_read)
        return;
    next_read = 0;
    if (poses_last.replay == poses_next.replay && pose_same(&poses_last.camera, &poses_next.camera) &&
        pose_same(&poses_last.player, &poses_next.player) && poses_last.scroll[0] == poses_next.scroll[0] &&
        poses_last.scroll[1] == poses_next.scroll[1])
        alphaville_recorded_arrived++;
    else
        alphaville_recorded_off++;
}

/* The scratchpad, as one value. */
typedef struct
{
    unsigned char b[ALPHAVILLE_SCRATCHPAD_SIZE];
} ScratchKept;

/* Into poses_next, the recording's next frame after poses_last (whose
   game step has just loaded its frame and moved demo_replay_frame on), as
   the next game step will load it; 0 for none (the recording loops). */
static int recorded_next(void)
{
    static PS player_kept;
    static CamObj camera_kept;
    static ScratchKept scratch_kept;
    MATRIX gte_kept;
    const Rec24 *r;
    PS *s = plr_actor;
    int frame = demo_replay_frame, f = frame, view = demo_replay_view, view_prev = demo_replay_view_prev;
    int angle = cam_circle_angle, radius = cam_circle_radius, height = cam_circle_height;
    int pressed = pad_pressed, n0 = 1, n3 = 0, n4 = 0, i, n, z;
    SVECTOR sv;
    VECTOR v;

    if (f >= replay_frames || f < 0)
        f = 0;
    if (f == replay_start || !replay_fx_buf || replay_fx_per_frame <= 0)
        return 0;
    poses_next = poses_last;
    poses_next.replay = f + 1;
    r = (const Rec24 *)(replay_fx_buf + f * replay_fx_per_frame * 24);
    n = (unsigned short)r->d & 0x3F;
    for (i = 1; i < ACTORS; i++)
        poses_next.actors[i].live = 0;
    for (i = 0; i < MISSILES; i++)
        poses_next.missiles[i].live = 0;
    for (i = 0; i < ROUNDS; i++)
        poses_next.rounds[i].live = 0;
    /* the things, as demo_replay_load_frame puts them in the slots; what
       is not in a recording's records (a missile's age) is the slot's */
    for (i = 1; i < n; i++)
    {
        const Rec24 *q = &r[i];
        Thing *t = NULL;

        switch (q->w0 & 0xF)
        {
        case 0:
            if (n0 < ACTORS)
            {
                t = &poses_next.actors[n0++];
                t->live = (q->w0 & 0x500) == 0x500;
                t->which = q->d;
            }
            break;
        case 3:
            if (n3 < MISSILES)
            {
                t = &poses_next.missiles[n3++];
                t->live = (q->w0 & 0x100) != 0;
            }
            break;
        case 4:
            if (n4 < ROUNDS)
            {
                t = &poses_next.rounds[n4++];
                t->live = (q->w0 & 0x100) != 0;
            }
            break;
        }
        if (!t)
            continue;
        t->pos.vx = q->x;
        t->pos.vy = q->y;
        t->pos.vz = q->z;
        t->rot.pitch = q->a;
        t->rot.yaw = q->b;
        t->rot.roll = q->c;
    }

    /* the player's aircraft and the camera: the game's own, run on its
       state, which is put back */
    player_kept = *s;
    camera_kept = cam_obj;
    scratch_kept = *(ScratchKept *)alphaville_scratchpad;
    gte_ReadRotMatrix(&gte_kept);
    s->flags = r->w0;
    s->m.rot.pitch = r->a;
    s->m.rot.yaw = r->b;
    s->m.rot.roll = r->c;
    s->m.pos.vx = r->x;
    s->m.pos.vy = r->y;
    s->m.pos.vz = r->z;
    mat_from_angles(&s->m.rot.pitch, s->imat.f, (short *)&s->mat);
    if (sys_mode == 5)
        demo_replay_view = ((unsigned short)r->d >> 8) & 3;
    pad_pressed = 0;
    demo_replay_frame = f;
    demo_replay_camera();
    poses_next.camera = cam_obj;
    poses_next.game = cam_obj;
    poses_next.turned = 0;
    poses_next.player = *POSE_PLAYER();
    poses_next.view = demo_replay_view;
    camera_float(&poses_next.turn, &poses_next.game_turn);
    poses_next.shifted = camera_shift(&poses_next.turn, poses_next.shift);
    /* the map's scroll, as the frame moves it after (flt_frame, demo_frame) */
    SetRotMatrix(&s->mat);
    z = 0x200 - (abs(cam_obj.m.pos.vy + 0x3A98000) >> 16);
    if (z < 0x40)
        z = 0x40;
    sv.vx = sv.vy = 0;
    sv.vz = (short)(z << 3);
    ApplyRotMatrix(&sv, &v);
    poses_next.scroll[0] = (poses_last.scroll[0] - (v.vx >> 3)) % 0x8000;
    poses_next.scroll[1] = (poses_last.scroll[1] - (v.vz >> 3)) % 0x8000;

    *s = player_kept;
    cam_obj = camera_kept;
    *(ScratchKept *)alphaville_scratchpad = scratch_kept;
    SetRotMatrix(&gte_kept);
    SetTransMatrix(&gte_kept);
    demo_replay_frame = frame;
    demo_replay_view = view;
    demo_replay_view_prev = view_prev;
    cam_circle_angle = angle;
    cam_circle_radius = radius;
    cam_circle_height = height;
    pad_pressed = pressed;
    return 1;
}

/* Whether two updates are of one piece: both the flight's, or both of a
   recording and its frames one after the other (after the last, the
   first: the recording is a ring). A recording's start and its loop
   (demo_replay_clear, which counts demo_loops), and the flight's switch to
   it or from it, are cuts: the newest are drawn. */
static int poses_continue(const Poses *a, const Poses *b)
{
    if (a->loops != b->loops || !a->replay != !b->replay)
        return 0;
    return !b->replay || b->replay == a->replay + 1 || b->replay == 1;
}

static void things_restore(const Poses *b)
{
    int i;

    for (i = 1; i < ACTORS; i++)
    {
        if (!b->actors[i].live)
            continue;
        obj_table[i]->m.pos = b->actors[i].pos;
        obj_table[i]->m.rot = b->actors[i].rot;
    }
    for (i = 0; i < MISSILES; i++)
    {
        if (!b->missiles[i].live)
            continue;
        wpn_missiles[i].pos = b->missiles[i].pos;
        wpn_missiles[i].rot = b->missiles[i].rot;
    }
    for (i = 0; i < ROUNDS; i++)
    {
        Bullet *r = &((Bullet *)wpn_bullets)[i];

        if (!b->rounds[i].live)
            continue;
        r->x = b->rounds[i].pos.vx;
        r->y = b->rounds[i].pos.vy;
        r->z = b->rounds[i].pos.vz;
    }
    for (i = 0; i < SPRITES; i++)
    {
        FxSprite *r = &((FxSprite *)fx_sprites)[i];

        if (!b->sprites[i].live)
            continue;
        r->x = b->sprites[i].pos.vx;
        r->y = b->sprites[i].pos.vy;
        r->z = b->sprites[i].pos.vz;
    }
    for (i = 0; i < DEBRIS; i++)
    {
        FxDebris *d = &fx_debris[i];

        if (!b->debris[i].live)
            continue;
        d->x = b->debris[i].pos.vx;
        d->y = b->debris[i].pos.vy;
        d->z = b->debris[i].pos.vz;
    }
    map_scroll_x = b->scroll[0];
    map_scroll_z = b->scroll[1];
}

/* What placing the camera's angles between two updates drops of them, in
   their units (4096 a turn): the sky, drawn from the angles, moves by most
   of a pixel for each (sky_precise). 0 when the camera is not placed. */
static double cam_pitch_part, cam_yaw_part, cam_roll_part;
static int camera_placed; /* the camera is placed between two updates, this frame */

static double angle_part(int a, int b, int share, int placed)
{
    int d = ((b - a + 2048) & 4095) - 2048;

    return a + (double)d * share / 4096.0 - placed;
}

/* --- The camera in floating point (docs/native-3d.md)

   The game makes the camera's matrix from three whole angles, 4096 to a
   turn (mat_from_angles: its sines to 14 bits, the matrix cut to 12): a
   step of an angle is 0.6 of a pixel in the middle of the screen, and the
   matrix's own rounding a tenth. Everything the camera shows moves by
   those, a different fraction each update. Behind the angles there is
   often more: the player's attitude is a matrix the game turns a step at
   a time (mat_rotate_local) and takes the angles from, rounded, for the
   camera to be made of again; a camera that looks at something has its
   angles from two places (vec_local_angles).

   For the meshes (vertices=native) the camera's rotation is kept beside
   the game's, in floating point, from what the game's is made of
   (camera_float, at each update), and placed between two updates without
   being rounded (turn_place). The game's camera, its angles and matrices,
   and all it reads of them are untouched: each mesh's vertex, worked out
   in the camera's space from the game's matrix (flt_main_ground.inc and
   the others), is turned by what is between the two (camera_fix), and so
   are the sky's angles' fractions (sky_precise) and the target boxes'
   places (hud_targets.c). */

/* The rotation of the angles, 4096 a turn, with their fractions: the
   game's order (mat_from_angles, RotMatrixYXZ), about y by the yaw, x by
   the pitch, z by the roll. */
static void turn_from_angles(double pitch, double yaw, double roll, Turn *out)
{
    const double k = 6.283185307179586 / 4096.0;
    const double sp = sin(pitch * k), cp = cos(pitch * k), sy = sin(yaw * k), cy = cos(yaw * k);
    const double sr = sin(roll * k), cr = cos(roll * k);

    out->m[0][0] = cy * cr + sy * sp * sr;
    out->m[0][1] = -cy * sr + sy * sp * cr;
    out->m[0][2] = sy * cp;
    out->m[1][0] = cp * sr;
    out->m[1][1] = cp * cr;
    out->m[1][2] = -sp;
    out->m[2][0] = -sy * cr + cy * sp * sr;
    out->m[2][1] = sy * sr + cy * sp * cr;
    out->m[2][2] = cy * cp;
}

/* The rotation nearest a matrix of the game's (f, its nine numbers, one
   being unit): its third column's direction, the second square to it, the
   first square to both. */
static void turn_from_ints(const int *f, Turn *out)
{
    double x[3], y[3], z[3], d, n;
    int i;

    for (i = 0; i < 3; i++)
    {
        y[i] = f[i * 3 + 1];
        z[i] = f[i * 3 + 2];
    }
    n = sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    for (i = 0; i < 3; i++)
        z[i] /= n;
    d = y[0] * z[0] + y[1] * z[1] + y[2] * z[2];
    for (i = 0; i < 3; i++)
        y[i] -= d * z[i];
    n = sqrt(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]);
    for (i = 0; i < 3; i++)
        y[i] /= n;
    x[0] = y[1] * z[2] - y[2] * z[1];
    x[1] = y[2] * z[0] - y[0] * z[2];
    x[2] = y[0] * z[1] - y[1] * z[0];
    /* the game's matrices are rotations (determinant 1): the first column
       is the other two's cross product, which the one given confirms */
    if (x[0] * f[0] + x[1] * f[3] + x[2] * f[6] < 0)
    {
        for (i = 0; i < 3; i++)
            x[i] = -x[i];
    }
    for (i = 0; i < 3; i++)
    {
        out->m[i][0] = x[i];
        out->m[i][1] = y[i];
        out->m[i][2] = z[i];
    }
}

static void turn_from_matrix(const MATRIX *m, Turn *out)
{
    int f[9], i;

    for (i = 0; i < 9; i++)
        f[i] = m->m[i / 3][i % 3];
    turn_from_ints(f, out);
}

/* How far a rotation is from the game's matrix: the largest difference of
   their numbers, in the matrix's 4096ths. */
static double turn_apart(const Turn *t, const MATRIX *m)
{
    double most = 0;
    int i, j;

    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
        {
            double d = fabs(t->m[i][j] * 4096.0 - m->m[i][j]);

            if (most < d)
                most = d;
        }
    }
    return most;
}

static void turn_times(const Turn *a, const Turn *b, Turn *out)
{
    Turn r;
    int i, j;

    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            r.m[i][j] = a->m[i][0] * b->m[0][j] + a->m[i][1] * b->m[1][j] + a->m[i][2] * b->m[2][j];
    *out = r;
}

/* The rotation u of the way from a to b, the short way, as turn_between's
   but in doubles and not rounded. */
static void turn_place(const Turn *a, const Turn *b, double u, Turn *out)
{
    double qa[4], qb[4], q[4], n, s;
    const Turn *t = a;
    double *o = qa;
    int k;

    for (k = 0; k < 2; k++, t = b, o = qb)
    {
        const double (*m)[3] = t->m;
        const double tr = m[0][0] + m[1][1] + m[2][2];

        if (tr > 0)
        {
            s = sqrt(tr + 1) * 2;
            o[0] = s / 4;
            o[1] = (m[2][1] - m[1][2]) / s;
            o[2] = (m[0][2] - m[2][0]) / s;
            o[3] = (m[1][0] - m[0][1]) / s;
        }
        else if (m[0][0] > m[1][1] && m[0][0] > m[2][2])
        {
            s = sqrt(1 + m[0][0] - m[1][1] - m[2][2]) * 2;
            o[0] = (m[2][1] - m[1][2]) / s;
            o[1] = s / 4;
            o[2] = (m[0][1] + m[1][0]) / s;
            o[3] = (m[0][2] + m[2][0]) / s;
        }
        else if (m[1][1] > m[2][2])
        {
            s = sqrt(1 + m[1][1] - m[0][0] - m[2][2]) * 2;
            o[0] = (m[0][2] - m[2][0]) / s;
            o[1] = (m[0][1] + m[1][0]) / s;
            o[2] = s / 4;
            o[3] = (m[1][2] + m[2][1]) / s;
        }
        else
        {
            s = sqrt(1 + m[2][2] - m[0][0] - m[1][1]) * 2;
            o[0] = (m[1][0] - m[0][1]) / s;
            o[1] = (m[0][2] + m[2][0]) / s;
            o[2] = (m[1][2] + m[2][1]) / s;
            o[3] = s / 4;
        }
    }
    if (qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3] < 0)
    {
        for (k = 0; k < 4; k++)
            qb[k] = -qb[k];
    }
    for (k = 0; k < 4; k++)
        q[k] = qa[k] + (qb[k] - qa[k]) * u;
    n = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    s = n > 0 ? 2 / n : 0;
    out->m[0][0] = 1 - s * (q[2] * q[2] + q[3] * q[3]);
    out->m[0][1] = s * (q[1] * q[2] - q[0] * q[3]);
    out->m[0][2] = s * (q[1] * q[3] + q[0] * q[2]);
    out->m[1][0] = s * (q[1] * q[2] + q[0] * q[3]);
    out->m[1][1] = 1 - s * (q[1] * q[1] + q[3] * q[3]);
    out->m[1][2] = s * (q[2] * q[3] - q[0] * q[1]);
    out->m[2][0] = s * (q[1] * q[3] - q[0] * q[2]);
    out->m[2][1] = s * (q[2] * q[3] + q[0] * q[1]);
    out->m[2][2] = 1 - s * (q[1] * q[1] + q[2] * q[2]);
}

/* How far, in the matrix's 4096ths, a rotation in floating point may be
   from the game's matrix and still be the same camera's: the matrix made
   of whole angles is within 3 of the angles' own (its sines' table, its
   cut to 12 bits); the angles taken from a matrix or from two places are
   within a step or two, 6.3 each. Further, it is another camera (one the
   port does not know how the game made), and the game's own is drawn. */
#define TURN_EXACT 3.0
#define TURN_SAME 24.0

/* The cameras kept in floating point since the start, by what they were
   made of: 0 the game's matrix as it is (not known otherwise), 1 its
   whole angles, 2 the player's attitude, 3 the direction between two
   places, 4 the look's turn of one of the others; and the frames drawn
   with the game's own for being too far from it (a development build
   says them when it quits). */
unsigned int alphaville_camera_made[5], alphaville_camera_far;
/* And the updates whose camera's place was put by that rotation
   (camera_shift). */
unsigned int alphaville_camera_shifted;

extern int alphaville_look_free;    /* fx_spawn.c */
extern double alphaville_look_turn[2];

/* The angles (pitch and yaw, 4096 a turn, with their fractions) of the
   direction from a place to another, as vec_local_angles gives them
   whole for a level frame. */
static void angles_toward(const VECTOR *from, const VECTOR *to, double *pitch, double *yaw)
{
    const double k = 4096.0 / 6.283185307179586;
    const double x = (double)to->vx - from->vx, y = (double)to->vy - from->vy, z = (double)to->vz - from->vz;

    *yaw = atan2(x, z) * k;
    *pitch = -atan2(y, sqrt(x * x + z * z)) * k;
}

static double angle_apart(double a, int b)
{
    double d = fmod(a - b, 4096.0);

    if (d > 2048.0)
        d -= 4096.0;
    if (d < -2048.0)
        d += 4096.0;
    return d;
}

/* Whether n ints at a and at b are the same. */
static int ints_same(const void *a, const void *b, int n)
{
    const int *x = a, *y = b;
    int i;

    for (i = 0; i < n; i++)
        if (x[i] != y[i])
            return 0;
    return 1;
}

/* The rotation of camera c without the game's roundings, from what the
   game made it of; following: it is the camera cam_follow put for the
   flight (c the game's, before the look turns it). What it was made of is
   told by the result's being the game's matrix within its roundings, not
   by which of the game's functions ran:
   - the player's attitude, when the camera has the player's angles (the
     cockpit and the view from behind, cam_follow) and the player's matrix
     is not made of them: it is the matrix the game turns each step
     (plr_update_matrices), the angles taken from it;
   - the direction from the camera or the player to the camera's target,
     the player or the point the camera circles, when the camera is level
     and its whole angles are that direction's (the kill camera, the
     replays' and the sequences' cameras: vec_local_angles);
   - else the whole angles themselves, when the matrix is made of them;
   - else the matrix. */
static int camera_true(const CamObj *c, int following, Turn *out)
{
    const PS *p = plr_actor;
    Turn t;

    turn_from_angles(c->m.rot.pitch, c->m.rot.yaw, c->m.rot.roll, &t);
    if (turn_apart(&t, &c->mat) > TURN_EXACT)
    {
        turn_from_matrix(&c->mat, out);
        return 0;
    }
    if (following && p && ints_same(&c->m.rot, &p->m.rot, 3) && !ints_same(&c->imat, &p->imat, 9))
    {
        Turn own;

        turn_from_ints(p->imat.f, &own);
        if (turn_apart(&own, &c->mat) <= TURN_SAME)
        {
            *out = own;
            return 2;
        }
    }
    if (c->m.rot.roll == 0 && !following)
    {
        const Actor *o = (unsigned int)cam_target < 0x40 ? obj_table[cam_target] : NULL;
        const VECTOR *from[2], *to[3];
        int i, j, n = 0;

        from[0] = &c->m.pos;
        from[1] = p ? &p->m.pos : NULL;
        if (o)
            to[n++] = &o->m.pos;
        if (p)
            to[n++] = &p->m.pos;
        to[n++] = &c->m.vel;
        for (i = 0; i < 2; i++)
        {
            for (j = 0; from[i] && j < n; j++)
            {
                double pitch, yaw;

                if (from[i] == to[j] || ints_same(from[i], to[j], 3))
                    continue;
                angles_toward(from[i], to[j], &pitch, &yaw);
                if (fabs(angle_apart(pitch, c->m.rot.pitch)) <= 1.5 && fabs(angle_apart(yaw, c->m.rot.yaw)) <= 1.5)
                {
                    turn_from_angles(pitch, yaw, 0, out);
                    return 3;
                }
            }
        }
    }
    *out = t;
    return 1;
}

/* The look's turn of the game's camera's rotation game (fx_spawn.c): by the
   free look's pitch and yaw, then to the target view by its share; 0 when
   neither turns it this frame. */
int alphaville_look_target_turn(const double base[3][3], double out[3][3]);

static int camera_look(const Turn *game, Turn *out)
{
    Turn base = *game, look;

    if (alphaville_look_free)
    {
        turn_from_angles(alphaville_look_turn[0], alphaville_look_turn[1], 0, &look);
        turn_times(game, &look, &base);
    }
    if (alphaville_look_target_turn(base.m, out->m))
        return 1;
    *out = base;
    return alphaville_look_free;
}

/* The view's rotation without the game's roundings, as the update leaves
   the camera (poses_keep), and the game's camera's (the same but while
   the look turns the view). The look's free turn of the game's camera
   (fx_spawn.c) is that turn of the game's camera's; its other views (the
   target's, and the way there) are made in the game's whole numbers, and
   are the matrix they made. */
static void camera_float(Turn *out, Turn *game)
{
    const int flight = (cam_mode == 1 || cam_mode == 2) && cam_target == 0;
    int made;

    if (!alphaville_cam_turned)
    {
        made = camera_true(&cam_obj, flight, out);
        *game = *out;
    }
    else
    {
        camera_true(&alphaville_cam_game, flight, game);
        if (camera_look(game, out))
            made = 4;
        else
        {
            turn_from_matrix(&cam_obj.mat, out);
            made = 0;
        }
    }
    if (turn_apart(out, &cam_obj.mat) > TURN_SAME)
    {
        turn_from_matrix(&cam_obj.mat, out);
        made = 0;
    }
    alphaville_camera_made[made]++;
}

/* Where the camera would be by its rotation t without the roundings,
   less where the game put it, in the world (4096 a unit), into shift;
   whether it is so placed. Behind an aircraft (cam_mode 2: cam_follow,
   and the look's turn of it, fx_spawn.c) the camera is put at a set offset
   in its own space from the aircraft, the offset turned by a matrix made
   of the whole angles and rounded to half a unit. With the rotation in
   floating point the place is the offset turned by that: the player's
   aircraft, which the game draws at that offset in the camera's space and
   not from its place (obj_draw_all), is then where the world has it. The
   offset is the one it is drawn at (the game halves it and doubles it
   again, dropping a quarter unit when odd). Told, as the rotation is, by
   its being the game's place within the roundings. */
static int camera_shift(const Turn *t, double shift[3])
{
    const Actor *q = (unsigned int)cam_target < 0x40 ? obj_table[cam_target] : NULL;
    double s[3];
    int i;

    shift[0] = shift[1] = shift[2] = 0;
    if (cam_mode != 2 || !q)
        return 0;
    s[0] = 0;
    s[1] = cam_target == 0 ? plr_actor->part_ofs[0][1] / 2.0 : 0x20;
    s[2] = cam_target == 0 ? plr_actor->part_ofs[0][2] / 2.0 : 0x12C;
    for (i = 0; i < 3; i++)
    {
        const double at = (double)(&q->m.pos.vx)[i] -
                          (t->m[i][0] * s[0] + t->m[i][1] * s[1] + t->m[i][2] * s[2]) * 2048.0;

        shift[i] = at - (&cam_obj.m.pos.vx)[i];
    }
    /* the game's is within a half unit's rounding, and what the whole
       angles turn the offset by */
    if (fabs(shift[0]) > 3 * 2048 || fabs(shift[1]) > 3 * 2048 || fabs(shift[2]) > 3 * 2048)
    {
        shift[0] = shift[1] = shift[2] = 0;
        return 0;
    }
    alphaville_camera_shifted++;
    return 1;
}

/* The frame's: what turns a place in the camera's space as the game's
   matrix has it (cam_obj.mat, as the frame is drawn) into the place the
   camera's rotation in floating point gives; and that matrix, which the
   fix is for. camera_fixed: there is one, this frame. */
static int camera_fixed;
static double camera_fix_m[3][3], camera_fix_t[3];
static MATRIX camera_fix_of;

extern int alphaville_vertices_native; /* src/game/config.c */
#ifdef ALPHAVILLE_DEVELOPMENT
/* --camera-game (docs/release.md): the meshes drawn by the game's camera,
   its matrix in 4096ths, for the tests that compare the two. */
extern int alphaville_develop_camera_game;
#endif

/* A place in the camera's space by the game's matrix and the game's place
   of the camera, in units of which there are per to the world's unit (1
   in units, 4 in a near model's quarter units): by the camera's rotation
   without its roundings, from the camera's place by that rotation. */
static void camera_fix(double v[3], double per)
{
    double x, y, z;

    if (!camera_fixed)
        return;
    x = v[0];
    y = v[1];
    z = v[2];
    v[0] = camera_fix_m[0][0] * x + camera_fix_m[0][1] * y + camera_fix_m[0][2] * z + camera_fix_t[0] * per;
    v[1] = camera_fix_m[1][0] * x + camera_fix_m[1][1] * y + camera_fix_m[1][2] * z + camera_fix_t[1] * per;
    v[2] = camera_fix_m[2][0] * x + camera_fix_m[2][1] * y + camera_fix_m[2][2] * z + camera_fix_t[2] * per;
}

/* The player's aircraft behind the camera (cam_mode 2, cam_target 0),
   which the game draws in its camera's space at a set place
   (camera_attach_0: obj_draw_all), not from where it is: a place of its
   in the game's camera's space, in quarter units, into the view's. The
   view not turned, the camera's rotation is the aircraft's attitude and
   its place that offset behind it (camera_shift), and the aircraft is
   where the game draws it. The look turning the view (fx_spawn.c), it is
   turned about its place by what is between the game's camera's rotation
   and the view's, both in floating point, to where the view has its
   place: the offset again while the view is placed by its rotation, else
   the player's place less the view's. */
static double camera_attach_m[3][3], camera_attach_0[3], camera_attach_at[3];
/* While the look turns the view: what turns a direction in the game's
   camera's space into the view's, the frame's rotations in floating point
   (camera_fix_set), for the HUD's middle (hud_init.c). */
static int camera_view_turned;
static double camera_view_m[3][3];

static void camera_attach(double v[3])
{
    double d[3];
    int i;

    for (i = 0; i < 3; i++)
        d[i] = v[i] - camera_attach_0[i];
    for (i = 0; i < 3; i++)
        v[i] = camera_attach_at[i] + camera_attach_m[i][0] * d[0] + camera_attach_m[i][1] * d[1] +
               camera_attach_m[i][2] * d[2];
}

/* The frame's turn from the game's camera's space into the view's while
   the look turns the view, in floating point, as the frame is drawn (the
   HUD's middle, hud_init.c); 0 when the frame has no rotation in floating
   point (vertices=console) or the view is not turned. */
int alphaville_camera_view_turn(double m[3][3])
{
    int i, j;

    if (!camera_fixed || !camera_view_turned)
        return 0;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            m[i][j] = camera_view_m[i][j];
    return 1;
}

/* The same for the HUD (hud_targets.c): a place in the space of camera c,
   when c is the camera the frame is drawn with. */
void alphaville_camera_fix(const CamObj *c, double v[3], double per)
{
    int i;

    if (!camera_fixed)
        return;
    for (i = 0; i < 9; i++)
        if (c->mat.m[i / 3][i % 3] != camera_fix_of.m[i / 3][i % 3])
            return;
    camera_fix(v, per);
}

/* The frame's own camera in floating point, when the camera is placed
   from the player's aircraft on the clock (poses_place) and not between
   two updates' cameras: its rotation, the game's camera's (before the
   look turns it), and its place by the rotation (camera_shift). The
   aircraft's attitude is its matrix in 16384ths, made for the frame from
   the logic's own rotation (plr_flight.c). */
static int camera_own, camera_own_shifted;
static Turn camera_own_turn, camera_own_game;
static double camera_own_shift[3];

static void camera_own_set(void)
{
    const int flight = (cam_mode == 1 || cam_mode == 2) && cam_target == 0;
    int made = 2;

    if (!flight)
        camera_float(&camera_own_turn, &camera_own_game);
    else
    {
        turn_from_ints(alphaville_cam_turned ? alphaville_cam_game.imat.f : cam_obj.imat.f, &camera_own_game);
        camera_own_turn = camera_own_game;
        if (alphaville_cam_turned && camera_look(&camera_own_game, &camera_own_turn))
            made = 4;
        else if (alphaville_cam_turned)
        {
            turn_from_matrix(&cam_obj.mat, &camera_own_turn);
            made = 0;
        }
        if (turn_apart(&camera_own_turn, &cam_obj.mat) > TURN_SAME)
        {
            turn_from_matrix(&cam_obj.mat, &camera_own_turn);
            made = 0;
        }
        alphaville_camera_made[made]++;
    }
    camera_own_shifted = camera_shift(&camera_own_turn, camera_own_shift);
    camera_own = 1;
}

/* The frame's fix, the camera placed for it in cam_obj: its rotation in
   floating point is the newest update's, or share of the way from the
   one before when the camera is placed between them. The fix is that
   rotation, world to camera (its transpose), times the inverse of the
   game's matrix's, so that a place worked out with the game's matrix is
   exactly the one the rotation gives; less the camera's shift (its place
   by the rotation less the game's, placed between as the rotation is),
   turned into the camera's space. The sky's angles' fractions follow
   (cam_pitch_part and the others): what the rotation is from the frame's
   whole angles, in each angle's steps. */
static void camera_fix_set(int placed, int share)
{
    const MATRIX *g = &cam_obj.mat;
    Turn f, a, e;
    double w[3][3], inv[3][3], det, c[3][3], d[3], part[3];
    int i, j, k;

    camera_fixed = 0;
    if (!alphaville_vertices_native || !poses_kept)
        return;
#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_camera_game)
        return;
#endif
    if (camera_own)
        f = camera_own_turn;
    else if (placed)
        turn_place(&place_a->turn, &place_b->turn, share / 4096.0, &f);
    else
        f = poses_last.turn;
    if (turn_apart(&f, g) > TURN_SAME)
    {
        alphaville_camera_far++;
        return;
    }
    /* world to camera by the game's matrix: its transpose */
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            w[i][j] = g->m[j][i] / 4096.0;
    det = w[0][0] * (w[1][1] * w[2][2] - w[1][2] * w[2][1]) - w[0][1] * (w[1][0] * w[2][2] - w[1][2] * w[2][0]) +
          w[0][2] * (w[1][0] * w[2][1] - w[1][1] * w[2][0]);
    if (!(fabs(det) > 0.5))
        return;
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
        {
            const int i1 = (i + 1) % 3, i2 = (i + 2) % 3, j1 = (j + 1) % 3, j2 = (j + 2) % 3;

            inv[j][i] = (w[i1][j1] * w[i2][j2] - w[i1][j2] * w[i2][j1]) / det;
        }
    }
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            camera_fix_m[i][j] = f.m[0][i] * inv[0][j] + f.m[1][i] * inv[1][j] + f.m[2][i] * inv[2][j];
    for (i = 0; i < 3; i++)
    {
        const double *sa = place_a->shift, *sb = place_b->shift;
        double sh[3];

        for (j = 0; j < 3; j++)
            sh[j] = camera_own ? camera_own_shift[j] : placed ? sa[j] + (sb[j] - sa[j]) * share / 4096.0 : sb[j];
        camera_fix_t[i] = -(f.m[0][i] * sh[0] + f.m[1][i] * sh[1] + f.m[2][i] * sh[2]) / 4096.0;
    }
    camera_fix_of = *g;
    camera_fixed = 1;

    /* the aircraft behind the camera (camera_attach) */
    {
        const int turned = alphaville_cam_turned && cam_mode == 2 && cam_target == 0;
        const int shifted = camera_own ? camera_own_shifted : place_b->shifted && (!placed || place_a->shifted);
        const PS *ob = plr_actor;
        Turn game;

        camera_attach_0[0] = 0;
        camera_attach_0[1] = ob ? ob->part_ofs[0][1] : 0;
        camera_attach_0[2] = ob ? ob->part_ofs[0][2] : 0;
        if (camera_own)
            game = camera_own_game;
        else if (placed)
            turn_place(&place_a->game_turn, &place_b->game_turn, share / 4096.0, &game);
        else
            game = poses_last.game_turn;
        for (i = 0; i < 3; i++)
        {
            for (j = 0; j < 3; j++)
                camera_attach_m[i][j] = !turned ? (i == j) : f.m[0][i] * game.m[0][j] + f.m[1][i] * game.m[1][j] +
                                                             f.m[2][i] * game.m[2][j];
            if (turned && !shifted && ob)
                camera_attach_at[i] = (f.m[0][i] * ((double)ob->m.pos.vx - cam_obj.m.pos.vx) +
                                       f.m[1][i] * ((double)ob->m.pos.vy - cam_obj.m.pos.vy) +
                                       f.m[2][i] * ((double)ob->m.pos.vz - cam_obj.m.pos.vz)) / 1024.0;
            else
                camera_attach_at[i] = camera_attach_0[i];
        }
        camera_view_turned = alphaville_cam_turned;
        for (i = 0; i < 3; i++)
            for (j = 0; j < 3; j++)
                camera_view_m[i][j] = f.m[0][i] * game.m[0][j] + f.m[1][i] * game.m[1][j] + f.m[2][i] * game.m[2][j];
    }

    /* The angles' fractions: the small turn e from the whole angles'
       rotation a to f (f = e a), as a sum of the turns a step of each
       angle makes (the columns c, found by taking the step). */
    turn_from_angles(cam_obj.m.rot.pitch, cam_obj.m.rot.yaw, cam_obj.m.rot.roll, &a);
    for (k = -1; k < 3; k++)
    {
        Turn b;
        double *o = k < 0 ? d : c[k];

        if (k < 0)
            b = f;
        else
            turn_from_angles(cam_obj.m.rot.pitch + (k == 0), cam_obj.m.rot.yaw + (k == 1),
                             cam_obj.m.rot.roll + (k == 2), &b);
        /* e = b a^T, its turn's vector from its skew part */
        for (i = 0; i < 3; i++)
            for (j = 0; j < 3; j++)
                e.m[i][j] = b.m[i][0] * a.m[j][0] + b.m[i][1] * a.m[j][1] + b.m[i][2] * a.m[j][2];
        o[0] = (e.m[2][1] - e.m[1][2]) / 2;
        o[1] = (e.m[0][2] - e.m[2][0]) / 2;
        o[2] = (e.m[1][0] - e.m[0][1]) / 2;
    }
    /* d = c[0] pitch + c[1] yaw + c[2] roll, by Cramer's rule */
    det = c[0][0] * (c[1][1] * c[2][2] - c[1][2] * c[2][1]) - c[1][0] * (c[0][1] * c[2][2] - c[0][2] * c[2][1]) +
          c[2][0] * (c[0][1] * c[1][2] - c[0][2] * c[1][1]);
    if (!(fabs(det) > 1e-12))
        return;
    for (k = 0; k < 3; k++)
    {
        const double *x = k == 0 ? d : c[0], *y = k == 1 ? d : c[1], *z = k == 2 ? d : c[2];

        part[k] = (x[0] * (y[1] * z[2] - y[2] * z[1]) - y[0] * (x[1] * z[2] - x[2] * z[1]) +
                   z[0] * (x[1] * y[2] - x[2] * y[1])) / det;
    }
    /* near straight up or down the yaw and the roll turn about the same
       line, and their parts are not small: the angles' own are kept */
    if (fabs(part[0]) > 4 || fabs(part[1]) > 4 || fabs(part[2]) > 4)
        return;
    cam_pitch_part = part[0];
    cam_yaw_part = part[1];
    cam_roll_part = part[2];
}

/* The camera, the player and the other things placed for the frame (0
   when the newest are drawn as they are).

   With the player's aircraft on the clock (plr_flight.c: logic steps
   shorter than the game's, while the player flies) the aircraft is the
   logic's own of this logic step, and the camera that follows it is
   placed from it (fx_spawn.c), not between two poses a game step behind; the
   look goes on by the logic step with it. The other actors are still
   placed between their last two poses. */
static int poses_place(int share)
{
    const Poses *a = place_a, *b = place_b;
    double parts[3];
    int player, follows;

    cam_pitch_part = cam_yaw_part = cam_roll_part = 0;
    camera_placed = 0;
    camera_own = 0;
    alphaville_fine_unplaced();
    if (share >= (alphaville_poses_ahead ? 8192 : 4096) || poses_kept < 2 || !poses_continue(a, b))
        return 0;
    player = !b->replay && alphaville_player_place(parts);
    follows = player && cam_mode;
    if (!follows && camera_between(a, b))
    {
        pose_between(&a->camera, &b->camera, share, &cam_obj);
        if (alphaville_poses_ahead)
            ahead_give(0, share, &cam_obj.m.pos);
        camera_placed = 1;
        cam_pitch_part = angle_part(a->camera.m.rot.pitch, b->camera.m.rot.pitch, share, cam_obj.m.rot.pitch);
        cam_yaw_part = angle_part(a->camera.m.rot.yaw, b->camera.m.rot.yaw, share, cam_obj.m.rot.yaw);
        cam_roll_part = angle_part(a->camera.m.rot.roll, b->camera.m.rot.roll, share, cam_obj.m.rot.roll);
        if (b->turned)
        {
            pose_between(&a->game, &b->game, share, &alphaville_cam_game);
            if (alphaville_poses_ahead)
                ahead_give(0, share, &alphaville_cam_game.m.pos);
            alphaville_cam_view = cam_obj;
        }
    }
    if (!player && pose_near(&a->player, &b->player))
    {
        pose_between(&a->player, &b->player, share, POSE_PLAYER());
        if (alphaville_poses_ahead)
            ahead_give(1, share, &POSE_PLAYER()->m.pos);
    }
    if (b->replay)
    {
        unsigned int between = alphaville_things_between, newest = alphaville_things_newest;

        if (alphaville_poses_recorded)
            things_place_recorded(a, b, share);
        else
            things_place_replayed(a, b, share);
        alphaville_replayed_between += alphaville_things_between - between;
        alphaville_replayed_newest += alphaville_things_newest - newest;
    }
    else
        things_place(a, b, share);
    if (follows)
    {
        /* from the records as placed; an update's frame moved the look
           already, with the game's camera (poses_draw) */
        if (alphaville_camera_place(alphaville_drawing_between ? logic_step_length : 0))
        {
            cam_pitch_part = parts[0];
            cam_yaw_part = parts[1];
            cam_roll_part = parts[2];
        }
        camera_own_set();
    }
    return 1;
}

/* The poses *from put back (taken by poses_take). */
static void poses_put(const Poses *from)
{
    cam_obj = from->camera;
    if (from->turned)
    {
        alphaville_cam_game = from->game;
        alphaville_cam_view = cam_obj;
    }
    *POSE_PLAYER() = from->player;
    alphaville_player_put(from != &poses_last);
    things_restore(from);
    alphaville_fine_put(from != &poses_last);
}

#ifdef ALPHAVILLE_DEVELOPMENT
static int poses_placed_for_log; /* the frame just drawn had its poses placed (--log others) */
#endif

/* Whether the poses are placed for the frame being drawn, and those placed
   while the newest are back (alphaville_poses_newest). */
static int poses_placed;
static Poses poses_drawn;

/* The game's HUD (hud_init.c, hud_frame) runs as the game draws, and for its
   update's frame it is also the game's: it picks and locks targets from
   where they are, warns of the ground. It runs then with the newest poses
   (1), and the frame's put back after (0); its drawings that show the
   poses put the frame's back meanwhile (alphaville_poses_frame): the
   target boxes, the radar and the map (hud_targets.c, hud_draw.c), and the
   readouts' angles (hud_msg.c). Whether the HUD runs so, with the frame's poses elsewhere: */
int alphaville_poses_hud_newest(void)
{
    return poses_placed && !alphaville_drawing_between;
}

void alphaville_poses_newest(int on);

/* Within the HUD (1), the frame's poses for a drawing, then (0) the newest
   back, and the camera the HUD had: the turned view's HUD gives the game's
   own camera to the game's HUD (hud_init.c). */
static CamObj hud_camera;

void alphaville_poses_frame(int on)
{
    if (!alphaville_poses_hud_newest())
        return;
    if (on)
    {
        hud_camera = cam_obj;
        alphaville_poses_newest(0);
    }
    else
    {
        alphaville_poses_newest(1);
        cam_obj = hud_camera;
    }
}

void alphaville_poses_newest(int on)
{
    if (!poses_placed || alphaville_drawing_between)
        return;
    if (on)
    {
        poses_take(&poses_drawn);
        poses_put(&poses_last);
    }
    else
        poses_put(&poses_drawn);
}

/* The newest poses back, as the game left them; and the player's shadow
   where flt_draw puts it from them. */
static void poses_restore(void)
{
    int *p = (int *)plr_actor;
    int *s = plr_shadow;

    poses_put(&poses_last);
    if (p[0] & 0x400)
    {
        s[1] = p[9];
        s[3] = p[11];
    }
}

/* A frame's drawing, the flight's (flt_draw) or the demo's (demo_draw,
   with flight 0): for an update's frame the camera moved by the game
   (cam_follow, which flt_draw calls first) and the poses kept; then placed
   for this frame, drawn, and the newest put back. */
static void poses_draw(void (*draw)(void), int flight)
{
    int placed, share;

#ifdef ALPHAVILLE_DEVELOPMENT
    develop_draw_begin();
#endif
    alphaville_frame_cost_game(1);
    if (!alphaville_drawing_between)
    {
        /* with the player's aircraft on the clock the look goes on by the
           logic step, in every frame (poses_place); else by the game's */
        alphaville_look_step = flight && alphaville_player_shown() ? logic_step_length : 1;
        if (flight && cam_mode)
            cam_follow();
        alphaville_look_step = 1;
        poses_keep();
        recorded_arrived();
        /* the replay after a mission and the title's demo, their cameras
           the recording's (demo_replay_camera) */
        next_wanted = logic_recorded && poses_last.replay && (!flight || flt_phase == 0x40);
        next_read = next_wanted && recorded_next();
    }
    else if (poses_kept)
    {
        /* the look's view as cam_follow turned it for the update (fx_spawn.c;
           the HUD, which draws the turned view's, clears it each frame):
           the aircraft behind the camera and the HUD drawn in it */
        alphaville_cam_turned = poses_last.turned;
    }
    alphaville_drawn_share = share_next;
    /* at the logic's time: the poses a share of the way past the last
       (with the player's aircraft on the clock, it and the camera are
       placed from the logic, poses_place) */
    alphaville_poses_ahead = flight && logic_fine && !alphaville_player_shown() && poses_kept >= 2 &&
                             !poses_last.replay && !alphaville_fine_stood();
    share = alphaville_poses_ahead ? share_next + 4096 : share_next;
    /* a recording at the logic's time: between its last frame and the
       next */
    alphaville_poses_recorded = next_read && logic_recorded && share_next < 4096;
    place_a = alphaville_poses_recorded ? &poses_last : &poses_before;
    place_b = alphaville_poses_recorded ? &poses_next : &poses_last;
    /* with no next frame (the recording loops) the last stands: between
       the last two would step back */
    placed = next_wanted && !alphaville_poses_recorded ? (poses_place(4096), 0) : poses_place(share);
    if (!placed)
    {
        alphaville_poses_recorded = 0;
        place_a = &poses_before;
        place_b = &poses_last;
    }
    alphaville_recorded_frames += alphaville_poses_recorded;
    ahead_drawn = alphaville_poses_ahead && placed;
    camera_fix_set(camera_placed, share);
    /* cam_follow has run: flt_draw's own call leaves the camera so. */
    alphaville_camera_held = 1;
    poses_placed = placed;
    alphaville_trace_scene((int)alphaville_flight_frames, alphaville_drawing_between, share_next);
    draw();
    PsyX_Trace_Object(0, 0);
    camera_fixed = 0;
    poses_placed = 0;
    alphaville_camera_held = 0;
#ifdef ALPHAVILLE_DEVELOPMENT
    poses_placed_for_log = placed;
    develop_drawn();
#endif
    if (placed)
        poses_restore();
    alphaville_frame_cost_game(0);
#ifdef ALPHAVILLE_DEVELOPMENT
    develop_draw_end();
#endif
}

static int flight_draw_arg;

static void flight_draw(void)
{
    BELLISSIMA(flt_draw)(flight_draw_arg);
}

void flt_draw(int a)
{
    flight_draw_arg = a;
    poses_draw(flight_draw, 1);
}

void alphaville_poses_draw(void (*draw)(void))
{
    poses_draw(draw, 0);
}

/* --- Frames */

/* What the HUD works out as it draws, which the game reads (paused too):
   the player's targeting record (its target's grade, the bearing to it),
   how far the target is from the sight on the screen (plr_flight.c reads
   it), the map's turn; and the timers of a storm's lightning, which
   sky_draw counts in frames drawn. A frame between puts them back. */
#define TARGETS_KEPT 0x40
static TgtRecord targets_kept[TARGETS_KEPT];

void alphaville_hud_lock_keep(int put); /* hud_targets.c: the seeker and the lock */

static void flight_between(void)
{
    int paused = sys_paused;
    int pressed = pad_pressed;
    int repeat = pad_raw_repeat;
    unsigned int seed = psx_rand_seed();
    int screen_dist = hud_target_screen_dist;
    int map_angle = hud_map_angle;
    /* the storms' lightning and thunder (sky_draw): counted by frames drawn */
    int flash = sky_flash_timer, thunder = sky_thunder_timer;
    int targets = tgt_records ? (int)flt_placement_count + 2 : 0;
    int k;

    if (targets > TARGETS_KEPT)
        targets = TARGETS_KEPT;
    for (k = 0; k < targets; k++)
        targets_kept[k] = tgt_records[k];

    alphaville_hud_lock_keep(0);
    if (paused == 0)
        sys_paused = 2;
    pad_pressed = 0;
    pad_raw_repeat = 0;
    BELLISSIMA(flt_frame)();
    alphaville_hud_lock_keep(1);
    sys_paused = paused;
    pad_pressed = pressed;
    pad_raw_repeat = repeat;
    psx_srand(seed);
    hud_target_screen_dist = screen_dist;
    hud_map_angle = map_angle;
    sky_flash_timer = flash;
    sky_thunder_timer = thunder;
    for (k = 0; k < targets; k++)
        tgt_records[k] = targets_kept[k];
}

/* The demo's frames (demo_main.c) are logged as the flight's are. */
static int frames_demo;

/* --- The logic's steps

   logic=display (docs/architecture.md, "The clock"): the logic is stepped
   once a frame drawn, each step dt game steps long (30ths of a second), by
   the logic's clock (src/game/clock.h). The game's own step, which holds
   everything not yet made a function of dt, runs in the logic step that
   completes a game step, and counts it there (sys_frame_count,
   flt_phase_time, plr_stage_time, the whole parts of the clock's times);
   the other logic steps draw a frame between, at the clock's fraction, as
   framerate=display draws them. With dt 1 each logic step is the game's
   frame, as the console's.

   The step's length is the time the display's frame took (frame.c,
   alphaville_frame_step); under virtual time a half; a development
   build's --logic-dt fixes it. */
unsigned int alphaville_logic_steps;
/* Calls of the game's frame whose logic steps ran no game step (the gate
   below told wrong, or 32 steps came to none); the game reads the
   controls and steps its sound once a call, as once a game step. */
unsigned int alphaville_logic_idle;
/* The game steps a logic step longer than the game's completed past its
   first: each is run by a call of its own (logic_run). */
static int logic_owed;

/* The display's step for the next logic step, taken at the end of the one
   before, once its frame is shown (logic_next): so that the gate below,
   which ends a call of the game's frame before a logic step that will
   complete a game step, knows that step's length, not the last one's. */
static int next_num, next_den, next_set;

/* The step's length; 0 when the logic is the console's. *interpolated:
   whether the frames show the poses between the last two game steps.
   *varies: whether it is the display's, each frame its own. */
static int logic_dt(int *num, int *den, int *interpolated, int *varies)
{
    *varies = 0;
#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_draws)
        return 0; /* --draws counts the frames itself */
    if (alphaville_develop_dt_num)
    {
        *num = alphaville_develop_dt_num;
        *den = alphaville_develop_dt_den;
        *interpolated = *num < *den;
        alphaville_frame_paced(!PsyX_IsVirtualTime() && *interpolated);
        return 1;
    }
    if (alphaville_develop_dt_display)
    {
        /* the display's frames, their times the development build's */
        *varies = 1;
        alphaville_frame_paced(!PsyX_IsVirtualTime());
    }
    else
#endif
    {
        if (!alphaville_logic_display)
        {
            next_set = 0;
            return 0;
        }
        *interpolated = 1;
        if (PsyX_IsVirtualTime())
        {
            *num = 1;
            *den = 2;
            return 1;
        }
        *varies = 1;
        alphaville_frame_paced(1);
    }
    if (next_set)
    {
        *num = next_num;
        *den = next_den;
        next_set = 0;
    }
    else
        alphaville_frame_step(num, den);
    /* a display of 30 a second or slower shows each game step as it is */
    *interpolated = 30 * 64 < *den;
    return 1;
}

/* A logic step whose length is the display's has ended, its frame shown:
   the next one's length is the time since the last was taken. */
static void logic_next(void)
{
    alphaville_frame_step(&next_num, &next_den);
    next_set = 1;
}

/* What the clock runs (src/game/timed.h; docs/architecture.md, "What the
   clock runs"): the systems moved from the game's step to the logic's, each
   by its unit's replacement, which does what belongs to the times open in
   this logic step and keeps the game's step from doing it again. Called
   before a logic step's frame and after its game step. */
void alphaville_track_timed(void); /* ai_script.c */

static void timed_run(void)
{
    alphaville_track_timed();
    alphaville_timed_close();
}

static void timed_before(int whole)
{
    int counts[ALPHAVILLE_TIMED_COUNTS];

    counts[ALPHAVILLE_TIMED_MODE] = sys_frame_count;
    counts[ALPHAVILLE_TIMED_PHASE] = flt_phase_time;
    counts[ALPHAVILLE_TIMED_STAGE] = plr_stage_time;
    alphaville_timed_before(counts, whole, sys_paused != 0);
    timed_run();
    alphaville_fine_logic(whole);
}

static void timed_after(void)
{
    int counts[ALPHAVILLE_TIMED_COUNTS];

    counts[ALPHAVILLE_TIMED_MODE] = sys_frame_count;
    counts[ALPHAVILLE_TIMED_PHASE] = flt_phase_time;
    counts[ALPHAVILLE_TIMED_STAGE] = plr_stage_time;
    alphaville_timed_after(counts);
    timed_run();
}

/* The controls for every logic step (docs/architecture.md, "The player
   on the clock"). The game reads them before each call of its frame; the
   logic steps of the call after its first read them again here, each for
   itself, in the flight, with steps shorter than the game's: the player's
   aircraft takes them in that logic step (plr_flight.c). A button newly
   pressed in a logic step that runs no game step (pad_pressed, which
   fires a missile, picks a target, pauses) is kept for the game's next
   step, so that a press shorter than a game step is not lost. */
extern int alphaville_pad_between; /* pad_read.c */
static int pressed_owed;

static void input_between(void)
{
    alphaville_pad_between = 1;
    pad_read();
    alphaville_pad_between = 0;
}

/* The logic steps of one call of the game's frame: the one that completes
   a game step and runs it (frame), then those that complete none, each a
   frame between (between), up to the next that will: the game reads the
   controls before each call, for its step, and each logic step after
   reads them for itself. 0 when the logic is the console's. */
static int logic_run(void (*frame)(void), void (*between)(void))
{
    int num, den, interpolated, varies, whole, steps = 0, ran = 0;
    int gate_num, gate_den; /* the next step's length, for the gate */

    if (logic_owed)
    {
        /* the rest of a long step: the game's steps one after the other */
        logic_owed--;
        pad_pressed |= pressed_owed;
        pressed_owed = 0;
        share_next = 4096;
#ifdef ALPHAVILLE_DEVELOPMENT
        develop_logic_step();
#endif
        frame();
        alphaville_flight_updates++;
        alphaville_flight_frames++;
        alphaville_flight_spread[0]++;
#ifdef ALPHAVILLE_DEVELOPMENT
        develop_logic_stepped(1);
        develop_frame_logged();
#endif
        return 1;
    }
    do
    {
        if (!logic_dt(&num, &den, &interpolated, &varies))
            return 0;
        gate_num = num;
        gate_den = den;
        /* A change of framerate or logic waits for the clock at a whole
           step of the game's: this call's first step, which completes one,
           ends there, and the call with it (frames_run). And a call's first
           step that would complete none (the flight's first, the clock
           where the last flight left it; the gate below sees to the
           others) ends at the next whole time: the game reads the controls
           and steps its sound once a call, so that every call runs its
           step, as on the console. */
        if (steps == 0 && (alphaville_settings_step_waits() || !alphaville_clock_whole(num, den)))
        {
            int past, parts;

            alphaville_clock_past(&past, &parts);
            if (past)
            {
                num = parts - past;
                den = parts;
            }
            else if (num < den)
                num = den; /* at a whole time: a step of one */
        }
        if (steps > 0 && !frames_demo && (num < den || varies))
            input_between();
        whole = alphaville_clock_begin(num, den);
        logic_step_length = (double)num / den;
        alphaville_logic_short = (num < den || varies) && interpolated;
        logic_fine = alphaville_logic_short && !frames_demo;
        logic_recorded = alphaville_logic_short;
        alphaville_logic_steps++;
#ifdef ALPHAVILLE_DEVELOPMENT
        develop_logic_step();
#endif
        /* The frame shows the poses at the clock's fraction past the game
           step before the last, one behind, as the frames between do. */
        share_next = interpolated ? alphaville_clock_share(4096) : 4096;
        timed_before(whole);
        if (whole)
        {
            pad_pressed |= pressed_owed;
            pressed_owed = 0;
            frame();
            timed_after();
            alphaville_flight_updates++;
            ran = 1;
        }
        else
        {
            if (!frames_demo)
                pressed_owed |= pad_pressed;
            alphaville_drawing_between = 1;
            if (PsyX_IsVirtualTime())
                alphaville_frame_unwaited(1);
            between();
            alphaville_frame_unwaited(0);
            alphaville_drawing_between = 0;
        }
        alphaville_flight_frames++;
#ifdef ALPHAVILLE_DEVELOPMENT
        develop_logic_stepped(whole ? 1 : 0);
        if (whole)
            develop_frame_logged();
#endif
        alphaville_clock_end();
#ifdef ALPHAVILLE_DEVELOPMENT
        develop_logic_ended(alphaville_logic_short, whole > 0);
#endif
        steps++;
        if (varies)
        {
            logic_next();
            gate_num = next_num;
            gate_den = next_den;
        }
        /* by the next step's length (the display's, as just taken; else
           this one's, as given), it completes a game step: it begins the
           next call */
    } while (whole < 2 && !alphaville_clock_whole(gate_num, gate_den) && steps <= BETWEEN_MAX &&
             !(ran && alphaville_settings_step_waits()));
    logic_owed = whole > 1 ? whole - 1 : 0;
    if (ran)
        alphaville_flight_spread[steps - 1]++;
    else
        alphaville_logic_idle++;
    alphaville_frame_paced(0);
    return 1;
}

/* An update's frame (frame: the game's, which updates and draws), then the
   frames between before the next (between: the game's frame drawn as when
   paused, with what it changes put back). */
static void frames_run(void (*frame)(void), void (*between)(void))
{
    int counted = 0; /* the frames for each update, by count; 0 by the clock */
    int i = 1, share;

    if (!logic_owed && alphaville_settings_step_waits())
    {
        int past, parts;

        alphaville_clock_past(&past, &parts);
        if (!past)
            alphaville_settings_step();
    }
    if (logic_run(frame, between))
        return;
#ifdef ALPHAVILLE_DEVELOPMENT
    counted = alphaville_develop_draws;
#endif
    if (!counted && alphaville_framerate_display && PsyX_IsVirtualTime())
        counted = 2;
    alphaville_frame_paced(alphaville_framerate_display && !counted);
    /* The update's frame shows the pose before it, when frames between
       follow. */
    share_next = counted > 1 || (!counted && alphaville_framerate_display) ? 0 : 4096;
    /* The console's logic: each of the game's steps is a logic step of 1. */
    logic_fine = 0;
    logic_recorded = 0;
    alphaville_logic_short = 0;
    alphaville_clock_begin(1, 1);
    alphaville_logic_steps++;
#ifdef ALPHAVILLE_DEVELOPMENT
    develop_logic_step();
#endif
    timed_before(1);
    frame();
    timed_after();
    alphaville_flight_updates++;
    alphaville_flight_frames++;
#ifdef ALPHAVILLE_DEVELOPMENT
    develop_logic_stepped(1);
    develop_frame_logged();
#endif
    alphaville_clock_end();
    alphaville_drawing_between = 1;
    if (counted)
    {
        alphaville_frame_unwaited(1);
        for (; i < counted; i++)
        {
            share_next = i * 4096 / counted;
            between();
            alphaville_flight_frames++;
        }
        alphaville_frame_unwaited(0);
    }
    else if (alphaville_framerate_display)
    {
        for (; i <= BETWEEN_MAX && alphaville_frame_between(i == 1, &share); i++)
        {
            share_next = share;
            between();
            alphaville_flight_frames++;
        }
    }
    alphaville_drawing_between = 0;
    alphaville_flight_spread[i - 1]++;
    alphaville_frame_paced(0);
}

void flt_frame(void)
{
#ifdef ALPHAVILLE_DEVELOPMENT
    develop_frame_update();
#endif
    frames_demo = 0;
    frames_run(BELLISSIMA(flt_frame), flight_between);
}

void alphaville_demo_frames(void (*frame)(void), void (*between)(void))
{
    frames_demo = 1;
#ifdef ALPHAVILLE_DEVELOPMENT
    develop_demo_frame();
#endif
    frames_run(frame, between);
}

/* --- The sky between the console's pixels

   sky_draw places the sky flat on the screen, not through the GTE's
   projection: its bands' corners turned by the camera's roll
   (ApplyRotMatrix), moved up and down by its pitch and height and the
   horizon's band along by its heading, each rounded to the console's
   pixel. In a window larger than the console's picture the sky moved in
   steps of those pixels, and with frames drawn between the game's
   (framerate=display), where it moves a fraction of one, it stepped on
   some frames and not on others. Each corner it placed is worked out
   again without the rounding, and given to PsyCross's table of where
   vertices fall between pixels (vertices=precise; PsyX_Subpixel_Place),
   as the GTE's projections are, still flat (a wide view widens the sky
   as before): the packets keep the console's pixels. */

void PsyX_Subpixel_Place(short sx, short sy, float x, float y); /* PsyCross */
void PsyX_Subpixel_PlaceWide(short sx, short sy, float x, float y);
int PsyX_GetWideMargin(void);
int PsyX_GetTallMargin(void);

static MATRIX sky_turn;
static double sky_m[2][2]; /* the same, without its rounding (sky_turn_precise) */

/* A corner the game turned from (vx, vy) and placed at (dx, dy) from it,
   with the fractions of vx and vy it rounded: stored where the game's
   packet has it. */
static void sky_at(int vx, double x_part, int vy, double y_part, int dx, int dy)
{
    SVECTOR v;
    VECTOR o;
    double fx = vx + x_part, fy = vy + y_part;

    v.vx = (short)vx;
    v.vy = (short)vy;
    v.vz = 0;
    ApplyRotMatrix(&v, &o);
    PsyX_Subpixel_Place((short)(o.vx + dx), (short)(o.vy + dy),
                        (float)(sky_m[0][0] * fx + sky_m[0][1] * fy + dx),
                        (float)(sky_m[1][0] * fx + sky_m[1][1] * fy + dy));
}

/* The shaded band's and the fog's rows reach 0xCD to either side of the
   middle, turned by the roll: past the console's corners at any roll. A
   wide view moved a flat shape's corners past the display straight out by
   the margins, which turns a turned band's edges toward level (more the
   wider the window: at 3:1 to half their slope), and a corner the roll had
   brought inside the display stayed there, the band's end showing in the
   margin. In a wide view each row's
   ends are placed on along its own slope as far as the view's corners
   (sky_reach, PsyX_Subpixel_PlaceWide), which the wide view leaves as they
   are. */
static double sky_reach; /* from the middle, in the console's pixels: 0 without a wide view */

static void sky_reach_begin(void)
{
    int m = PsyX_GetWideMargin(), r = PsyX_GetTallMargin();
    double half_x = 0xA0 + m, half_y = 0x78 + r;

    sky_reach = 0;
    if (m || r)
    {
        sky_reach = sqrt(half_x * half_x + half_y * half_y) + 4;
        if (sky_reach < 0xCD)
            sky_reach = 0xCD;
    }
}

/* The flat top of the sky (the POLY_F4 above the shaded band) reaches
   0x190 from the horizon, past the console's corners whatever the roll
   while the horizon is within 0xC8 of the middle. Past it is the drawing
   area's clear colour. A tall view's rows, or a wide one's columns turned
   up by the roll, reach further from the middle: the clear colour showed
   at the view's top as a flat ceiling over the sky, the more the further
   the horizon was below the middle (the nose up, or flying high). In a
   wide or tall view the top's far row is placed no nearer the middle than
   the view's corners (sky_reach), so that it covers them; the flat top's
   colour is the same everywhere, so only where it ends changes. */
static double sky_far(double fy, int out)
{
    if (sky_reach && out && fy * out < sky_reach)
        fy = out * sky_reach;
    return fy;
}

/* A row's two ends (-0xCD and 0xCD across, vy and y_part up and down);
   out, -1 or 1, the side away from the horizon for the flat top's far
   row, which is placed past the view's corners (sky_far), or 0 */
static void sky_row(int vy, double y_part, int out)
{
    int k;

    if (!sky_reach)
    {
        sky_at(-0xCD, 0, vy, y_part, 0xA0, 0x78);
        sky_at(0xCD, 0, vy, y_part, 0xA0, 0x78);
        return;
    }
    for (k = 0; k < 2; k++)
    {
        int vx = k ? 0xCD : -0xCD;
        double fx = k ? sky_reach : -sky_reach, fy = sky_far(vy + y_part, out);
        SVECTOR v;
        VECTOR o;

        v.vx = (short)vx;
        v.vy = (short)vy;
        v.vz = 0;
        ApplyRotMatrix(&v, &o);
        PsyX_Subpixel_PlaceWide((short)(o.vx + 0xA0), (short)(o.vy + 0x78),
                                (float)(sky_m[0][0] * fx + sky_m[0][1] * fy + 0xA0),
                                (float)(sky_m[1][0] * fx + sky_m[1][1] * fy + 0x78));
    }
}

/* sky_draw's turn by the roll, with the roll's fraction (cam_roll_part):
   RotMatrixYXZ's by -roll about the view, [c -s; s c]. */
static void sky_turn_precise(int roll)
{
    double t = -(roll + cam_roll_part) * (6.283185307179586 / 4096.0), c = cos(t), s = sin(t);

    sky_m[0][0] = c;
    sky_m[0][1] = -s;
    sky_m[1][0] = s;
    sky_m[1][1] = c;
}

/* The sky's parts, each its own object in the motion trace (trace.h), so
   that a vertex keeps its number when a part before it is left out */
enum { SKY_TOP = 1, SKY_HIGH, SKY_BODIES, SKY_LOW = SKY_BODIES + 6, SKY_BOTTOM, SKY_FOG, SKY_BAND = 16 };

static void sky_part(int part)
{
    PsyX_Trace_Object(ALPHAVILLE_TRACE_SKY, part);
}

static void sky_precise(void)
{
    int v = cam_obj.m.pos.vy, pitch = cam_obj.m.rot.pitch;
    int h, b, c, lim, i, n, u, k, side;
    double bf, cf;

    if (v == -0x3A98000)
        return;
    h = map_high ? v + 0x3A98000 : v;
    lim = 0x148 - abs((h >> 11) / 160);
    if ((unsigned int)(pitch + 0x4BF) < 0x17F)
        return;
    /* the parts sky_draw rounds, and their fractions */
    c = -(h >> 19);
    cf = -(h / 524288.0) - c;
    b = pitch * 0x9B9 >> 12;
    bf = (pitch + cam_pitch_part) * 0x9B9 / 4096.0 - b;
    if (abs(c) > 200)
    {
        c = c >= 0 ? 200 : -200;
        cf = 0;
        lim = 10;
    }
    /* sky_draw leaves the GTE with its turn by the roll */
    gte_ReadRotMatrix(&sky_turn);
    sky_turn_precise(cam_obj.m.rot.roll);
    sky_reach_begin();
    side = abs(pitch) < 0x400 ? 1 : -1;
    /* x[0], x[1]: the top of the shaded band (p4) */
    sky_part(SKY_TOP);
    sky_row(-side * 0x78 + b + c, bf + cf, 0);
    if (lim < pitch && pitch < 0x800 - lim)
    {
        if (map_high)
        {
            int up = abs(cam_obj_w[4]) <= 0x400 ? -0x26E : 0x26E;

            sky_part(SKY_HIGH);
            sky_at(0, 0, up + b, bf, 0x80, 0x58);
            sky_at(0, 0, up + b, bf, 0xBF, 0x58);
            sky_at(0, 0, up + b, bf, 0x80, 0x97);
            sky_at(0, 0, up + b, bf, 0xBF, 0x97);
            if (!(flt_mission_flags & 0x800))
            {
                for (i = 0; i < 6; i++)
                {
                    int s = sky_body_offsets[i];
                    int d = (pitch << 8) / (0x40000 / s);
                    double df = (pitch + cam_pitch_part) * 256.0 / (0x40000 / s) - d;
                    int t = sky_body_sizes[i];
                    int vy;
                    double vf;

                    sky_part(SKY_BODIES + i);
                    s -= d;
                    vy = abs(pitch) <= 0x400 ? s - 0x26E : 0x26E - s;
                    vf = abs(pitch) <= 0x400 ? bf - df : bf + df;
                    vy += b;
                    sky_at(0, 0, vy, vf, -((t >> 1) - 0xA0), -((t >> 1) - 0x78));
                    sky_at(0, 0, vy, vf, -((t >> 1) - 0xA0) - 1 + t, -((t >> 1) - 0x78));
                    sky_at(0, 0, vy, vf, -((t >> 1) - 0xA0), -((t >> 1) - 0x78) - 1 + t);
                    sky_at(0, 0, vy, vf, -((t >> 1) - 0xA0) - 1 + t, -((t >> 1) - 0x78) - 1 + t);
                }
            }
        }
    }
    else
    {
        sky_part(SKY_LOW);
        sky_row(-side * 0x190 + b + c, bf + cf, -side);
    }
    /* the bottom of the shaded band, and of the fog's (pf) */
    sky_part(SKY_BOTTOM);
    sky_row(b + c, bf + cf, 0);
    {
        int fog = SKY_FOG_DEPTH(h / 0xB8000 - 4);

        if (abs(pitch) < 0x400)
            fog = -fog;
        sky_part(SKY_FOG);
        sky_row(fog + b + c, bf + cf, 0);
    }
    if ((flt_mission_flags & 0x8000) || map_high)
        return;
    /* the horizon's band, along by the heading: k's fraction too */
    {
        int along = (cam_obj_w[5] + 0x800) * 0x9C;
        /* the shift rounds down, so its fraction is the low bits' */
        double kf = (double)(along & 0xFF) / 256.0 + cam_yaw_part * 0x9C / 256.0;

        /* which of the turn's 16 places for a quad the first is at */
        int tile = (along >> 8) / 0x9C;

        k = (along >> 8) % 0x9C;
        if (k >= 0x4E)
        {
            k -= 0x9C;
            tile++;
        }
        k = SKY_BAND_START - k;
        kf = -kf;
        for (n = 0, u = 0; n < SKY_BAND_QUADS; u += 0x9C, n++)
        {
            sky_part(SKY_BAND + (n + tile) % 16);
            int x0 = side > 0 ? k + u : -u - k, x1 = side > 0 ? k + u + 0x9C : -u - k - 0x9C;
            double xf = side > 0 ? kf : -kf;

            sky_at(x0, xf, -side * 0x40 + b + c, bf + cf, 0xA0, 0x78);
            sky_at(x1, xf, -side * 0x40 + b + c, bf + cf, 0xA0, 0x78);
            sky_at(x0, xf, b + c, bf + cf, 0xA0, 0x78);
            sky_at(x1, xf, b + c, bf + cf, 0xA0, 0x78);
        }
    }
}

void sky_draw(void)
{
    BELLISSIMA(sky_draw)();
    sky_precise();
    PsyX_Trace_Object(0, 0);
}

/* --- The ground between the console's pixels

   map_draw places the ground's cells from the camera's place rounded to
   the cells' units (map_draw: 2048 of the world's across, 8192 in height;
   map_draw_rows: four of those across), each cell's translation then
   turned and rounded again (rtv0, its shift by 12), in units of the
   cells' vertices. The GTE's projection to the sub-pixel
   (vertices=precise) starts from that translation, so every vertex of a
   cell moved by the rounding, a different fraction each frame: the ground
   jiggled, more the nearer it is, and with frames drawn between the
   game's, where the camera moves a fraction of a unit, it jiggled at the
   display's rate. map_draw_rows is the game's, with each cell given its
   translation without the roundings (cell_precise) for PsyCross's
   projections to the sub-pixel (PsyX_GTE_SetPreciseTranslation); the
   GTE's own, and the whole pixels the game reads, are the game's. */

void PsyX_GTE_SetPreciseTranslation(double x, double y, double z); /* PsyCross */
void PsyX_GTE_SetPreciseVertex(void (*place)(const short v[3], double out[3]));

/* While map_draw draws the low ground (map_draw_rows): the fractions its
   roundings of the camera's place dropped, in the cells' units. */
static int cells_precise;
static double cells_dx, cells_dz, cells_h;

static void ground_begin(int high);
static void ground_cell(Scratch3F24 *w, const MapModel *m, int i, int y);
static void ground_object(Scratch3F24 *w, const MapModel *m, const MapObj *r, const int *pos);
static int ground_native; /* the ground as meshes (flt_main_ground.inc) */

void map_draw(int arg0)
{
    const int *s2 = &cam_obj.m.pos.vx;

    cells_precise = arg0 != (int)0xFC568000 && !map_high;
    if (cells_precise)
    {
        int cx = (-s2[0]) >> 11, cz = (-s2[2]) >> 11;

        /* map_draw_rows: dx = (cx - 4 * (0x80 - i) * 1024 + 0x800) >> 2,
           dz = (cz - ... - 0x800) >> 2; its cells' offsets are whole */
        cells_dx = (-(double)s2[0] / 2048.0 + 0x800) / 4.0 - ((cx + 0x800) >> 2);
        cells_dz = (-(double)s2[2] / 2048.0 - 0x800) / 4.0 - ((cz - 0x800) >> 2);
        cells_h = -(double)s2[1] / 8192.0 - ((-s2[1]) >> 13);
    }
    distance_begin();
    ground_begin(map_high);
    if (arg0 == (int)0xFC568000)
        ground_native = 0;
    PsyX_Trace_Object(ALPHAVILLE_TRACE_GROUND, TRACE_NONE);
    BELLISSIMA(map_draw)(arg0);
    cells_precise = 0;
    ground_native = 0;
}

/* The cell being drawn: its middle less the camera's place, without the
   roundings, and the scale of its vertices (twice the middle's units, four
   times that for a near cell), and the camera's turn. */
static double cell_at[3], cell_scale;
static const MATRIX *cell_turn;

/* The earth's curve, as map_draw_rows gives a cell's middle. */
static void cell_curve(const double p[3], double out[3])
{
    double dist = sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);

    out[0] = p[0] - p[0] / 128.0;
    out[1] = p[1] + dist / 128.0;
    out[2] = p[2] - p[2] / 128.0;
}

/* A vertex of the cell where the curve bends it by its own place, not the
   cell's middle's: the console's cells overlap or part by a fraction of a
   pixel at their edges, each bent by its middle, and a corner two share
   falls at one place between pixels and not at two. */
static void cell_vertex(const short v[3], double out[3])
{
    double p[3], c[3];
    int i;

    for (i = 0; i < 3; i++)
        p[i] = cell_at[i] + v[i] / cell_scale;
    cell_curve(p, c);
    for (i = 0; i < 3; i++)
        out[i] = cell_scale * (cell_turn->m[i][0] * c[0] + cell_turn->m[i][1] * c[1] +
                               cell_turn->m[i][2] * c[2]) / 4096.0;
}

/* The cell map_draw_rows has just given the GTE (its dx, dz and distance
   in w, h the camera's height), its place without the roundings, as
   map_draw_rows works it out. */
static void cell_precise(Scratch3F24 *w, int h)
{
    const MATRIX *r = &w->s.map.cell_m;
    double sv[3], t[3];
    int i;

    if (!cells_precise)
        return;
    cell_at[0] = w->view.c.dx + cells_dx;
    cell_at[1] = h + cells_h;
    cell_at[2] = w->view.c.dz + cells_dz;
    cell_scale = w->dist < 0x1001 ? 8.0 : 2.0; /* a near cell's vertices at four times the scale */
    cell_turn = r;
    if (!(flt_mission_flags & 0x400))
    {
        PsyX_GTE_SetPreciseVertex(cell_vertex);
        return;
    }
    /* flat: the translation alone */
    for (i = 0; i < 3; i++)
        sv[i] = cell_at[i] * cell_scale / 2.0;
    for (i = 0; i < 3; i++)
        t[i] = 2.0 * (r->m[i][0] * sv[0] + r->m[i][1] * sv[1] + r->m[i][2] * sv[2]) / 4096.0;
    PsyX_GTE_SetPreciseTranslation(t[0], t[1], t[2]);
}

/* The objects on the ground map_draw_objs places (buildings and the
   like), the same way: from their places less the camera's, each rounded
   to 8192 of the world's. */
static void obj_precise(Scratch3F24 *w, const MapObj *r, const int *pos)
{
    const MATRIX *m = &w->s.map.cell_m;
    double x, y, z, sv[3], t[3];
    int i;

    PsyX_Trace_Object(ALPHAVILLE_TRACE_BUILDINGS, (int)(r - map_objs));
    if (!cells_precise)
        return;
    x = (double)(r->x - pos[0]) / 8192.0;
    y = (double)(r->y - pos[1]) / 8192.0;
    z = (double)(r->z - pos[2]) / 8192.0;
    sv[0] = x - x / 128.0;
    sv[1] = y;
    if (r->flags & 0x1000000)
        sv[1] += sqrt(x * x + y * y + z * z) / 128.0;
    sv[2] = z - z / 128.0;
    if (w->dist < 0x1001)
    {
        sv[0] *= 4.0;
        sv[1] *= 4.0;
        sv[2] *= 4.0;
    }
    for (i = 0; i < 3; i++)
        t[i] = 2.0 * (m->m[i][0] * sv[0] + m->m[i][1] * sv[1] + m->m[i][2] * sv[2]) / 4096.0;
    PsyX_GTE_SetPreciseTranslation(t[0], t[1], t[2]);
}

/* The game's (Bellissima's flt_main.c), each with the translation to the
   sub-pixel after its own. */
int map_draw_objs(int *pos, Scratch3F24 *w)
{
    int i;
    int n, s;
    int dx, x, y, z;
    MapObj *r;
    MapModel *m;
    unsigned char *v;
    unsigned char *a;

    if (ground_native && distance_scale() > 1) {
        distance_objects(pos, w); /* Alphaville: further out (distance=far) */
        return 0;
    }
    for (i = 0; i < map_obj_count; i++) {
        r = map_objs + i;
        if ((r->flags & 0x500) != 0x500)
            continue;
        if ((u32)r->cell_x < (u32)w->s.map.area.box.x0)
            continue;
        if ((u32)w->s.map.area.box.x1 < (u32)r->cell_x)
            continue;
        if ((u32)r->cell_z < (u32)w->s.map.area.box.z0)
            continue;
        if ((u32)w->s.map.area.box.z1 < (u32)r->cell_z)
            continue;
        dx = r->x - pos[0];
        x = dx >> 13;
        y = (r->y - pos[1]) >> 13;
        z = (r->z - pos[2]) >> 13;
        if (abs(x) + abs(y) + abs(z) > 0xAFFF)
            continue;
        w->dist = x * x + y * y + z * z;
        if (w->dist > 0x120F7800)
            continue;
        w->dist = SquareRoot0(w->dist);
        w->sv[0] = x - (dx >> 20);
        if (r->flags & 0x1000000)
            w->sv[1] = y + (w->dist >> 7);
        else
            w->sv[1] = y;
        w->sv[2] = z - (z >> 7);
        if (w->dist < 0x1001) {
            w->sv[0] = (u16)w->sv[0] << 2;
            w->sv[1] = (u16)w->sv[1] << 2;
            w->sv[2] = (u16)w->sv[2] << 2;
        }
        gte_SetRotMatrix(&w->s.map.cell_m);
        gte_ldv0(w->sv);
        gte_rtv0();
        gte_stlvnl(w->view.c.v);
        w->s.map.cell_m.t[0] = w->view.c.v[0] << 1;
        w->s.map.cell_m.t[1] = w->view.c.v[1] << 1;
        w->s.map.cell_m.t[2] = w->view.c.v[2] << 1;
        gte_SetTransMatrix(&w->s.map.cell_m);
        obj_precise(w, r, pos); /* Alphaville: the object's place to the sub-pixel */
        if (r->flags & 0x10000000) {
            w->sv[0] = r->rot_x;
            w->sv[1] = r->rot_y;
            w->sv[2] = r->rot_z;
            RotMatrixYXZ((SVECTOR *)w->sv, &w->s.map.zero_m);
            MulMatrix0(&w->s.map.cell_m, &w->s.map.zero_m, (MATRIX *)w->s.map.sub);
            SetRotMatrix((MATRIX *)w->s.map.sub);
        }
        m = (MapModel *)map_models[r->model];
        if (m->tag != 0x5907) {
            dbg_error++;
            continue;
        }
        if (m->nvert >= 0x20) {
            dbg_error |= 1;
            continue;
        }
        if (ground_native) {
            ground_object(w, m, r, pos); /* Alphaville: the object as meshes (vertices=native) */
            continue;
        }
        w->top.mask = 0;
        w->clip_b = 0;
        w->clip_l = 0;
        w->clip_r = 0;
        if (w->dist > 0x1000)
            v = (unsigned char *)(m + 1);
        else
            v = (unsigned char *)m + (m->nvert * 8 + 0x10);
        n = m->nvert;
        for (s = 0; s < n;) {
            gte_ldv3c(v + s * 8);
            gte_rtpt();
            s += 3;
            gte_stsxy3c(&w->s.map.sxy[s - 3]);
            gte_stsz3c(&w->s.map.sz[s - 3]);
        }
        for (s = 0; s < n; s++) {
            int x = (short)w->s.map.sxy[s];
            int z;
            if (x < DISP_CLIP_LEFT)
                w->clip_l |= 1 << s;
            else if (x >= DISP_CLIP_RIGHT)
                w->clip_r |= 1 << s;
            z = w->s.map.sxy[s] & 0xFFFF0000;
            if (DISP_CLIP_ABOVE(z))
                w->top.mask |= 1 << s;
            else if (DISP_CLIP_BELOW(z))
                w->clip_b |= 1 << s;
        }
        s = (1 << n) - 1;
        w->otz.z = s;
        if (w->clip_l == s)
            continue;
        if (w->clip_r == s)
            continue;
        if (w->top.mask == s)
            continue;
        if (w->clip_b == s)
            continue;
        a = (unsigned char *)m + m->faces;
        if (w->dist > 0x1000) {
            if (m->ntri)
                map_draw_tris((MapFaceT *)a, m->ntri, w);
            if (m->nquad)
                map_draw_quads((MapFaceQ *)(a + m->ntri * 0x24), m->nquad, w);
        } else {
            if (m->ntri)
                map_draw_tris_near((MapFaceT *)a, v, m->ntri, w);
            if (m->nquad)
                map_draw_quads_near((MapFaceQ *)(a + m->ntri * 0x24), v, m->nquad, w);
        }
    }
}

void map_draw_rows(Scratch3F24 *w, int y, int idx, int h)
{
    int i, j, k, b;
    int n;
    int x, s;
    MapModel *m;
    unsigned char *v;
    unsigned char *a;

    if (ground_native && distance_scale() > 1) {
        distance_cells(w, h, 0); /* Alphaville: further out (distance=far) */
        return;
    }
    for (; y <= w->s.map.area.box.z1; y++, idx++) {
        i = w->s.map.area.box.x0;
        j = 0;
        for (; i <= w->s.map.area.box.x1; i++, j++) {
            int b = 1 << j;
            if (w->s.map.area.box.rows[idx] & b)
                goto found; /* FAKE(goto): jumps past the re-test below; a break runs it again after the loop (2 words, a reload of the mask) */
        }
        {
            int b = 1 << j;
            if (!(w->s.map.area.box.rows[idx] & b))
                continue;
        }
    found:
        x = w->s.map.area.box.rows[idx];
        for (k = 0x16; k >= 0; k--) {
            if (x & (b = 1 << k))
                break;
        }
        if (k < 0)
            return;
        j = 0;
        i = w->s.map.area.box.x0;
        k = w->s.map.area.box.x1 - i;
        w->view.c.dz = (w->cz - ((y - 0x81) << 12) - 0x800) >> 2;
        if (y < 0)
            w->view.c.row = y & 7;
        else if (y >= 0x100)
            w->view.c.row = (y & 7) + 0xF8;
        else
            w->view.c.row = y;
        for (; j <= k; i++, j++) {
            {
                int x = (w->cx - ((0x80 - i) << 12) + 0x800) >> 2;
                w->view.c.dx = x;
                w->dist = x * x + h * h + w->view.c.dz * w->view.c.dz;
            }
            if (w->dist > 0x120F7800)
                continue;
            w->dist = SquareRoot0(w->dist);
            w->sv[0] = w->view.c.dx;
            w->sv[1] = h;
            w->sv[2] = w->view.c.dz;
            if (!(flt_mission_flags & 0x400)) {
                w->sv[0] = (u16)w->sv[0] - (w->view.c.dx >> 7);
                w->sv[1] = (u16)w->sv[1] + (w->dist >> 7);
                w->sv[2] = (u16)w->sv[2] - (w->view.c.dz >> 7);
            }
            if (w->dist < 0x1001) {
                w->sv[0] = (u16)w->sv[0] << 2;
                w->sv[1] = (u16)w->sv[1] << 2;
                w->sv[2] = (u16)w->sv[2] << 2;
            }
            gte_ldv0(w->sv);
            gte_rtv0();
            gte_stlvnl(w->view.c.v);
            w->s.map.cell_m.t[0] = w->view.c.v[0] << 1;
            w->s.map.cell_m.t[1] = w->view.c.v[1] << 1;
            w->s.map.cell_m.t[2] = w->view.c.v[2] << 1;
            gte_SetTransMatrix(&w->s.map.cell_m);
            cell_precise(w, h); /* Alphaville: the cell's place to the sub-pixel */
            if (i < 0)
                w->view.c.col = i & 7;
            else if (i >= 0x100)
                w->view.c.col = (i & 7) + 0xF8;
            else
                w->view.c.col = i;
            /* Alphaville: the cell, by its row and column, for the motion trace */
            PsyX_Trace_Object(ALPHAVILLE_TRACE_GROUND, w->view.c.row << 8 | w->view.c.col);
            s = map_cells[(w->view.c.row << 8) | w->view.c.col];
            if (s == 0)
                continue;
            m = (MapModel *)map_models[s];
            if (m->tag != 0x5907) {
                dbg_error++;
                continue;
            }
            if (m->nvert > 0x40) {
                dbg_error |= 1;
                continue;
            }
            if (ground_native) {
                ground_cell(w, m, i, y); /* Alphaville: the cell as meshes (vertices=native) */
                continue;
            }
            w->top.mask = 0;
            w->clip_b = 0;
            w->clip_l = 0;
            w->clip_r = 0;
            if (w->dist > 0x1000)
                v = (unsigned char *)(m + 1);
            else
                v = (unsigned char *)m + (m->nvert * 8 + 0x10);
            n = m->nvert;
            for (s = 0; s < n;) {
                gte_ldv3c(v + s * 8);
                gte_rtpt();
                s += 3;
                gte_stsxy3c(&w->s.map.sxy[s - 3]);
                gte_stsz3c(&w->s.map.sz[s - 3]);
            }
            for (s = 0; s < n; s++) {
                int x, z;
                if (s >= 0x20)
                    break;
                x = (short)w->s.map.sxy[s];
                if (x < DISP_CLIP_LEFT)
                    w->clip_l |= 1 << s;
                else if (x >= DISP_CLIP_RIGHT)
                    w->clip_r |= 1 << s;
                z = w->s.map.sxy[s] & 0xFFFF0000;
                if (DISP_CLIP_ABOVE(z))
                    w->top.mask |= 1 << s;
                else if (DISP_CLIP_BELOW(z))
                    w->clip_b |= 1 << s;
            }
            if (n < 0x20) {
                s = (1 << n) - 1;
                w->otz.z = s;
                if (w->clip_l == s)
                    continue;
                if (w->clip_r == s)
                    continue;
                if (w->top.mask == s)
                    continue;
                if (w->clip_b == s)
                    continue;
            }
            a = (unsigned char *)m + m->faces;
            if (w->dist > 0x1000) {
                if (m->ntri)
                    map_draw_tris((MapFaceT *)a, m->ntri, w);
                if (m->nquad)
                    map_draw_quads((MapFaceQ *)(a + m->ntri * 0x24), m->nquad, w);
            } else {
                if (m->ntri)
                    map_draw_tris_near((MapFaceT *)a, v, m->ntri, w);
                if (m->nquad)
                    map_draw_quads_near((MapFaceQ *)(a + m->ntri * 0x24), v, m->nquad, w);
            }
        }
    }
}

#include "flt_main_ground.inc"
#include "flt_main_models.inc"
#include "flt_main_effects.inc"
#include "flt_main_distance.inc"
