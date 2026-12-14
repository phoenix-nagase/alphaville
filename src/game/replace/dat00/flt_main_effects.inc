/* --- The effects as meshes (docs/native-3d.md; a part of flt_main.c)

   With vertices=native (docs/settings.md) what else obj_draw_all projects
   through the GTE is given to PsyCross in the camera's space too
   (PsyX_Mesh_*, docs/architecture.md), in floating point, each linked
   into the order table where the game's packet would have gone:

   - the gun's rounds (obj_draw_lines): a line each (PsyX_Mesh_Line), from
     the round's place to its tail;
   - the smoke, the explosions and the player's shadow (obj_draw_sprites):
     a textured quad each. The game's quad is already one in 3D: four
     corners about the sprite's place, turned to face the screen (the
     camera's roll undone, so it stays upright to the horizon) or, the
     shadow, laid flat on the world and turned with the player's yaw. The
     near shadow, which the game cuts in four (map_subdiv_quad), is one
     quad, with the cut pieces' colour word;
   - the exhausts of the player's aircraft seen from behind
     (obj_draw_exhaust): four see-through triangles about a point, one
     mesh, with the game's drawing mode's packet linked after it; the view
     turned (the look), they are turned into it as the aircraft's parts
     are (flt_main_models.inc);
   - the rain: its lines, one mesh at the game's entry 2;
   - the stars: a point each (PsyX_Mesh_Point), one mesh at the last entry;
   - the debris: a triangle seen from both sides and a point at its first
     corner, a mesh a piece.

   The gun's flash in the cockpit is a quad the game places on the screen
   itself, not projected: it stays the game's packet.

   The places. Each thing's place less the camera's, with their fractions
   (the game drops them: a whole unit is half a pixel 400 units away), is
   turned by the camera's rotation, in 4096ths as the game has it; a
   thing's own corners are turned by the rotation the game gives them,
   the product of two worked out without its rounding. Each corner is then
   turned into the camera's rotation in floating point (effect_corner:
   camera_fix, flt_main.c). Near and far are
   given in units alike (the game's near things are in quarter units).

   What is drawn is what the game draws: the same things by its tests of
   their distance, at the order table's entry it works out from the whole
   depths the GTE would have given (a round's nearer end, a sprite's
   fourth corner or the shadow's farthest, the farthest of an exhaust's
   and of a debris piece's; / 16 in units, / 64 in quarter units), none
   where the game draws none (entry 0, or from 0x880), in the game's order
   of adding. The colours, codes and texture words are those the game puts
   in its packets. PsyCross clips at the camera and the screen.

   The motion trace has them in a group of their own, the effects; the
   object is the kind and the thing's slot. */

#ifdef ALPHAVILLE_DEVELOPMENT
/* --effects-polygons (docs/release.md): the effects left the game's
   packets while the ground and the models are meshes, for the tests that
   compare the two. */
extern int alphaville_develop_effects_polygons;
#endif

void PsyX_Mesh_Line(int code, const PsyX_MeshVertex *v, float width);
void PsyX_Mesh_Point(int code, const PsyX_MeshVertex *v, float size);

/* The trace's objects: the kind, and the slot in its low byte (the rain's
   and the stars' are one object each kind, their vertices numbered). */
enum
{
    EFFECT_ROUND = 0x000,
    EFFECT_SPRITE = 0x100,
    EFFECT_EXHAUST = 0x200,
    EFFECT_DEBRIS = 0x300,
    EFFECT_RAIN = 0x400,
    EFFECT_STARS = 0x500
};

/* The meshes' packets, a frame's for each display buffer. */
#define EFFECT_MAX 512
DR_PSYX_MESH alphaville_effect_packets[2][EFFECT_MAX]; /* one for every release (replace.h) */
static int effect_count;

/* The effects given as meshes since the start, by their kind (the
   rounds' lines, the sprites' quads, the exhausts' triangles, the debris'
   triangles and points, the rain's lines, the stars' points), and the
   meshes left out for want of a packet (a development build says them
   when it quits). */
unsigned int alphaville_effect_shapes[6], alphaville_effect_full;

static int effects_native(void)
{
#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_effects_polygons)
        return 0;
#endif
    return alphaville_vertices_native;
}

