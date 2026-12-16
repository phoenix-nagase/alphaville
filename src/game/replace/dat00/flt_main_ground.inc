/* --- The ground as meshes (docs/native-3d.md; a part of flt_main.c)

   With vertices=native (docs/settings.md) the ground's cells, low
   (map_draw_rows) and high (map_draw_rows_high), and the map's objects
   (map_draw_objs: the buildings and the like, whose models are of the
   cells' kind and drawn by the same functions) are not projected by the
   GTE into the console's flat polygons: each face is given to PsyCross as
   a mesh of its own (PsyX_Mesh_*, docs/architecture.md), its corners in
   the camera's space in floating point, linked into the order table where
   the game's polygon would have gone. PsyCross projects it, clips it at
   the camera and at the screen and lays its texture in perspective.

   The places are worked out from the camera's place without the game's
   roundings (to half a unit, then to two units; the height to two units),
   turned by the game's matrix and then into the camera's rotation in
   floating point (camera_fix, flt_main.c), and each vertex is bent by the
   earth's curve at its own place, as
   vertices=precise does for the GTE's table (cell_vertex), so that cells
   meet at the corners they share. The vertices are always the model's
   near list, in quarter units: the far list is the same points rounded to
   units. They are given to PsyCross in units, near and far alike. A map
   object is placed as a whole, from its place without the game's rounding
   to two units, bent by the curve at that place as the game bends it, its
   vertices turned by the camera's rotation and its own.

   What is drawn is what the game draws, face by face:
   - the cells the game's loops find, less those past its distance; a cell
     and a face whose corners are all past one side of the view are left
     out, by the view's planes through the camera (the game's test, by the
     pixels the vertices land on, also dropped what it projected wrongly
     from behind the camera: a cell under the aircraft, low);
   - a face is drawn seen from its front: the camera on the side of the
     face's plane from which its first three corners run clockwise, which
     is the game's test of the corners on the screen for a face before the
     camera, and holds for one that reaches behind it;
   - the order table's entry is the farthest corner's depth / 16, in
     units, as the game's (its near faces' depths are in quarter units,
     / 64); none at entry 0, and none from 0x880 for a far cell;
   - a far face past entry 0x780 has the neutral colour and its palette's
     faded copy, a step for every 16 entries; a far quad whose flags' low
     byte is 4 is fanned in four about its middle, each piece faded by its
     own depth (map_draw_quad_fan). With shading=pixel (the default) the
     fade is each pixel's, by its own depth, from the first palette and
     the face's own colour (ground_fog): no fan, and a face that reaches
     past the fog's end is drawn up to it;
   - with mipmapping=on or off (docs/settings.md) a face has its first
     set of places in the texture at every distance.
     The game's far face with bit 30 of its flags has the second set, a
     half-size copy of the same picture beside it in the page (the
     console's GPU takes the nearest texel, and a far face of the whole
     picture would glitter): two cells from the camera the ground changed
     from one picture to the other, the copy's texels twice as large and
     not quite the same. With mipmapping=on PsyCross mipmaps a mesh's
     texture where it is drawn smaller than it is (docs/architecture.md),
     so the whole picture serves far too; with off the far ground is the
     nearest texel of the whole picture, which glitters, but does not
     change as it comes closer. With mipmapping=console the far faces have
     the copy, as the game's;
   - no face is cut: where the game cuts a near face in four, again and
     again as it comes closer (map_subdiv_quad, map_subdiv_tri), it is
     drawn whole, with its own places in the texture;
   - a quad the game never cuts (level 0) is the GPU's: the triangles
     0 1 2 and 1 2 3. One it cuts when near is drawn, at every distance,
     as the triangles 0 1 3 and 0 3 2, which is what the game's cuts make
     of it: each cut puts the quad's middle half-way between corners 0 and
     3, in place and in the texture, so the pieces, cut again and again,
     come to those two triangles, and a quad that is not flat, or whose
     texture is not laid evenly across it, has another shape or texture
     than uncut. The game changes from one to the other where the cuts
     begin; here it is the near one throughout. Where the game cuts it
     (its level over the distance in cells) each of the two is drawn if
     it faces the camera, as the game tests each piece; elsewhere the
     game's test of the first three corners decides for both.

   The motion trace has each face's corners as its cell's or its object's
   vertices, by their numbers in the model; a fan's middle is 0x100 and
   the quad's number. */

