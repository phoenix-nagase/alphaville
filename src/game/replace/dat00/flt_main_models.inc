/* --- The models as meshes (docs/native-3d.md; a part of flt_main.c)

   With vertices=native (docs/settings.md) the models obj_draw_all draws
   are not projected by the GTE into the console's flat polygons either:
   the missiles and the actors (mdl_draw_ft, the middle and far models and
   the far missile, a colour a face; mdl_draw_gt, the near ones, a colour a
   corner) and the parts of the player's aircraft seen from behind
   (mdl_draw_lit, lit by the GTE). Each face is given to PsyCross as a mesh
   of its own (PsyX_Mesh_*, docs/architecture.md), its corners in the
   camera's space in floating point, linked into the order table where the
   game's polygon would have gone, as the ground's are
   (flt_main_ground.inc).

   The places. A model's vertices are turned by the GTE's rotation as
   obj_draw_all has set it for the model (the camera's times the model's
   own, in 4096ths) and moved by its translation without the game's
   roundings: for a missile and an actor, its place less the camera's with
   their fractions, bent by the earth's curve as the game bends it and
   turned by the camera (model_precise, which lists them as the game draws
   them); for a part of the aircraft behind it, the body's place less the
   part's offset turned by the controls' deflection, without
   obj_set_part_trans's rounding to a quarter unit. The view turned (the
   look, fx_spawn.c), rotation and translation are turned into the view's
   here, in floating point, not in the GTE. Each vertex, so placed by the
   game's matrices, is then turned into the camera's rotation in floating
   point (camera_fix, flt_main.c). A near model's vertices and
   translation are in quarter units; the mesh's are in units.

   What is drawn is what the game draws, face by face (mdl_draw_ft3 and the
   like, in Bellissima):
   - a face is drawn seen from its front: the camera on the side of the
     face's plane from which its first three corners run clockwise, the
     game's test of the corners on the screen, which holds for a face that
     reaches behind the camera too. Nothing is tested against the screen's
     edges, as in the game; PsyCross clips;
   - the order table's entry is the farthest corner's depth, whole, as the
     GTE has it: / 64 for the models in quarter units, halved and / 8 for
     those in units; none at entry 0 or from 0x880 (with distance=far a
     model in units may be past it, in the port's table that goes on from
     there: flt_main.c);
   - the colours are the face's: one, one a corner, or for the lit model
     what the GTE's light makes of each corner's normal (its NCT and NCS,
     with the light matrix obj_draw_all has set), the same values as the
     game's packets carry. With shading=pixel (the default) the lit model
     is lit at each pixel instead, by the same light on the normal there
     (model_light), the corners' colours kept for the motion trace and
     for where PsyCross cannot;
   - the view turned, the lit model's faces that face away are drawn from
     their backs after its fronts, lit as the side they show (their
     normals turned round), as back_faces draws them.

   The motion trace has each face's corners as its model's vertices, by
   their numbers in the model: the object is the model's number in the
   frame (the objects) or the part's (the player). */

/* The meshes' packets, a frame's for each display buffer. */
#define MODEL_MAX 16384
static DR_PSYX_MESH model_packets[2][MODEL_MAX];
static int model_count, model_backs;

/* The models' faces given as meshes since the start, and those left out
   for want of a packet (a development build says them when it quits). */
unsigned int alphaville_model_faces, alphaville_model_full;

/* The model being drawn: its vertices in the camera's space, in units,
   and their depths as the GTE has them, whole, in the model's own scale. */
static float model_at[0xA0][3];
static int model_sz[0xA0];

#ifdef ALPHAVILLE_DEVELOPMENT
/* --models-polygons (docs/release.md): the models left the game's polygons
   while the ground is meshes, for the tests that compare the two. */
extern int alphaville_develop_models_polygons;
#endif

static int models_native(void)
{
#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_models_polygons)
        return 0;
#endif
    return alphaville_vertices_native;
}

static void models_begin(void)
{
    model_count = 0;
    model_backs = 0;
}