static void effects_begin(void)
{
    effect_count = 0;
}

/* A packet for a mesh of the trace's object, begun; or NULL when the
   frame's are used up. */
static DR_PSYX_MESH *effect_begin(int object)
{
    DR_PSYX_MESH *p;

    if (effect_count >= EFFECT_MAX)
    {
        alphaville_effect_full++;
        return NULL;
    }
    p = &alphaville_effect_packets[disp_buf][effect_count++];
    PsyX_Trace_Object(ALPHAVILLE_TRACE_EFFECTS, object);
    PsyX_Mesh_Begin(p);
    /* in the game's order, unless its kind says otherwise (ground_depth_mode) */
    ground_depth_mode(GROUND_DEPTH_NONE, 0.0f);
    return p;
}

static void effect_end(Scratch3F24 *w, int entry, DR_PSYX_MESH *p)
{
    PsyX_Mesh_End();
    addPrim(distance_entry(w, entry), p);
    PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, TRACE_NONE);
}

/* The camera's rotation, world to camera (cam_obj.mat transposed, as
   obj_draw_all sets it). */
static void effect_view(double r[3][3])
{
    int i, j;

    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            r[i][j] = cam_obj.mat.m[j][i] / 4096.0;
}

static void effect_matrix(const MATRIX *m, double r[3][3])
{
    int i, j;

    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            r[i][j] = m->m[i][j] / 4096.0;
}

/* r times the vector v, plus t. */
static void effect_turn(const double r[3][3], double x, double y, double z, const double *t, double out[3])
{
    int i;

    for (i = 0; i < 3; i++)
        out[i] = r[i][0] * x + r[i][1] * y + r[i][2] * z + (t ? t[i] : 0.0);
}

/* A thing at pos: whether the game draws it (its offset from the camera
   in whole units within the game's distance), its squared distance as the
   game's int has it, and its place in the camera's space, in units,
   without the rounding. With distance=far (flt_main.c) one past the
   game's distance and within the scale's is drawn too, as a far one. */
static int effect_place(const int *pos, const double view[3][3], int *dist, double t[3])
{
    const int *cam = &cam_obj.m.pos.vx;
    int x = diff_of(pos[0], cam[0]) >> 12, y = diff_of(pos[1], cam[1]) >> 12, z = diff_of(pos[2], cam[2]) >> 12;

    if (abs(x) + abs(y) + abs(z) > 0xAFFF || (*dist = dist_of(x, y, z)) > DISTANCE_SQUARED)
    {
        if (distance_scale() == 1 || distance_past((double)x * x + (double)y * y + (double)z * z))
            return 0;
        *dist = 0x7FFFFFFF;
        alphaville_distance_effects++;
    }
    effect_turn(view, diff_of(pos[0], cam[0]) / 4096.0, diff_of(pos[1], cam[1]) / 4096.0,
                diff_of(pos[2], cam[2]) / 4096.0, NULL, t);
    return 1;
}

/* The depth the GTE would give, whole: z in units, in quarter units when
   near. */
static int effect_sz(double z, int near)
{
    if (near)
        z *= 4.0;
    if (!near && z >= 65535.0)
        return z >= (double)distance_depth() ? distance_depth() : (int)z; /* distance=far */
    return !(z > 0) ? 0 : z >= 65535.0 ? 65535 : (int)z;
}

static void effect_corner(PsyX_MeshVertex *v, const double p[3], u32 tex, u32 col, int n)
{
    double q[3];
    float f[3];

    q[0] = p[0];
    q[1] = p[1];
    q[2] = p[2];
    camera_fix(q, 1.0);
    f[0] = (float)q[0];
    f[1] = (float)q[1];
    f[2] = (float)q[2];
    ground_corner(v, f, tex, col, n);
}