extern int alphaville_vertices_native; /* src/game/config.c */
extern int alphaville_far_whole, alphaville_depth_on;
extern int alphaville_shading_pixel;

/* shading=pixel (docs/settings.md), where PsyCross can: the fog and the
   light worked out at each pixel (ground_fog below; model_faces,
   flt_main_models.inc). Asked for every cell and model, so the setting
   may change between any two frames. */
static int shading_pixel(void)
{
    return alphaville_shading_pixel && PsyX_Mesh_ShadingAvailable();
}

/* The fog, pixel by pixel (PsyX_Mesh_Fog), for the faces given while it
   is on: the ground's and the map objects'. The game fades a far face as
   a whole, by its farthest corner: from order-table entry 0x780 (a depth
   of 0x7800 units) it has one of 16 copies of its palette, a copy for
   every 16 entries (0x100 units), copy t on its way to the fog's colour
   by k (2 - k), k = t / 16 (fog_clut_fade, in the palettes' 32 shades);
   from entry 0x880 it is not drawn. Per pixel it is the same curve of the
   pixel's own depth, from the first palette: none up to 0x7800 units,
   k = (depth - 0x7800) / 0x1000 past it, and nothing drawn from 0x8800.
   At a depth where the game's steps are (a multiple of 0x100) a texel is
   that copy's colour, within the palettes' rounding. The fog's colour is
   the one the copies were made toward: the game's, in the palettes'
   shades as it rounds them.

   The face's own colour stays. The game gives a faded face the neutral
   colour for its own, a baked shade of 0x5A to 0x90 in the missions'
   data: a face turns as much brighter or darker, whole, where its
   farthest corner passes entry 0x780 (mission 1's sea, 0x88, darker by a
   sixteenth; mission 16's canyon, 0x5A to 0x7B, brighter by up to four
   tenths). Per pixel what fades is the texel times the face's own colour,
   so nothing changes where the fog begins, and the difference from the
   game's faded face is the face's shade on what is left of its texture:
   none for a neutral face, less the deeper in the fog. */
unsigned int alphaville_shading_fogged; /* the cells and objects given so, since the start */

/* Where the fog begins and ends, in units of depth: the game's 0x7800 and
   0x8800. With the draw distance's scale (flt_main.c) the end is as many
   times as far, with the ground's far edge, and the start where the fog's
   band stays as tall on the screen as the console's: over level ground a
   depth's place under the horizon goes by its reciprocal, so the
   reciprocals of start and end are as far apart as the console's. Twice
   as far the fog begins at 54972 units of 69632, four times as far at
   90824 of 139264: the last fifth and the last third of the way, where the
   console's is the last eighth. (By the same share of the way as the
   console's, the band would be a half and a quarter as tall, a hard edge
   on the horizon.) */
static float ground_fog_end(void)
{
    return (float)(0x8800 * distance_scale());
}

static float ground_fog_start(void)
{
    const double band = 1.0 / 0x7800 - 1.0 / 0x8800;

    if (distance_scale() == 1)
        return (float)0x7800;
    return (float)floor(1.0 / (1.0 / ground_fog_end() + band));
}

/* The fog's step of the whole depth d as the game's, in 256ths of the way
   through the fog: (d / 16 - 0x780) on the console, 16 to a palette's copy;
   0x100 and more is past its end. */
static int ground_fog_256(int d)
{
    const int start = (int)ground_fog_start(), end = (int)ground_fog_end();

    if (distance_scale() == 1)
        return d <= 0x7800 ? 0 : (d >> 4) - 0x780;
    return d <= start ? 0 : (int)((long long)(d - start) * 256 / (end - start));
}

