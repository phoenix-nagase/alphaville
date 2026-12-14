/* The menus' models with a colour a corner (mmdl_draw_gt) as meshes, for
   the model viewer (the game's MODEL DISPLAY, which the Extras open:
   title_screens.c; docs/extras.md), with vertices=native (docs/settings.md).

   Why: the viewer shows one model large, turned at leisure, where the
   console's projection to whole pixels (or vertices=precise's, between
   them) leaves what the flight's models as meshes no longer have: a face
   whose corners fall in a line on the screen dropped, the textures across
   the screen and not in perspective (docs/native-3d.md, "The models,
   done").
   While the viewer draws its model (save_card.c, viewer_draw_model, which
   calls alphaville_mmdl_begin and alphaville_mmdl_end about it), each
   face is given to PsyCross as a mesh of its own, its corners in the
   camera's space in floating point, linked into the order table where the
   game's polygon would have gone, as the flight's models are
   (flt_main_models.inc):
   - the vertices turned and moved by the GTE's rotation and translation
     as cam_model_matrix_local set them, in units, without the GTE's
     rounding;
   - a face drawn seen from its front, the camera on the side of its plane
     from which its first three corners run clockwise (the game tests the
     corners on the screen);
   - the order table's entry the average of the corners' depths as the GTE
     has them, / 16, none at 0 or from 0x880, as the game's;
   - the code, the colours, the texture's places, page and palette the
     record's (with the page and palette the caller gives, as the game's);
   - with depthbuffer=on, drawn by depth (see-through faces tested, the others
     written), of faces in one plane the later.
   Elsewhere, the game's own: the hangar's aircraft, the wingman's and the
   shop's, the controller's model in KEY CONFIG (and, dark, the aircraft
   beside the hangar's, mmdl_draw_dark). With vertices=native and
   depthbuffer=on, each of the polygons it queued is drawn by its depths
   (PsyX_Depth_Add), the corners' as the GTE projected them, see-through
   faces tested, the others written, of faces in one plane the later, as
   the viewer's meshes are; and stays the game's packet, which the menus'
   frames between draw again. Why: the game orders the faces by their
   middles' depths, to a sixteenth of the GTE's depth units, and two that
   overlap, nearly as far, changed places in its table from one frame to
   the next as the model turned, the farther drawn over the nearer, then
   under it again: the model flickered through itself, at the console's
   rate and at the display's (docs/refresh-rate.md).
   With vertices=precise or console, the game's own.

   The hangar's stat bars (acsel_draw_gauges), their frame and their
   labels, drawn from the console's left edge, as the game's, then placed
   by the hud setting (view.c, alphaville_view_panel_begin): with
   hud=edges at the window's left edge, as the flight HUD's corners,
   with hud=center at the console's, and either way at the console's
   length. Why: a shape the game draws to the display's edge is widened to
   the margins' (docs/architecture.md, "Widescreen"), and the bars, which
   start there, ran on past where the console's screen ended them. */
REPLACES(mmdl_draw_gt)
REPLACES(acsel_draw_gauges)
REPLACES(mmdl_draw_dark)

/* PsyCross's meshes (PsyX_public.h), as flt_main.c declares them. */
typedef struct
{
    float x, y, z;
    unsigned char r, g, b, pad;
    unsigned char u, v;
    unsigned short n;
} PsyX_MeshVertex;
void PsyX_Mesh_Polygon(void *packet, int code, int tpage, int clut, const PsyX_MeshVertex *v);
void PsyX_Mesh_Depth(int mode, float nearer);
void PsyX_Depth_Add(const void *packet, int mode, float nearer);

extern int alphaville_vertices_native; /* src/game/config.c */
extern int alphaville_depth_on;

#define MMDL_DEPTH_NONE 0
#define MMDL_DEPTH_WRITTEN 1
#define MMDL_DEPTH_TESTED 2
#define MMDL_DEPTH_STEP 4.0e-6f

/* The meshes' packets, a frame's for each display buffer. */
#define MMDL_MAX 2048
DR_PSYX_MESH alphaville_mmdl_packets[2][MMDL_MAX]; /* one for every release (replace.h) */
static int mmdl_count;
static int mmdl_meshes;

/* The faces given as meshes in the viewer's last frame (a development
   build's log says them). */
int alphaville_mmdl_faces;

void alphaville_mmdl_begin(void)
{
    mmdl_meshes = alphaville_vertices_native;
    mmdl_count = 0;
}

void alphaville_mmdl_end(void)
{
    if (mmdl_meshes)
        PsyX_Mesh_Depth(MMDL_DEPTH_NONE, 0.0f);
    mmdl_meshes = 0;
    alphaville_mmdl_faces = mmdl_count;
}

/* The packets a model's drawing queued from start to end, its faces in the
   model's order from f on, drawn by their depths (with vertices=native and
   depthbuffer=on): see-through ones tested, the others written, the later of two
   faces in one plane in front. Returns the next face's number. */
static int mmdl_depth_add(const char *start, const char *end, int f)
{
    /* a textured packet's size by its code's quad and Gouraud bits: FT3, FT4, GT3, GT4 */
    static const unsigned char size[4] = {0x20, 0x28, 0x28, 0x34};
    const char *q;

    if (!alphaville_vertices_native || !alphaville_depth_on)
        return f;
    for (q = start; q < end; f++)
    {
        const int code = ((const P_TAG *)q)->code;

        PsyX_Depth_Add(q, (code & 2) ? MMDL_DEPTH_TESTED : MMDL_DEPTH_WRITTEN, f * MMDL_DEPTH_STEP);
        q += size[(code >> 3) & 3];
    }
    return f;
}