/* The vertices of the n at s (SVECTORs) into model_at and model_sz. The
   GTE's rotation is the model's; its translation is place, when given,
   else the GTE's; with turned, both are turned into the look's view
   (view_turn). scale: the units of a vertex, 1 or a quarter. Each is then
   turned into the camera's rotation in floating point (camera_fix,
   flt_main.c); attached: the model is the player's aircraft behind the
   camera, or its exhausts, drawn in the game's camera's space and not
   from its place, which that camera carries with it (camera_attach). */
static void model_vertices(const short *s, int n, const double *place, int turned, float scale, int attached)
{
    MATRIX g;
    double r[3][3], t[3];
    const double most = scale == 1.0f ? (double)distance_depth() : 65535.0;
    int i, j, k;

    gte_ReadRotMatrix(&g);
    for (i = 0; i < 3; i++)
    {
        t[i] = place ? place[i] : (double)g.t[i];
        for (j = 0; j < 3; j++)
            r[i][j] = g.m[i][j] / 4096.0;
    }
    attached = attached && camera_fixed;
    if (turned && !attached)
    {
        double tr[3][3], tt[3];

        for (i = 0; i < 3; i++)
        {
            for (j = 0; j < 3; j++)
                tr[i][j] = (view_turn.m[i][0] * r[0][j] + view_turn.m[i][1] * r[1][j] +
                            view_turn.m[i][2] * r[2][j]) / 4096.0;
            tt[i] = (view_turn.m[i][0] * t[0] + view_turn.m[i][1] * t[1] + view_turn.m[i][2] * t[2]) / 4096.0 +
                    view_turn.t[i];
        }
        memcpy(r, tr, sizeof r);
        memcpy(t, tt, sizeof t);
    }
    for (k = 0; k < n; k++, s += 4)
    {
        double c[3];

        for (i = 0; i < 3; i++)
            c[i] = t[i] + r[i][0] * s[0] + r[i][1] * s[1] + r[i][2] * s[2];
        if (attached)
            camera_attach(c);
        else
            camera_fix(c, 1.0 / scale);
        model_at[k][0] = (float)c[0] * scale;
        model_at[k][1] = (float)c[1] * scale;
        model_at[k][2] = (float)c[2] * scale;
        /* (a model in units may be past the GTE's 65535 with distance=far) */
        model_sz[k] = !(c[2] > 0) ? 0 : c[2] >= most ? (int)most : (int)c[2];
    }
}

/* The lit model's corners lit per pixel (shading=pixel) since the start,
   and the most a corner's colour by the light's formula in floating point
   (what a pixel at the corner is drawn with, PsyX_Mesh_Normals) is from
   the GTE's (a development build works it out and says both when it
   quits). */
unsigned int alphaville_shading_lit;
double alphaville_shading_off;

#ifdef ALPHAVILLE_DEVELOPMENT
/* The colour of the normal s by the GTE's light as it is now, as NCS works
   it out but in floating point, against the GTE's own c. */
static void model_light_check(const short *s, u32 c)
{
    MATRIX l, lc;
    double ir[3];
    int i;

    gte_ReadLightMatrix(&l);
    gte_ReadColorMatrix(&lc);
    for (i = 0; i < 3; i++)
    {
        ir[i] = (l.m[i][0] * (double)s[0] + l.m[i][1] * (double)s[1] + l.m[i][2] * (double)s[2]) / 4096.0;
        ir[i] = ir[i] < 0 ? 0 : ir[i] > 32767 ? 32767 : ir[i];
    }
    for (i = 0; i < 3; i++)
    {
        double x = (l.t[i] + (lc.m[i][0] * ir[0] + lc.m[i][1] * ir[1] + lc.m[i][2] * ir[2]) / 4096.0) / 16.0;
        const double off = fabs((x < 0 ? 0 : x > 255 ? 255 : x) - (double)((c >> (i * 8)) & 0xFF));

        if (alphaville_shading_off < off)
            alphaville_shading_off = off;
    }
}
#endif