static void ground_fog(int on)
{
    float rgb[3];
    int c[3], i;

    if (!on)
    {
        PsyX_Mesh_Fog(NULL, 0, 0, 0, 0);
        return;
    }
    c[0] = fog_r;
    c[1] = fog_g;
    c[2] = fog_b;
    for (i = 0; i < 3; i++)
        rgb[i] = (float)(((c[i] < 252 ? c[i] + 4 : c[i]) >> 3) << 3) / 255.0f;
    PsyX_Mesh_Fog(rgb, ground_fog_start(), ground_fog_end(), 1.0f, 1);
    alphaville_shading_fogged++;
}

/* The depth test of the meshes added from now on (PsyX_Mesh_Depth), with
   depth=on (docs/settings.md); off, none: the game's order alone.
   - What is not see-through is tested and its depth written
     (GROUND_DEPTH_WRITTEN): the ground, the map's objects, the models, the
     debris. The game's order still decides between faces in one plane: a
     face is `nearer` by a few millionths of its depth for each face before
     it in its model (GROUND_DEPTH_STEP), and a map object's by a
     two-thousandth more than the ground it stands on (GROUND_DEPTH_OBJECT).
   - What is see-through is tested and drawn after the scene's other meshes
     (GROUND_DEPTH_TESTED): the smoke, the explosions, the exhausts, the
     gun's rounds.
   - The shadow, the rain and the stars are in the game's order
     (GROUND_DEPTH_NONE): the shadow lies in the ground, the rain is about
     the camera, and the stars are drawn first. */
#define GROUND_DEPTH_NONE 0
#define GROUND_DEPTH_WRITTEN 1
#define GROUND_DEPTH_TESTED 2
#define GROUND_DEPTH_STEP 4.0e-6f
#define GROUND_DEPTH_OBJECT (1.0f / 2048.0f)

static void ground_depth_mode(int mode, float nearer)
{
    PsyX_Mesh_Depth(alphaville_depth_on ? mode : GROUND_DEPTH_NONE, nearer);
}

/* The GTE's projection in the flight (flt_init_gfx): the screen's
   distance and its middle. */
#define GROUND_SCREEN 384.0f
#define GROUND_MID_X 160.0f
#define GROUND_MID_Y 120.0f

/* The meshes' packets, a frame's for each display buffer. */
#define GROUND_MAX 16384
DR_PSYX_MESH alphaville_ground_packets[2][GROUND_MAX]; /* one for every release (replace.h) */
static int ground_count;

/* The ground's and the map objects' faces given as meshes since the
   start, and those left out for want of a packet (a development build
   says them when it quits). */
unsigned int alphaville_ground_faces, alphaville_ground_full;
/* The far faces drawn with the whole picture where the game has its
   half-size copy. */
unsigned int alphaville_ground_whole;

/* While map_draw draws the ground as meshes: 1 the low map, 2 the high;
   and the camera's place there without the roundings, in the cells' half
   units (across) and two-unit steps (the height). */
static int ground_native;
static double ground_cx, ground_cz, ground_h;
/* How much nearer the faces being drawn are tested (ground_depth_mode):
   0 a cell's, GROUND_DEPTH_OBJECT a map object's. */
static float ground_nearer;

/* The cell being drawn: its vertices in the camera's space, in units, and
   which of them are past each side of the view (a bit a vertex). */
static float ground_at[64][3];
static unsigned long long ground_left, ground_right, ground_above, ground_below;

static void ground_begin(int high)
{
    const int *pos = &cam_obj.m.pos.vx;

    ground_native = 0;
    if (!alphaville_vertices_native)
        return;
    ground_native = high ? 2 : 1;
    ground_count = 0;
    ground_cx = -(double)pos[0] / 2048.0;
    ground_cz = -(double)pos[2] / 2048.0;
    if (high)
    {
        /* map_draw: the pattern slides by the scrolls' rest */
        ground_cx += map_scroll_x % 4096;
        ground_cz += map_scroll_z % 4096;
        ground_h = ((double)(int)0xFC568000 - (double)pos[1]) / 8192.0;
    }
    else
        ground_h = -(double)pos[1] / 8192.0;
}