void mmdl_draw_gt(char *a0, int a1, int a2)
{
    static float at[256][3];
    static int sz[256];
    const MdlHead *p = (const MdlHead *)a0;
    const short *s = (const short *)(p + 1);
    const u32 *rec;
    MATRIX g;
    int i, f;

    if (!mmdl_meshes)
    {
        char *const gt3 = prim_gt3_next, *const gt4 = prim_gt4_next;

        BELLISSIMA(mmdl_draw_gt)(a0, a1, a2);
        /* its triangles' packets, then its quads' */
        f = mmdl_depth_add(gt3, prim_gt3_next, 0);
        mmdl_depth_add(gt4, prim_gt4_next, f);
        return;
    }

    gte_ReadRotMatrix(&g);
    for (i = 0; i < p->nvert; i++, s += 4)
    {
        int k;

        for (k = 0; k < 3; k++)
        {
            long m = (long)g.m[k][0] * s[0] + (long)g.m[k][1] * s[1] + (long)g.m[k][2] * s[2];

            at[i][k] = (float)(m / 4096.0 + g.t[k]);
            if (k == 2)
            {
                long z = (m >> 12) + g.t[2];

                sz[i] = z < 0 ? 0 : z > 0xFFFF ? 0xFFFF : (int)z;
            }
        }
    }
    /* as mmdl_draw_gt passes it on */
    if (a1 >= 0)
        a1 = (a1 & 1) ? 0xD : 0xC;

    rec = (const u32 *)(a0 + p->faces);
    for (f = 0; f < p->ntri + p->nquad; f++)
    {
        const int corners = f < p->ntri ? 3 : 4;
        const u32 idx = rec[0];
        const u32 *col = rec + 1, *uv = col + corners;
        const float *c[4];
        PsyX_MeshVertex v[4];
        int n[4];
        double det;
        u32 depth = 0;
        int k, code, tpage, clut;

        rec = uv + corners;
        for (k = 0; k < corners; k++)
        {
            n[k] = (idx >> (k * 8)) & 0xFF;
            c[k] = at[n[k]];
            depth += sz[n[k]];
        }
        det = (double)c[0][0] * ((double)c[1][1] * c[2][2] - (double)c[1][2] * c[2][1]) -
              (double)c[0][1] * ((double)c[1][0] * c[2][2] - (double)c[1][2] * c[2][0]) +
              (double)c[0][2] * ((double)c[1][0] * c[2][1] - (double)c[1][1] * c[2][0]);
        if (!(det > 0))
            continue;
        depth = (corners == 3 ? depth / 3 : depth >> 2) >> 4;
        if (depth == 0 || depth >= 0x880)
            continue;
        if (mmdl_count >= MMDL_MAX)
            break;
        code = col[0] >> 24;
        clut = uv[0] >> 16;
        tpage = uv[1] >> 16;
        if (a1 >= 0)
        {
            tpage = a1;
            if (a1 == 0xD)
                clut += 8;
            if (a2 == 1)
                clut += 4;
        }
        for (k = 0; k < corners; k++)
        {
            v[k].x = c[k][0];
            v[k].y = c[k][1];
            v[k].z = c[k][2];
            v[k].r = col[k] & 0xFF;
            v[k].g = (col[k] >> 8) & 0xFF;
            v[k].b = (col[k] >> 16) & 0xFF;
            v[k].pad = 0;
            v[k].u = uv[k] & 0xFF;
            v[k].v = (uv[k] >> 8) & 0xFF;
            v[k].n = (unsigned short)n[k];
        }
        PsyX_Mesh_Depth(!alphaville_depth_on ? MMDL_DEPTH_NONE : (code & 2) ? MMDL_DEPTH_TESTED : MMDL_DEPTH_WRITTEN,
                        f * MMDL_DEPTH_STEP);
        PsyX_Mesh_Polygon(&alphaville_mmdl_packets[disp_buf][mmdl_count], code, tpage, clut, v);
        addPrim(MMDL_VAL(ot) + depth, &alphaville_mmdl_packets[disp_buf][mmdl_count]);
        mmdl_count++;
    }
}

/* The aircraft beside the hangar's own, dark: drawn by their depths as the
   hangar's aircraft is (mmdl_draw_gt above). */
void mmdl_draw_dark(unsigned char *a, int flags, int arg)
{
    char *const start = MMDL_SCRATCH->prims + sys_prim_ofs;

    BELLISSIMA(mmdl_draw_dark)(a, flags, arg);
    mmdl_depth_add(start, MMDL_SCRATCH->prims + sys_prim_ofs, 0);
}

void acsel_draw_gauges(int arg0)
{
    const int tiles = menu_tile_count;
    const int texts = menu_text_count;
    int i;

    BELLISSIMA(acsel_draw_gauges)(arg0);
    alphaville_view_panel_begin();
    for (i = 0; i < 14; i++)
        alphaville_view_panel_add(&acsel_gauge_prims[disp_buf][i]);
    for (i = tiles; i < menu_tile_count; i++)
        alphaville_view_panel_add(&menu_tile_prims[disp_buf][i]);
    for (i = texts; i < menu_text_count; i++)
        alphaville_view_panel_add(menu_text_sprts[disp_buf] + i * 20);
}