/* The gun's rounds (the game's obj_draw_lines). */
static void effects_rounds(Scratch3F24 *w)
{
    double view[3][3];
    int i;

    effect_view(view);
    for (i = 0; i < 64; i++)
    {
        const Bullet *r = &((Bullet *)wpn_bullets)[i];
        const u32 col = *(const u32 *)&r->prims[disp_buf].r0;
        PsyX_MeshVertex v[2];
        DR_PSYX_MESH *p;
        double t[3], e[3];
        int dist, near, z0, z1, z;

        if (!(r->flags & 0x100) || !effect_place(&r->x, view, &dist, t))
            continue;
        near = dist < 1000000;
        effect_turn(view, r->tail_x, r->tail_y, r->tail_z, t, e);
        z0 = effect_sz(t[2], near);
        z1 = effect_sz(e[2], near);
        z = (z0 < z1 ? z0 : z1) >> (near ? 6 : 4);
        if (z == 0 || z >= distance_entries())
            continue;
        p = effect_begin(EFFECT_ROUND + i);
        if (!p)
            continue;
        effect_corner(&v[0], t, 0, col, 0);
        effect_corner(&v[1], e, 0, col, 1);
        ground_depth_mode((col >> 24) & 2 ? GROUND_DEPTH_TESTED : GROUND_DEPTH_WRITTEN, 0.0f);
        PsyX_Mesh_Line(0x40 | ((col >> 24) & 2), v, 1.0f);
        alphaville_effect_shapes[EFFECT_ROUND >> 8]++;
        effect_end(w, z, p);
    }
}

/* The smoke, the explosions and the shadow (the game's obj_draw_sprites);
   roll: the camera's roll undone, obj_draw_all's. */
static void effects_sprites(FxSprite *a0, const MATRIX *roll, Scratch3F24 *w)
{
    double view[3][3], upright[3][3], flat[3][3], yaw[3][3];
    MATRIX m;
    SVECTOR sv;
    int i, j, k;

    effect_view(view);
    effect_matrix(roll, upright);
    sv.vx = sv.vz = 0;
    sv.vy = plr_actor->m.rot.yaw;
    RotMatrixYXZ(&sv, &m);
    effect_matrix(&m, yaw);
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            flat[i][j] = view[i][0] * yaw[0][j] + view[i][1] * yaw[1][j] + view[i][2] * yaw[2][j];

    for (i = 0; i < 32; i++)
    {
        const FxSprite *r = &a0[i];
        const double (*turn)[3] = (r->flags & 0x10000000) ? upright : (r->flags & 3) ? flat : view;
        const int *t;
        PsyX_MeshVertex v[4];
        DR_PSYX_MESH *p;
        double place[3], c[4][3];
        u32 col;
        int dist, near, z, entry;

        if ((r->flags & 0x500) != 0x500 || !effect_place(&r->x, view, &dist, place))
            continue;
        near = dist < 1000000;
        z = 0;
        for (k = 0; k < 4; k++)
        {
            int sz;

            effect_turn(turn, r->v[k].vx, r->v[k].vy, r->v[k].vz, place, c[k]);
            sz = effect_sz(c[k][2], near);
            /* the game's depth: the fourth corner's; the shadow's and the
               like's, the farthest */
            if ((r->flags & 3) ? z < sz : k == 3)
                z = sz;
        }
        z >>= 4;
        if ((unsigned)(z - 1) >= (unsigned)(distance_entries() - 1))
            continue;
        entry = near ? z >> 2 : z;
        col = r->fade_step != 0 ? r->code_rgb | ((r->fade >> 8) * 0x010101) : (u32)r->code_rgb;
        if (near && (r->flags & 0xF) == 3)
            col = 0x2E808080;
        t = (const int *)((intptr_t)r->frames + ((r->age >> 8) % r->frame_count) * 16);
        p = effect_begin(EFFECT_SPRITE + i);
        if (!p)
            continue;
        for (k = 0; k < 4; k++)
            effect_corner(&v[k], c[k], t[k], col, k);
        /* the shadow and the like, laid in the ground: in the game's order */
        ground_depth_mode((r->flags & 3) ? GROUND_DEPTH_NONE
                                         : (col >> 24) & 2 ? GROUND_DEPTH_TESTED : GROUND_DEPTH_WRITTEN, 0.0f);
        PsyX_Mesh_Add(0x2C | ((col >> 24) & 3), (u32)t[1] >> 16, (u32)t[0] >> 16, v);
        alphaville_effect_shapes[EFFECT_SPRITE >> 8]++;
        effect_end(w, entry, p);
    }
}