/* Whether the vertex k of ground_at is past each side of the view, into
   the masks: beyond the side's plane through the camera, which for a
   vertex before the camera is the game's test of its pixel (DISP_CLIP_*). */
static void ground_sides(int k)
{
    const float left = (float)DISP_CLIP_LEFT - GROUND_MID_X, right = (float)DISP_CLIP_RIGHT - GROUND_MID_X;
    const float top = (float)DISP_CLIP_TOP - GROUND_MID_Y, bottom = (float)DISP_CLIP_BOTTOM - GROUND_MID_Y;
    const float *o = ground_at[k];
    const float hx = o[0] * GROUND_SCREEN, hy = o[1] * GROUND_SCREEN;

    if (hx < left * o[2])
        ground_left |= 1ULL << k;
    if (hx >= right * o[2])
        ground_right |= 1ULL << k;
    if (hy < top * o[2])
        ground_above |= 1ULL << k;
    if (hy >= bottom * o[2])
        ground_below |= 1ULL << k;
}

/* The vertices of the model m of the cell at column i, row y of the
   game's loops, into ground_at, and the sides' masks. The cell's middle
   less the camera's place, in two-unit steps, as map_draw_rows and
   map_draw_rows_high work it out, without their roundings; each vertex
   bent by the curve at its own place. */
static void ground_vertices(const Scratch3F24 *w, const MapModel *m, int i, int y)
{
    const MATRIX *r = &w->s.map.cell_m;
    const short *s = (const short *)((const SVECTOR *)(m + 1) + m->nvert); /* the near list, after the far one */
    const double x0 = (ground_cx - (double)((0x80 - i) << 12) + 0x800) / 4.0;
    const double z0 = (ground_cz - (double)((y - 0x81) << 12) - 0x800) / 4.0;
    const int flat = ground_native == 1 && (flt_mission_flags & 0x400);
    int k, j;

    ground_left = ground_right = ground_above = ground_below = 0;
    for (k = 0; k < m->nvert && k < 64; k++, s += 4)
    {
        double p[3], c[3];
        float *o = ground_at[k];

        p[0] = x0 + s[0] / 8.0;
        p[1] = ground_h + s[1] / 8.0;
        p[2] = z0 + s[2] / 8.0;
        if (flat)
        {
            c[0] = p[0];
            c[1] = p[1];
            c[2] = p[2];
        }
        else if (ground_native == 2)
        {
            /* the high map's: bent twice as much along z, and the distance
               taken with that */
            c[2] = p[2] - p[2] / 64.0;
            c[0] = p[0] - p[0] / 128.0;
            c[1] = p[1] + sqrt(p[0] * p[0] + p[1] * p[1] + c[2] * c[2]) / 128.0;
        }
        else
            cell_curve(p, c);
        for (j = 0; j < 3; j++)
            p[j] = 2.0 * (r->m[j][0] * c[0] + r->m[j][1] * c[1] + r->m[j][2] * c[2]) / 4096.0;
        camera_fix(p, 1.0);
        for (j = 0; j < 3; j++)
            o[j] = (float)p[j];
        ground_sides(k);
    }
}

/* The vertices of a map object's model m (map_draw_objs: the object r,
   pos the camera's place), into ground_at, and the sides' masks. The
   object's place less the camera's, each without the game's rounding to
   two units, bent by the earth's curve as a whole, as the game bends it
   (obj_precise); its vertices turned by the GTE's rotation as
   map_draw_objs has set it, the camera's, times the object's own when it
   has one. */