/* The colours the GTE's light gives the n normals nv names (a byte each)
   of the list u, turned round for a face's back: its NCT for the first
   three and NCS for a fourth, as mdl_draw_lit_gt3 and mdl_draw_lit_quads.
   With pixel, the normals are also given to PsyCross for the polygon
   added next (PsyX_Mesh_Normals): it is lit by the same light at each
   pixel, the normal there the corners' run across the face and made a
   normal's length again, and the colours here are what a pixel at a
   corner comes to, within the GTE's rounding. The normals are the
   model's own, not turned: the light is in the aircraft's axes
   (obj_draw_all turns the sun's direction into them), the same for every
   part, whatever the controls have turned it by, as the game has it. */
static void model_light(const unsigned char *u, u32 nv, int n, int back, u32 col[4], int pixel)
{
    SVECTOR v[4];
    CVECTOR c[4];
    int code = 0x34808080;
    int k;

    for (k = 0; k < 4; k++)
    {
        const short *s = (const short *)(u + ((nv >> (k * 8)) & 0xFF) * 8);

        v[k].vx = back ? (short)-s[0] : s[0];
        v[k].vy = back ? (short)-s[1] : s[1];
        v[k].vz = back ? (short)-s[2] : s[2];
        v[k].pad = 0;
    }
    gte_ldrgb(&code);
    gte_ldv3(&v[0], &v[1], &v[2]);
    gte_nct();
    gte_strgb3(&c[0], &c[1], &c[2]);
    if (n == 4)
    {
        gte_ldv0(&v[3]);
        gte_ncs();
        gte_strgb(&c[3]);
    }
    for (k = 0; k < n; k++)
        col[k] = c[k].r | c[k].g << 8 | c[k].b << 16;
    if (pixel)
    {
        short normal[4][3];

        for (k = 0; k < 4; k++)
        {
            normal[k][0] = v[k].vx;
            normal[k][1] = v[k].vy;
            normal[k][2] = v[k].vz;
#ifdef ALPHAVILLE_DEVELOPMENT
            if (k < n)
                model_light_check(normal[k], col[k]);
#endif
        }
        PsyX_Mesh_Normals(&normal[0][0]);
        alphaville_shading_lit += n;
    }
}

/* --- The whole model lit by the sun (model=remastered; docs/models.md)

   The game lights one model, the player's aircraft seen from behind
   (mdl_draw_lit), whose data has a normal for each corner; its whole
   model, which the replays and model=replay draw, has a fixed shade a
   corner and no normals. Here the normals are worked out from the whole
   model's own faces, each time it is drawn, and it is lit as the other
   is: by the same light (model_light), per pixel with shading=pixel.

   A face's normal is across its first three corners, away from the side
   they run clockwise from (a quad's the sum over its two triangles). A
   corner's normal is the sum of the normals of the faces about its place,
   each as large as its face (vertices at one place count as one: the
   model repeats a place where the texture changes), so a curved skin is
   lit smoothly; where that is more than SUN_CREASE from the face's own (a
   wing's edge, the fin's root) the corner keeps its face's normal, and
   the edge stays an edge. */
#define SUN_FACES 512
#define SUN_CREASE 0.5 /* the cosine of 60 degrees */
static short sun_normals[SUN_FACES][4][4];
static int model_sun; /* the model being drawn is lit so */

/* Its faces lit so since the start (the settings' log). */
unsigned int alphaville_model_sunlit;

static void sun_cross(const short *a, const short *b, const short *c, double sign, double out[3])
{
    const double u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, v[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };

    out[0] += sign * (u[1] * v[2] - u[2] * v[1]);
    out[1] += sign * (u[2] * v[0] - u[0] * v[2]);
    out[2] += sign * (u[0] * v[1] - u[1] * v[0]);
}

/* The normals of the near model a's faces' corners into sun_normals, of
   the GTE's length (4096); 0 when it has more faces than the table. */