/* The exhaust of nozzle k of the player's aircraft o (the game's
   obj_draw_exhaust): the GTE's rotation and translation the aircraft's,
   as obj_draw_all has set them, in quarter units; turned into the look's
   view when it is turned. */
static void effects_exhaust(PS *o, int k, Scratch3F24 *w, int turned)
{
    static const int fan[4][2] = { { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 1 } };
    const u32 col = ((sys_frame_count & 1) ? o->exhaust_rgb[0] : o->exhaust_rgb[1]) & 0xFFFFFF;
    const int d = disp_buf;
    SVECTOR s[5];
    DR_PSYX_MESH *p;
    int i, z = 0;

    s[0].vx = o->nozzle[k][0];
    s[0].vy = o->nozzle[k][1];
    s[0].vz = o->nozzle_z - (o->burner >> 2) + (sys_frame_count & 3);
    for (i = 0; i < 4; i++)
    {
        s[i + 1].vx = o->nozzle_pts[k][i][0];
        s[i + 1].vy = o->nozzle_pts[k][i][1];
        s[i + 1].vz = o->nozzle_z;
    }
    model_vertices(&s[0].vx, 5, NULL, turned, 0.25f, 1);
    for (i = 0; i < 5; i++)
        if (z < model_sz[i])
            z = model_sz[i];
    z >>= 6;
    p = effect_begin(EFFECT_EXHAUST + k);
    if (p)
    {
        /* the last the game links is drawn first */
        for (i = 3; i >= 0; i--)
        {
            PsyX_MeshVertex v[3];

            ground_corner(&v[0], model_at[0], 0, col, 0);
            ground_corner(&v[1], model_at[fan[i][0]], 0, col, fan[i][0]);
            ground_corner(&v[2], model_at[fan[i][1]], 0, col, fan[i][1]);
            ground_depth_mode(GROUND_DEPTH_TESTED, 0.0f);
            PsyX_Mesh_Add(0x22, 0, 0, v);
            alphaville_effect_shapes[EFFECT_EXHAUST >> 8]++;
        }
        effect_end(w, z, p);
    }
    addPrim(w->ot + z, plr_exhaust_tpages[d] + k * 8);
}

/* The rain, the stars and the debris, which obj_draw_all draws itself,
   after everything else: by its rules. */
static void effects_rain(Scratch3F24 *w, int count)
{
    double view[3][3];
    DR_PSYX_MESH *p;
    int i, k, n;

    if (count == 0 || map_high != 0)
        return;
    effect_view(view);
    p = effect_begin(EFFECT_RAIN);
    if (!p)
        return;
    /* the last the game links is drawn first */
    for (i = count - 1; i >= 0; i--)
    {
        const RainDrop *a = &sky_rain[i];

        for (k = 2; k >= 0; k--)
        {
            const u32 col = *(const u32 *)&a->l[disp_buf][k].r0;
            PsyX_MeshVertex v[2];
            double e[2][3];

            if (a->vis[k] == 0)
                continue;
            for (n = 0; n < 2; n++)
            {
                const SVECTOR *s = &a->v[k * 2 + n];

                effect_turn(view, s->vx, s->vy, s->vz, NULL, e[n]);
                effect_corner(&v[n], e[n], 0, col, ((i * 6 + k * 2 + n) & 0xFFFF));
            }
            if (effect_sz(e[0][2], 0) <= 0 || effect_sz(e[1][2], 0) <= 0)
                continue;
            PsyX_Mesh_Line(0x40 | ((col >> 24) & 2), v, 1.0f);
            alphaville_effect_shapes[EFFECT_RAIN >> 8]++;
        }
    }
    effect_end(w, 2, p);
}