static void ground_object_vertices(const Scratch3F24 *w, const MapModel *m, const MapObj *r, const int *pos)
{
    const MATRIX *cam = &w->s.map.cell_m;
    const short *s = (const short *)((const SVECTOR *)(m + 1) + m->nvert); /* the near list, after the far one */
    const double x = ((double)r->x - pos[0]) / 8192.0, y = ((double)r->y - pos[1]) / 8192.0,
                 z = ((double)r->z - pos[2]) / 8192.0;
    double c[3], t[3];
    MATRIX turn;
    int k, j;

    c[0] = x - x / 128.0;
    c[1] = y;
    if (r->flags & 0x1000000)
        c[1] += sqrt(x * x + y * y + z * z) / 128.0;
    c[2] = z - z / 128.0;
    for (j = 0; j < 3; j++)
        t[j] = 2.0 * (cam->m[j][0] * c[0] + cam->m[j][1] * c[1] + cam->m[j][2] * c[2]) / 4096.0;
    gte_ReadRotMatrix(&turn);
    ground_left = ground_right = ground_above = ground_below = 0;
    for (k = 0; k < m->nvert && k < 64; k++, s += 4)
    {
        double p[3];

        for (j = 0; j < 3; j++)
            p[j] = t[j] + (turn.m[j][0] * s[0] + turn.m[j][1] * s[1] + turn.m[j][2] * s[2]) / (4.0 * 4096.0);
        camera_fix(p, 1.0);
        for (j = 0; j < 3; j++)
            ground_at[k][j] = (float)p[j];
        ground_sides(k);
    }
}

/* Whether the vertices of mask are all past one side of the view. */
static int ground_outside(unsigned long long mask)
{
    return (ground_left & mask) == mask || (ground_right & mask) == mask ||
           (ground_above & mask) == mask || (ground_below & mask) == mask;
}

/* Whether the camera sees the triangle a b c from the side its corners run
   clockwise from: on the screen, for one before the camera, the GTE's
   normal clip above 0. */
static int ground_faces_camera(const float *a, const float *b, const float *c)
{
    const double det = (double)a[0] * ((double)b[1] * c[2] - (double)b[2] * c[1]) -
                       (double)a[1] * ((double)b[0] * c[2] - (double)b[2] * c[0]) +
                       (double)a[2] * ((double)b[0] * c[1] - (double)b[1] * c[0]);

    return det > 0;
}

/* A corner of a mesh's polygon: the place p, the texture word t (u in its
   low byte, v in the next), the vertex's number n. */
static void ground_corner(PsyX_MeshVertex *v, const float *p, u32 t, u32 col, int n)
{
    v->x = p[0];
    v->y = p[1];
    v->z = p[2];
    v->r = col & 0xFF;
    v->g = (col >> 8) & 0xFF;
    v->b = (col >> 16) & 0xFF;
    v->pad = 0;
    v->u = t & 0xFF;
    v->v = (t >> 8) & 0xFF;
    v->n = (unsigned short)n;
}

/* A packet for a mesh, or NULL when the frame's are used up. */
static DR_PSYX_MESH *ground_packet(void)
{
    if (ground_count >= GROUND_MAX)
    {
        alphaville_ground_full++;
        return NULL;
    }
    alphaville_ground_faces++;
    return &alphaville_ground_packets[disp_buf][ground_count++];
}

/* A cell past the console's distance (distance=far, flt_main_distance.inc)
   is one mesh, all its faces, at the entry of the farthest of them: there
   are 4 or 16 times as many cells as the console draws, and a packet a
   face would be as many times the packets. Between ground_cell_begin and
   ground_cell_end the faces are added to it. */
static DR_PSYX_MESH *ground_whole_cell;
static int ground_whole_entry;

static int ground_cell_begin(void)
{
    ground_whole_cell = ground_packet();
    if (!ground_whole_cell)
        return 0;
    ground_whole_entry = 0;
    PsyX_Mesh_Begin(ground_whole_cell);
    return 1;
}

static void ground_cell_end(Scratch3F24 *w)
{
    DR_PSYX_MESH *p = ground_whole_cell;

    ground_whole_cell = NULL;
    PsyX_Mesh_End();
    if (ground_whole_entry)
        addPrim(distance_entry(w, ground_whole_entry), p);
}

/* A polygon of code (0x24 a triangle, 0x2C a quad) to the order table's
   entry. */