static int sun_prepare(const unsigned char *a)
{
    static double face[SUN_FACES][3], sum[0xA0][3];
    static unsigned char place[0xA0];
    const MdlHead *p = (const MdlHead *)a;
    const short *s = (const short *)(a + sizeof(MdlHead));
    const u32 *rec = (const u32 *)(a + p->faces);
    const int faces = p->ntri + p->nquad;
    int f, i, j, k;

    if (faces > SUN_FACES || p->nvert >= 0xA0)
        return 0;
    for (i = 0; i < p->nvert; i++)
    {
        /* the first vertex at its place */
        for (j = 0; j < i; j++)
            if (s[j * 4] == s[i * 4] && s[j * 4 + 1] == s[i * 4 + 1] && s[j * 4 + 2] == s[i * 4 + 2])
                break;
        place[i] = (unsigned char)j;
        sum[i][0] = sum[i][1] = sum[i][2] = 0;
    }
    for (f = 0; f < faces; f++)
    {
        const int corners = f < p->ntri ? 3 : 4;
        const u32 idx = rec[f < p->ntri ? f * 7 : p->ntri * 7 + (f - p->ntri) * 9];
        int n[4];

        face[f][0] = face[f][1] = face[f][2] = 0;
        for (k = 0; k < corners; k++)
            n[k] = (idx >> (k * 8)) & 0xFF;
        for (k = 0; k < corners; k++)
            if (n[k] >= p->nvert)
                break;
        if (k < corners)
            continue;
        sun_cross(s + n[0] * 4, s + n[1] * 4, s + n[2] * 4, -1.0, face[f]);
        if (corners == 4)
            sun_cross(s + n[1] * 4, s + n[2] * 4, s + n[3] * 4, 1.0, face[f]);
        for (k = 0; k < corners; k++)
            for (j = 0; j < 3; j++)
                sum[place[n[k]]][j] += face[f][j];
    }
    for (f = 0; f < faces; f++)
    {
        const int corners = f < p->ntri ? 3 : 4;
        const u32 idx = rec[f < p->ntri ? f * 7 : p->ntri * 7 + (f - p->ntri) * 9];
        const double fl = sqrt(face[f][0] * face[f][0] + face[f][1] * face[f][1] + face[f][2] * face[f][2]);

        for (k = 0; k < 4; k++)
        {
            const int n = (idx >> (k * 8)) & 0xFF;
            const double *v = k < corners && n < p->nvert ? sum[place[n]] : face[f];
            double l = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

            if (fl > 0 && (l == 0 || (v[0] * face[f][0] + v[1] * face[f][1] + v[2] * face[f][2]) < SUN_CREASE * l * fl))
            {
                v = face[f];
                l = fl;
            }
            for (j = 0; j < 3; j++)
                sun_normals[f][k][j] = l > 0 ? (short)floor(v[j] / l * 4096.0 + 0.5) : 0;
            sun_normals[f][k][3] = 0;
        }
    }
    return 1;
}

/* The faces of the model a of the kind, its vertices in model_at: the
   triangles' records, then the quads', as the game adds them; back: the
   lit model's faces that face away, from their backs. */