static void effects_stars(Scratch3F24 *w, int count)
{
    double view[3][3];
    DR_PSYX_MESH *p;
    int i, k;

    if (count == 0 ||
        !(((flt_mission_flags & 0x40000) && map_high == 0) || ((flt_mission_flags & 0x80000) && map_high != 0)))
        return;
    if (!(map_high != 0 || (flt_mission_flags & 0x200000)))
        count >>= 2;
    effect_view(view);
    p = effect_begin(EFFECT_STARS);
    if (!p)
        return;
    for (i = count - 1; i >= 0; i--)
    {
        const SkyStar *a = &sky_stars[i];

        if (!((sys_frame_count + i) & a->mask))
            continue;
        for (k = 2; k >= 0; k--)
        {
            const u32 col = *(const u32 *)&a->t[disp_buf][k].r0;
            PsyX_MeshVertex v;
            double e[3];

            effect_turn(view, a->v[k].vx, a->v[k].vy, a->v[k].vz, NULL, e);
            if (effect_sz(e[2], 0) <= 0)
                continue;
            effect_corner(&v, e, 0, col, (i * 3 + k) & 0xFFFF);
            PsyX_Mesh_Point(0x60 | ((col >> 24) & 2), &v, 1.0f);
            alphaville_effect_shapes[EFFECT_STARS >> 8]++;
        }
    }
    effect_end(w, 0x87F, p);
}

static void effects_debris(Scratch3F24 *w, int count)
{
    double view[3][3];
    int i, j, k;

    effect_view(view);
    for (i = 0; i < count; i++)
    {
        const FxDebris *b = &fx_debris[i];
        const u32 col = *(const u32 *)&b->tri[disp_buf].r0, dot = *(const u32 *)&b->dot[disp_buf].r0;
        PsyX_MeshVertex v[3];
        DR_PSYX_MESH *p;
        MATRIX m;
        SVECTOR sv;
        double own[3][3], r[3][3], place[3], c[3][3];
        int dist, near, d = 0;

        if (!(b->flags & 0x100) || !effect_place(&b->x, view, &dist, place))
            continue;
        near = dist <= 0xEFFFF;
        sv.vx = b->angle1;
        sv.vy = b->angle2;
        sv.vz = b->f64;
        RotMatrixYXZ(&sv, &m);
        effect_matrix(&m, own);
        for (j = 0; j < 3; j++)
            for (k = 0; k < 3; k++)
                r[j][k] = view[j][0] * own[0][k] + view[j][1] * own[1][k] + view[j][2] * own[2][k];
        for (k = 0; k < 3; k++)
        {
            const SVECTOR *s = &b->v[near][k];
            const double scale = near ? 0.25 : 1.0;
            int sz;

            effect_turn(r, s->vx * scale, s->vy * scale, s->vz * scale, place, c[k]);
            sz = effect_sz(c[k][2], near);
            if (d < sz)
                d = sz;
            effect_corner(&v[k], c[k], 0, col, k);
        }
        d >>= near ? 6 : 4;
        if (d == 0 || d >= distance_entries())
            continue;
        p = effect_begin(EFFECT_DEBRIS + i);
        if (!p)
            continue;
        /* the game links the triangle, then the dot: the dot is drawn
           first */
        {
            PsyX_MeshVertex at = v[0];

            at.r = dot & 0xFF;
            at.g = (dot >> 8) & 0xFF;
            at.b = (dot >> 16) & 0xFF;
            at.n = 3;
            ground_depth_mode((dot >> 24) & 2 ? GROUND_DEPTH_TESTED : GROUND_DEPTH_WRITTEN, 0.0f);
            PsyX_Mesh_Point(0x60 | ((dot >> 24) & 2), &at, 1.0f);
        }
        ground_depth_mode((col >> 24) & 2 ? GROUND_DEPTH_TESTED : GROUND_DEPTH_WRITTEN, 0.0f);
        PsyX_Mesh_Add(0x20 | ((col >> 24) & 2), 0, 0, v);
        alphaville_effect_shapes[EFFECT_DEBRIS >> 8] += 2;
        effect_end(w, d, p);
    }
}

/* The game's obj_draw_all with its rain, stars and debris left out, then
   those as meshes, in its order. */
static void effects_game(void (*game)(void))
{
    const int rain = sky_rain_count, stars = sky_star_count, debris = fx_debris_count;

    if (!effects_native())
    {
        game();
        return;
    }
    sky_rain_count = sky_star_count = fx_debris_count = 0;
    game();
    sky_rain_count = rain;
    sky_star_count = stars;
    fx_debris_count = debris;
    effects_rain(FLT_SCRATCH, rain);
    effects_stars(FLT_SCRATCH, stars);
    effects_debris(FLT_SCRATCH, debris);
}