static void ground_add(Scratch3F24 *w, int entry, int code, int tpage, int clut, const PsyX_MeshVertex *v)
{
    DR_PSYX_MESH *p;

    if (ground_whole_cell)
    {
        PsyX_Mesh_Add(code, tpage, clut, v);
        alphaville_ground_faces++;
        alphaville_distance_faces++;
        if (ground_whole_entry < entry)
            ground_whole_entry = entry;
        return;
    }
    p = ground_packet();
    if (!p)
        return;
    PsyX_Mesh_Polygon(p, code, tpage, clut, v);
    addPrim(distance_entry(w, entry), p);
}

/* A quad of the corners v as its triangles 0 1 3 (first) and 0 3 2
   (second), those asked for, in one mesh. */
static void ground_add_halves(Scratch3F24 *w, int entry, int tpage, int clut, const PsyX_MeshVertex *v, int first,
                              int second)
{
    DR_PSYX_MESH *p = ground_whole_cell ? ground_whole_cell : ground_packet();
    PsyX_MeshVertex t[3];

    if (!p)
        return;
    if (ground_whole_cell)
    {
        alphaville_ground_faces++;
        alphaville_distance_faces++;
        if (ground_whole_entry < entry)
            ground_whole_entry = entry;
    }
    else
        PsyX_Mesh_Begin(p);
    t[0] = v[0];
    if (first)
    {
        t[1] = v[1];
        t[2] = v[3];
        PsyX_Mesh_Add(0x24, tpage, clut, t);
    }
    if (second)
    {
        t[1] = v[3];
        t[2] = v[2];
        PsyX_Mesh_Add(0x24, tpage, clut, t);
    }
    if (ground_whole_cell)
        return;
    PsyX_Mesh_End();
    addPrim(distance_entry(w, entry), p);
}

/* A depth in units as the GTE has it: whole, 0 to 65535 (times the draw
   distance's scale). */
static int ground_depth(float z)
{
    const int most = distance_depth();

    return !(z > 0) ? 0 : z >= (float)most ? most : (int)z;
}

/* The order table's entry of a depth, as the game's: / 16. */
static int ground_entry(float z)
{
    return ground_depth(z) >> 4;
}

/* The fog's step of a fan's piece (map_draw_quad_fan): from the larger of
   its two corners' depths and the four corners' mean. */
static int ground_fan_step(float z0, float z1, int mean)
{
    int d = ground_depth(z0 > z1 ? z0 : z1);

    if (d < mean)
        d = mean;
    return ground_fog_256(d);
}

/* A far quad in the fog fanned in four about its middle, as
   map_draw_quad_fan: a-b-m, m-b-d, m-d-c and m-c-a, each with the fog's
   step of its own depth, from the first set of places in the texture. The
   middle is half-way between a and d, in place and in the texture (the
   game's sum of the halves), as the cuts' middle is, so that the fan is
   the quad's two triangles a b d and a d c, each in two: the game's is
   half-way between b and c on the screen, with the same place in the
   texture. */
static void ground_fan(Scratch3F24 *w, int entry, const MapFaceQ *a, const int *idx, int number)
{
    static const int piece[4][3] = { { 0, 1, 4 }, { 4, 1, 3 }, { 4, 3, 2 }, { 4, 2, 0 } };
    const u32 *t = (const u32 *)a->uv[0];
    const int tpage = t[1] >> 16, clut = t[0] >> 16;
    const float *p[5];
    float mid[3];
    u32 tex[5];
    int n[5];
    int k, j, mean = 0;

    for (k = 0; k < 4; k++)
    {
        p[k] = ground_at[idx[k]];
        tex[k] = t[k];
        n[k] = idx[k];
        mean += ground_depth(p[k][2]);
    }
    mean >>= 2;
    for (j = 0; j < 3; j++)
        mid[j] = (p[0][j] + p[3][j]) / 2;
    p[4] = mid;
    tex[4] = ((t[0] & 0xFEFE) >> 1) + ((t[3] & 0xFEFE) >> 1);
    n[4] = 0x100 + number;
    for (k = 0; k < 4; k++)
    {
        /* the piece's two corners of the quad: the game's depth is theirs
           and the four corners' mean */
        const int c0 = piece[k][0] == 4 ? piece[k][1] : piece[k][0];
        const int c1 = piece[k][2] == 4 ? piece[k][1] : piece[k][2];
        const int step = ground_fan_step(p[c0][2], p[c1][2], mean);
        PsyX_MeshVertex v[3];

        if (step >= 0x100)
            continue;
        for (j = 0; j < 3; j++)
            ground_corner(&v[j], p[piece[k][j]], tex[piece[k][j]], 0x808080, n[piece[k][j]]);
        ground_add(w, entry, 0x24, tpage, clut + ((step >> 4) & 0xF), v);
    }
}