static void model_faces(const unsigned char *a, Scratch3F24 *w, int kind, int back)
{
    const MdlHead *p = (const MdlHead *)a;
    const u32 *rec = (const u32 *)(a + (kind == MODEL_LIT ? ((const MdlHeadLit *)a)->faces : p->faces));
    const unsigned char *normals = kind == MODEL_LIT ? a + ((const MdlHeadLit *)a)->normals : NULL;
    const int pixel = shading_pixel();
    int f;

    for (f = 0; f < p->ntri + p->nquad; f++)
    {
        const int corners = f < p->ntri ? 3 : 4;
        /* a record: the vertices, a byte each; the colour, one a corner
           for the near model, or the lit model's normals; a texture word a
           corner */
        const int ncol = kind == MODEL_GT ? corners : 1;
        const u32 *cols = rec + 1, *uv = cols + ncol;
        const u32 idx = rec[0];
        const float *c[4];
        PsyX_MeshVertex v[4];
        u32 col[4];
        double det;
        int n[4];
        int k, m = 0, code, tpage, clut, lit = 0;

        rec = uv + corners;
        for (k = 0; k < corners; k++)
        {
            n[k] = (idx >> (k * 8)) & 0xFF;
            if (n[k] >= 0xA0)
                break;
            c[k] = model_at[n[k]];
            if (m < model_sz[n[k]])
                m = model_sz[n[k]];
        }
        if (k < corners)
            continue;
        det = (double)c[0][0] * ((double)c[1][1] * c[2][2] - (double)c[1][2] * c[2][1]) -
              (double)c[0][1] * ((double)c[1][0] * c[2][2] - (double)c[1][2] * c[2][0]) +
              (double)c[0][2] * ((double)c[1][0] * c[2][1] - (double)c[1][1] * c[2][0]);
        if (back ? !(det < 0) : !(det > 0))
            continue;
        m = kind == MODEL_FT ? (m >> 1) >> 3 : m >> 6;
        if (m == 0 || m >= (kind == MODEL_FT ? distance_entries() : 0x880))
            continue;
        tpage = uv[1] >> 16;
        clut = uv[0] >> 16;
        if (kind == MODEL_LIT)
        {
            if (corners == 4 && !(uv[2] & 0x2000000))
            {
                /* a flat quad, its colour and code the record's */
                code = cols[0] >> 24;
                col[0] = col[1] = col[2] = col[3] = cols[0];
                tpage = clut = 0;
            }
            else
            {
                code = corners == 4 ? 0x3C : 0x34;
                lit = 1;
            }
        }
        else
        {
            code = cols[0] >> 24;
            for (k = 0; k < corners; k++)
                col[k] = cols[kind == MODEL_GT ? k : 0];
            /* the whole model lit by the sun: the light's colours for the
               record's fixed shades */
            lit = model_sun && (code & 0x24) == 0x24 && !(code & 1);
        }
        if (model_count >= MODEL_MAX)
        {
            alphaville_model_full++;
            continue;
        }
        /* (the normals are for the polygon added next: lit once it is sure
           to be added) */
        if (lit && model_sun)
        {
            model_light((const unsigned char *)sun_normals[f], 0x03020100, corners, 0, col, pixel);
            alphaville_model_sunlit++;
        }
        else if (lit)
            model_light(normals, cols[0], corners, back, col, pixel);
        for (k = 0; k < corners; k++)
            ground_corner(&v[k], c[k], uv[k], col[k], n[k]);
        alphaville_model_faces++;
        if (back)
            model_backs++;
        /* by its depth; of faces in one plane, the later (ground_depth_mode) */
        ground_depth_mode(GROUND_DEPTH_WRITTEN, f * GROUND_DEPTH_STEP);
        PsyX_Mesh_Polygon(&model_packets[disp_buf][model_count], code, tpage, clut, v);
        addPrim(distance_entry(w, m), &model_packets[disp_buf][model_count]);
        model_count++;
    }
}

/* The model a of the kind (the game's mdl_draw_ft, mdl_draw_gt or
   mdl_draw_lit) as meshes: the GTE's rotation the model's, as obj_draw_all
   has set it; place its translation without the roundings, or NULL for
   the GTE's; turned: the lit model in the look's turned view, its backs
   drawn too. */
static void model_draw(const unsigned char *a, Scratch3F24 *w, int kind, const double *place, int turned)
{
    static const int tags[] = { 0x5920, 0x5930, 0x5940 };
    const MdlHead *p = (const MdlHead *)a;

    if (p->tag != tags[kind])
    {
        dbg_error++;
        return;
    }
    if (p->nvert >= 0x9F)
    {
        dbg_error = 1;
        return;
    }
    if (model_sun && !(kind == MODEL_GT && sun_prepare(a)))
        model_sun = 0;
    model_vertices((const short *)(a + (kind == MODEL_LIT ? sizeof(MdlHeadLit) : sizeof(MdlHead))), p->nvert, place,
                   turned, kind == MODEL_FT ? 1.0f : 0.25f, kind == MODEL_LIT);
    model_faces(a, w, kind, 0);
    if (turned)
        model_faces(a, w, kind, 1);
}