/* The faces of the cell's model m, its vertices in ground_at: the
   triangles' records, then the quads', as the game adds them. near: a cell
   within 0x1000 (map_draw_tris_near, map_draw_quads_near), else far
   (map_draw_tris, map_draw_quads). */
static void ground_faces(Scratch3F24 *w, const MapModel *m, int near)
{
    const unsigned char *a = (const unsigned char *)m + m->faces;
    const int cells = w->dist >> 10;
    const int pixel = shading_pixel();
    const int last = distance_entries();
    const float fog_end = ground_fog_end();
    int f;

    if (pixel)
        ground_fog(1);
    for (f = 0; f < m->ntri + m->nquad; f++)
    {
        const int quad = f >= m->ntri;
        const int corners = quad ? 4 : 3;
        /* the triangles' records and the quads' start alike: the vertices,
           the colour, the first set of texture words */
        const MapFaceQ *q = (const MapFaceQ *)(quad ? a + m->ntri * sizeof(MapFaceT) + (f - m->ntri) * sizeof(MapFaceQ)
                                                    : a + f * sizeof(MapFaceT));
        const int flags = quad ? q->flags : ((const MapFaceT *)q)->flags;
        const u32 *t = (const u32 *)q->uv[0];
        const float *p[4];
        unsigned long long mask = 0;
        PsyX_MeshVertex v[4];
        u32 col = q->col;
        float far_z;
        int idx[4];
        int k, entry, front, clut, tpage, cut = 0;

        ground_depth_mode(GROUND_DEPTH_WRITTEN, ground_nearer + f * GROUND_DEPTH_STEP);
        for (k = 0; k < corners; k++)
        {
            idx[k] = (q->idx >> (k * 8)) & 0x3F;
            p[k] = ground_at[idx[k]];
            mask |= 1ULL << idx[k];
        }
        if (ground_outside(mask))
            continue;
        front = ground_faces_camera(p[0], p[1], p[2]);
        far_z = p[0][2];
        for (k = 1; k < corners; k++)
            if (far_z < p[k][2])
                far_z = p[k][2];
        entry = ground_entry(far_z);
        if (entry == 0)
            continue;
        tpage = t[1] >> 16;
        clut = t[0] >> 16;
        if (near)
        {
            if (entry >= 0x880)
                continue; /* past the table's end, where the game does not look */
            /* a face the game cuts here (its level over the distance in
               cells) is kept though it faces away, each piece then drawn
               if it faces the camera */
            cut = (flags & 7) > cells;
            if (!front && !(cut && quad))
                continue;
        }
        else
        {
            if (!front)
                continue;
            if (entry >= last)
            {
                /* past the fog's end at its farthest corner: not drawn by
                   the game. Per pixel, its part before the end is, the
                   rest cut there */
                if (!pixel)
                    continue;
                for (k = 0; k < corners; k++)
                    if (p[k][2] < fog_end)
                        break;
                if (k == corners)
                    continue; /* all of it past the end */
                entry = last - 1;
            }
            /* the game's far face with bit 30 of its flags has its second
               set of places in the texture, a half-size copy of the
               picture: here it keeps the first, as near (above) */
            if (flags & 0x40000000)
            {
                if (alphaville_far_whole)
                    alphaville_ground_whole++;
                else
                    t = (const u32 *)(quad ? q->uv[1] : ((const MapFaceT *)q)->uv[1]);
            }
            if (ground_fog_256(ground_depth(far_z)) >= 1) /* the game's: entry > 0x780 */
            {
                /* (per pixel a quad needs no fan to fade by its parts'
                   depths: it is drawn as the two triangles the fan is cut
                   from, below) */
                if (!pixel && quad && (flags & 0xFF) == 4)
                {
                    ground_fan(w, entry, q, idx, f - m->ntri);
                    continue;
                }
                if (!pixel)
                {
                    col = 0x808080;
                    clut += (ground_fog_256(ground_depth(far_z)) >> 4) & 0xF;
                }
            }
        }
        for (k = 0; k < corners; k++)
            ground_corner(&v[k], p[k], t[k], col, idx[k]);
        if (quad && (flags & 7))
        {
            /* a quad the game cuts when near: the two triangles its cuts
               come to */
            const int first = !cut || ground_faces_camera(p[0], p[1], p[3]);
            const int second = !cut || ground_faces_camera(p[0], p[3], p[2]);

            if (first || second)
                ground_add_halves(w, entry, tpage, clut, v, first, second);
            continue;
        }
        ground_add(w, entry, quad ? 0x2C : 0x24, tpage, clut, v);
    }
    if (pixel)
        ground_fog(0);
}

/* The cell at column i, row y of the game's loops, its model m, as
   meshes. */
static void ground_cell(Scratch3F24 *w, const MapModel *m, int i, int y)
{
    const unsigned long long all = m->nvert >= 64 ? ~0ULL : (1ULL << m->nvert) - 1;

    ground_vertices(w, m, i, y);
    if (ground_outside(all))
        return;
    ground_nearer = 0.0f;
    ground_faces(w, m, w->dist <= 0x1000);
}

/* A map object's model m, as meshes (map_draw_objs, which has set the
   GTE's rotation for it). */
static void ground_object(Scratch3F24 *w, const MapModel *m, const MapObj *r, const int *pos)
{
    ground_object_vertices(w, m, r, pos);
    if (ground_outside((1ULL << m->nvert) - 1))
        return;
    ground_nearer = GROUND_DEPTH_OBJECT;
    ground_faces(w, m, w->dist <= 0x1000);
}

/* The game's (Bellissima's flt_main.c), with the cells as meshes. */
void map_draw_rows_high(Scratch3F24 *w, int y, int idx, int h)
{
    int i, j, k, b;
    int x;
    MapModel *m;

    if (!ground_native)
    {
        BELLISSIMA(map_draw_rows_high)(w, y, idx, h);
        return;
    }
    if (distance_scale() > 1)
    {
        distance_cells(w, h, 1); /* further out (distance=far) */
        return;
    }
    for (; y <= w->s.map.area.box.z1; y++, idx++) {
        i = w->s.map.area.box.x0;
        j = 0;
        for (; i <= w->s.map.area.box.x1; i++, j++) {
            int b = 1 << j;
            if (w->s.map.area.box.rows[idx] & b)
                goto found;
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
        {
            int t = w->cz - ((y - 0x81) << 12) - 0x800;
            w->view.c.dz = (t >> 2) - (t >> 8);
        }
        w->view.c.row = (y + map_scroll_z / 4096) & 7;
        for (; j <= k; j++, i++) {
            {
                int x = (w->cx - ((0x80 - i) << 12) + 0x800) >> 2;
                w->view.c.dx = x;
                w->dist = x * x + h * h + w->view.c.dz * w->view.c.dz;
            }
            if (w->dist > 0x120F7800)
                continue;
            w->dist = SquareRoot0(w->dist);
            {
                int t = (i - map_scroll_x / 4096) & 7;
                w->view.c.col = t;
                m = (MapModel *)map_high_models[map_high_cells[(w->view.c.row << 3) | t]];
            }
            if (m->tag != 0x5907) {
                dbg_error++;
                continue;
            }
            if (m->nvert >= 0x20) {
                dbg_error |= 0x10;
                continue;
            }
            /* the pattern's cell, by its row and column in the plane, for
               the motion trace */
            PsyX_Trace_Object(ALPHAVILLE_TRACE_GROUND, ((y + map_scroll_z / 4096) & 0xFF) << 8 |
                                                           ((i - map_scroll_x / 4096) & 0xFF));
            ground_cell(w, m, i, y);
        }
    }
}
