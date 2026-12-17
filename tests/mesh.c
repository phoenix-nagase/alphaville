/* PsyCross's meshes (PsyX_Mesh_* in PsyX_public.h; docs/architecture.md,
   "Meshes"), without the game or a disc: the same polygons drawn twice,
   projected by the geometry coprocessor into the console's packets and
   given as a mesh in the camera's space, must land at the same places.

       alphaville_mesh WORK          the motion trace's corners, no window;
                                     and PsyX_ThreadSeconds' precision
       alphaville_mesh WORK --gpu    the pixels drawn, in a hidden window,
                                     and the time a frame of each takes

   Without --gpu nothing is drawn: the ordering tables are parsed into the
   motion trace (PsyX_Trace_OTag) and the trace's corners compared. With
   it the frames are drawn at four times the console's resolution and read
   back: the pictures of the two must agree, and a quad that reaches
   behind the camera must cover the screen as far as the near plane, where
   the coprocessor has nothing to project. Where no window can be opened
   the test says it is skipped. */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libgte.h>
#include <libgpu.h>
#include <libetc.h>

#include "PsyX/PsyX_public.h"
#if defined(PSYX_GLES3) && !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
/* OpenGL ES 3.0, as Android draws (ALPHAVILLE_GLES): the system's library,
   no loader */
#include <GLES3/gl3.h>
#ifndef APIENTRY
#define APIENTRY GL_APIENTRY
#endif
#elif !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
#include "PsyX/common/glad.h"
#endif

static int failed;

#define CHECK(c)                                                         \
    do                                                                   \
    {                                                                    \
        if (!(c))                                                        \
        {                                                                \
            printf("mesh: %s:%d: failed: %s\n", __FILE__, __LINE__, #c); \
            failed++;                                                    \
        }                                                                \
    } while (0)

/* The packets and the tables, in one block the tags' 24 bits reach
   (PsyX_SetPrimBase): every packet, the scenes' single ones too. A tag
   holds the next packet's offset from the block's start, so a packet
   outside it, a static of its own, is lost: one placed before the block
   (as MSVC places a function's statics) is taken for one 16 MB on, past
   the program's end. */
#define POLYGONS 4000
#define OT_SLOTS 16
static struct
{
    u_long ot[2][OT_SLOTS];
    POLY_GT4 gt4[POLYGONS];
    DR_PSYX_MESH mesh[POLYGONS];
    TILE_1 nudged, tile;
    POLY_F4 backdrop, glass, hud;
    DR_TPAGE blend, page;
    LINE_F2 line, across;
    LINE_F3 corner[2];
    TILE fill, ground;
    POLY_FT4 console, quads[4], quad;
    SPRT sprite;
} arena;

#define SCREEN_W 320
#define SCREEN_H 240
#define GEOM_H 160
#define TEX_X 640
#define TEX_Y 0

static MATRIX camera;

/* A generator of the test's own: the same polygons on every host. */
static unsigned int seed = 0x2545F491u;

static int rnd(int low, int high)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return low + (int)(seed % (unsigned int)(high - low + 1));
}

/* The vertex in the camera's space, as the coprocessor has it before it
   drops the fractions: the translation plus the rotated vertex over 4096. */
static void to_camera(const SVECTOR *v, float out[3])
{
    int i;

    for (i = 0; i < 3; i++)
        out[i] = (float)((double)camera.t[i] +
                         ((double)camera.m[i][0] * v->vx + (double)camera.m[i][1] * v->vy +
                          (double)camera.m[i][2] * v->vz) / 4096.0);
}

typedef struct
{
    SVECTOR v[4];
    int code;
    unsigned char rgb[4][3];
    unsigned char uv[4][2];
} Shape;

static Shape shapes[POLYGONS];
static int shape_count;

/* Quads and triangles in front of the camera, of every polygon code, each
   small enough for the coprocessor to project whole. */
static void make_shapes(int count, int textured_only)
{
    static const int codes[] = { 0x20, 0x24, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C, 0x2E, 0x3D, 0x22, 0x3A };
    int k, i;

    shape_count = 0;
    while (shape_count < count)
    {
        Shape *s = &shapes[shape_count];
        int cx = rnd(-2500, 2500), cy = rnd(-1500, 1500), cz = rnd(-1500, 6000);
        float c[3];
        int ok = 1;

        s->code = textured_only ? 0x3C : codes[shape_count % (int)(sizeof codes / sizeof codes[0])];
        for (i = 0; i < 4; i++)
        {
            s->v[i].vx = (short)(cx + ((i & 1) ? 300 : -300) + rnd(-80, 80));
            s->v[i].vy = (short)(cy + rnd(-80, 80));
            s->v[i].vz = (short)(cz + ((i & 2) ? 300 : -300) + rnd(-80, 80));
            to_camera(&s->v[i], c);
            /* drawable both ways: no nearer than the coprocessor projects
               (half the screen's distance, and some), on its screen's range */
            if (c[2] < GEOM_H || fabsf(c[0] * GEOM_H / c[2]) > 600 || fabsf(c[1] * GEOM_H / c[2]) > 600)
                ok = 0;
            for (k = 0; k < 3; k++)
                s->rgb[i][k] = (unsigned char)rnd(40, 255);
            s->uv[i][0] = (unsigned char)((i & 1) ? 63 : 0);
            s->uv[i][1] = (unsigned char)((i & 2) ? 63 : 0);
        }
        if (ok)
            shape_count++;
    }
}

/* The shape as the console's packet, projected by the coprocessor; 0 if
   it would not project it. */
static int add_projected(u_long *ot, POLY_GT4 *packet, const Shape *s, int tpage)
{
    int sxy[4];
    long p, flag;
    int i, n = (s->code & 8) ? 4 : 3;

    for (i = 0; i < n; i++)
    {
        flag = 0;
        RotTransPers((SVECTOR *)&s->v[i], &sxy[i], &p, &flag);
        if ((unsigned int)flag & 0x80000000u)
            return 0;
    }

#define X(i) (short)(sxy[i] & 0xFFFF)
#define Y(i) (short)(sxy[i] >> 16)
    switch (s->code & 0x3C)
    {
    case 0x20:
    {
        POLY_F3 *q = (POLY_F3 *)packet;
        setPolyF3(q);
        setRGB0(q, s->rgb[0][0], s->rgb[0][1], s->rgb[0][2]);
        setXY3(q, X(0), Y(0), X(1), Y(1), X(2), Y(2));
        break;
    }
    case 0x24:
    {
        POLY_FT3 *q = (POLY_FT3 *)packet;
        setPolyFT3(q);
        setRGB0(q, s->rgb[0][0], s->rgb[0][1], s->rgb[0][2]);
        setXY3(q, X(0), Y(0), X(1), Y(1), X(2), Y(2));
        setUV3(q, s->uv[0][0], s->uv[0][1], s->uv[1][0], s->uv[1][1], s->uv[2][0], s->uv[2][1]);
        q->tpage = (u_short)tpage;
        q->clut = 0;
        break;
    }
    case 0x28:
    {
        POLY_F4 *q = (POLY_F4 *)packet;
        setPolyF4(q);
        setRGB0(q, s->rgb[0][0], s->rgb[0][1], s->rgb[0][2]);
        setXY4(q, X(0), Y(0), X(1), Y(1), X(2), Y(2), X(3), Y(3));
        break;
    }
    case 0x2C:
    {
        POLY_FT4 *q = (POLY_FT4 *)packet;
        setPolyFT4(q);
        setRGB0(q, s->rgb[0][0], s->rgb[0][1], s->rgb[0][2]);
        setXY4(q, X(0), Y(0), X(1), Y(1), X(2), Y(2), X(3), Y(3));
        setUV4(q, s->uv[0][0], s->uv[0][1], s->uv[1][0], s->uv[1][1], s->uv[2][0], s->uv[2][1],
               s->uv[3][0], s->uv[3][1]);
        q->tpage = (u_short)tpage;
        q->clut = 0;
        break;
    }
    case 0x30:
    {
        POLY_G3 *q = (POLY_G3 *)packet;
        setPolyG3(q);
        setRGB0(q, s->rgb[0][0], s->rgb[0][1], s->rgb[0][2]);
        setRGB1(q, s->rgb[1][0], s->rgb[1][1], s->rgb[1][2]);
        setRGB2(q, s->rgb[2][0], s->rgb[2][1], s->rgb[2][2]);
        setXY3(q, X(0), Y(0), X(1), Y(1), X(2), Y(2));
        break;
    }
    case 0x34:
    {
        POLY_GT3 *q = (POLY_GT3 *)packet;
        setPolyGT3(q);
        setRGB0(q, s->rgb[0][0], s->rgb[0][1], s->rgb[0][2]);
        setRGB1(q, s->rgb[1][0], s->rgb[1][1], s->rgb[1][2]);
        setRGB2(q, s->rgb[2][0], s->rgb[2][1], s->rgb[2][2]);
        setXY3(q, X(0), Y(0), X(1), Y(1), X(2), Y(2));
        setUV3(q, s->uv[0][0], s->uv[0][1], s->uv[1][0], s->uv[1][1], s->uv[2][0], s->uv[2][1]);
        q->tpage = (u_short)tpage;
        q->clut = 0;
        break;
    }
    case 0x38:
    {
        POLY_G4 *q = (POLY_G4 *)packet;
        setPolyG4(q);
        setRGB0(q, s->rgb[0][0], s->rgb[0][1], s->rgb[0][2]);
        setRGB1(q, s->rgb[1][0], s->rgb[1][1], s->rgb[1][2]);
        setRGB2(q, s->rgb[2][0], s->rgb[2][1], s->rgb[2][2]);
        setRGB3(q, s->rgb[3][0], s->rgb[3][1], s->rgb[3][2]);
        setXY4(q, X(0), Y(0), X(1), Y(1), X(2), Y(2), X(3), Y(3));
        break;
    }
    default:
    {
        POLY_GT4 *q = packet;
        setPolyGT4(q);
        setRGB0(q, s->rgb[0][0], s->rgb[0][1], s->rgb[0][2]);
        setRGB1(q, s->rgb[1][0], s->rgb[1][1], s->rgb[1][2]);
        setRGB2(q, s->rgb[2][0], s->rgb[2][1], s->rgb[2][2]);
        setRGB3(q, s->rgb[3][0], s->rgb[3][1], s->rgb[3][2]);
        setXY4(q, X(0), Y(0), X(1), Y(1), X(2), Y(2), X(3), Y(3));
        setUV4(q, s->uv[0][0], s->uv[0][1], s->uv[1][0], s->uv[1][1], s->uv[2][0], s->uv[2][1],
               s->uv[3][0], s->uv[3][1]);
        q->tpage = (u_short)tpage;
        q->clut = 0;
        break;
    }
    }
#undef X
#undef Y
    /* the code's own bits: semi-transparent, the texture unlit */
    ((P_TAG *)packet)->code = (u_char)s->code;
    addPrim(ot, packet);
    return 1;
}

/* The shape as a mesh of its own. */
static void add_mesh(u_long *ot, DR_PSYX_MESH *packet, const Shape *s, int tpage)
{
    PsyX_MeshVertex v[4];
    float c[3];
    int i;

    for (i = 0; i < 4; i++)
    {
        to_camera(&s->v[i], c);
        v[i].x = c[0];
        v[i].y = c[1];
        v[i].z = c[2];
        v[i].r = s->rgb[i][0];
        v[i].g = s->rgb[i][1];
        v[i].b = s->rgb[i][2];
        v[i].pad = 0;
        v[i].u = s->uv[i][0];
        v[i].v = s->uv[i][1];
        v[i].n = (unsigned short)i;
    }
    PsyX_Mesh_Polygon(packet, s->code, tpage, 0, v);
    addPrim(ot, packet);
}

static void set_camera(void)
{
    SVECTOR angles = { 190, -340, 75, 0 };

    RotMatrix(&angles, &camera);
    camera.t[0] = 40;
    camera.t[1] = -25;
    camera.t[2] = 2600;
    SetRotMatrix(&camera);
    SetTransMatrix(&camera);
    SetGeomOffset(SCREEN_W / 2, SCREEN_H / 2);
    SetGeomScreen(GEOM_H);
}

static void set_buffer(int y)
{
    DISPENV disp;
    DRAWENV draw;

    SetDefDispEnv(&disp, 0, y, SCREEN_W, SCREEN_H);
    SetDefDrawEnv(&draw, 0, y, SCREEN_W, SCREEN_H);
    PutDispEnv(&disp);
    PutDrawEnv(&draw);
}

/* Both tables built from the shapes: each shape an object of the trace's,
   its vertices numbered in the order they are projected. Shapes the
   coprocessor would not project are left out of both. */
static int build(u_long *projected, u_long *meshes, int tpage)
{
    int k, n = 0;

    ClearOTag(projected, OT_SLOTS);
    ClearOTag(meshes, OT_SLOTS);
    for (k = 0; k < shape_count; k++)
    {
        PsyX_Trace_Object(1, k);
        if (!add_projected(projected + 3, &arena.gt4[k], &shapes[k], tpage))
            continue;
        if (meshes)
            add_mesh(meshes + 3, &arena.mesh[k], &shapes[k], tpage);
        n++;
    }
    PsyX_Trace_Object(0, 0);
    return n;
}

/* The trace's scenes: each P record's code, texture, corners and ids. */
typedef struct
{
    int code, persp, corners, ids;
    unsigned int texture;
    float xy[4][2];
    char id[4][32];
} Record;

static Record *records[16];
static int record_count[16];

static int read_trace(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[512];
    int scene = -1;

    if (!f)
        return 0;
    while (fgets(line, sizeof line, f))
    {
        if (line[0] == 'S')
        {
            if (++scene >= 16)
                break;
            records[scene] = (Record *)calloc(POLYGONS + 16, sizeof(Record));
        }
        else if (line[0] == 'P' && scene >= 0 && record_count[scene] < POLYGONS + 16)
        {
            Record *r = &records[scene][record_count[scene]++];
            int list, used = 0, i;

            sscanf(line, "P %d %x %x %d %d%n", &list, (unsigned int *)&r->code, &r->texture, &r->persp,
                   &r->corners, &used);
            for (i = 0; i < r->corners && i < 4; i++)
            {
                int more = 0;

                sscanf(line + used, " %f %f %31s%n", &r->xy[i][0], &r->xy[i][1], r->id[i], &more);
                used += more;
                r->ids += r->id[i][0] != '-';
            }
        }
    }
    fclose(f);
    return scene + 1;
}

/* Scene `projected` against scene `meshes`: the same polygons in the same
   order, each corner at the same vertex and the same place. */
static void compare(int projected, int meshes, const char *what)
{
    int n = record_count[projected], k, i;
    int precise = 0, corners = 0, borrowed = 0;
    double worst = 0, worst_whole = 0, sum = 0;

    CHECK(n == record_count[meshes]);
    if (n != record_count[meshes])
        return;
    for (k = 0; k < n; k++)
    {
        const Record *a = &records[projected][k], *b = &records[meshes][k];

        CHECK(a->code == b->code && a->texture == b->texture && a->corners == b->corners);
        CHECK(b->persp == 1 && b->ids == b->corners);
        for (i = 0; i < a->corners && i < 4; i++)
        {
            double d = fmax(fabs(a->xy[i][0] - b->xy[i][0]), fabs(a->xy[i][1] - b->xy[i][1]));

            if (a->id[i][0] != '-')
            {
                /* drawn where the coprocessor projected it, between pixels;
                   or, two of the shape's vertices on one whole pixel, at
                   the other's place, which a mesh cannot do */
                if (strcmp(a->id[i], b->id[i]) != 0)
                {
                    borrowed++;
                    continue;
                }
                precise++;
                sum += d;
                if (d > worst)
                    worst = d;
            }
            else if (d > worst_whole)
                worst_whole = d;
        }
        corners += a->corners;
    }
    printf("mesh: %s: %d polygons, %d of %d corners projected between pixels: "
           "the meshes' %.5f pixels from them at most, %.6f on average; "
           "%.2f at most from the %d at their whole pixels; %d drawn at another vertex's place "
           "by the projected polygons\n",
           what, n, precise, corners, worst, precise ? sum / precise : 0.0, worst_whole,
           corners - precise - borrowed, borrowed);
    CHECK(n >= 300);
    CHECK(precise * 10 >= corners * 9);
    CHECK(borrowed * 100 < corners);
    /* the trace is written to a hundredth of a pixel */
    CHECK(worst < 0.011);
    CHECK(worst_whole < 1.5);
}

/* A quad of ground below the camera from far ahead of it to behind it:
   corners 2 and 3 behind. */
static void near_quad(PsyX_MeshVertex v[4], float depth)
{
    static const float x[4] = { -60000, 60000, -60000, 60000 };
    int i;

    memset(v, 0, 4 * sizeof v[0]);
    for (i = 0; i < 4; i++)
    {
        v[i].x = x[i];
        v[i].y = 100;
        v[i].z = i < 2 ? depth : -500;
        v[i].r = v[i].g = v[i].b = 255;
        v[i].n = (unsigned short)i;
    }
}

/* Lines and points (PsyX_Mesh_Line, PsyX_Mesh_Point): the ends of the
   first LINES shapes' first two corners, and their third corners as
   points, in one mesh, in that order; where the test's own arithmetic
   projects each, for the trace's scene to be compared with. One line more
   crosses the near plane. */
#define LINES 100
static float line_at[LINES][3][2];

static void flat_vertex(PsyX_MeshVertex *v, const SVECTOR *s, int n, float at[2])
{
    float c[3];

    to_camera(s, c);
    memset(v, 0, sizeof *v);
    v->x = c[0];
    v->y = c[1];
    v->z = c[2];
    v->r = 255;
    v->g = (unsigned char)(n * 80);
    v->b = 40;
    v->n = (unsigned short)n;
    if (at)
    {
        at[0] = SCREEN_W / 2 + c[0] * GEOM_H / c[2];
        at[1] = SCREEN_H / 2 + c[1] * GEOM_H / c[2];
    }
}

static int add_flat(u_long *ot, DR_PSYX_MESH *packet)
{
    PsyX_MeshVertex v[2];
    int k, n = 0;

    PsyX_Trace_Object(3, 0);
    PsyX_Mesh_Begin(packet);
    for (k = 0; k < LINES && k < shape_count; k++)
    {
        flat_vertex(&v[0], &shapes[k].v[0], 0, line_at[k][0]);
        flat_vertex(&v[1], &shapes[k].v[1], 1, line_at[k][1]);
        PsyX_Mesh_Line((k & 1) ? 0x50 : 0x42, v, 1.0f);
        flat_vertex(&v[0], &shapes[k].v[2], 2, line_at[k][2]);
        PsyX_Mesh_Point(0x60, v, 1.0f);
        n += 2;
    }
    /* from 1000 ahead to 500 behind, 50 below the camera */
    memset(v, 0, sizeof v);
    v[0].y = v[1].y = 50;
    v[0].z = 1000;
    v[1].z = -500;
    v[1].n = 1;
    PsyX_Mesh_Line(0x40, v, 1.0f);
    PsyX_Mesh_End();
    PsyX_Trace_Object(0, 0);
    addPrim(ot, packet);
    return n + 1;
}

/* The trace's scene of add_flat's mesh. */
static void compare_flat(int scene, int n)
{
    double worst = 0;
    int k, i;

    CHECK(record_count[scene] == n);
    if (record_count[scene] != n)
        return;
    for (k = 0; k < (n - 1) / 2; k++)
    {
        const Record *l = &records[scene][k * 2], *t = &records[scene][k * 2 + 1];

        CHECK(l->code == ((k & 1) ? 0x50 : 0x42) && l->corners == 2 && l->ids == 2 && l->persp == 1);
        CHECK(t->code == 0x60 && t->corners == 1 && t->ids == 1);
        CHECK(strcmp(l->id[0], "3:0:0") == 0 && strcmp(l->id[1], "3:0:1") == 0 && strcmp(t->id[0], "3:0:2") == 0);
        for (i = 0; i < 3; i++)
        {
            const float *got = i < 2 ? l->xy[i] : t->xy[0];
            double d = fmax(fabs(got[0] - line_at[k][i][0]), fabs(got[1] - line_at[k][i][1]));

            if (d > worst)
                worst = d;
        }
    }
    printf("mesh: %d lines and %d points: their ends %.5f pixels at most from where they are projected\n",
           (n - 1) / 2 + 1, (n - 1) / 2, worst);
    CHECK(worst < 0.011);
    {
        /* the end behind the camera: where its line through the camera
           meets the screen's plane, above the middle */
        const Record *r = &records[scene][n - 1];

        CHECK(r->code == 0x40 && r->corners == 2);
        CHECK(fabs(r->xy[0][1] - (SCREEN_H / 2 + 50.0 * GEOM_H / 1000)) < 0.011);
        CHECK(fabs(r->xy[1][1] - (SCREEN_H / 2 - 50.0 * GEOM_H / 500)) < 0.011);
    }
}

static double seconds(void)
{
    return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
}

static int compare_doubles(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;

    return x < y ? -1 : x > y;
}

/* The host's work for a frame of POLYGONS quads, without the drawing:
   each built (projected into a packet, or given as a mesh of its own) and
   its table parsed into the stream of vertices. */
static void time_parse(int tpage)
{
    double t[2] = { 0, 0 };
    int pass, f, k, frames = 50;

    make_shapes(POLYGONS, 1);
    for (pass = 0; pass < 2; pass++)
    {
        for (f = -5; f < frames; f++)
        {
            double start = seconds();

            ClearOTag(arena.ot[pass], OT_SLOTS);
            for (k = 0; k < shape_count; k++)
            {
                if (pass == 0)
                    add_projected(arena.ot[0] + 3, &arena.gt4[k], &shapes[k], tpage);
                else
                    add_mesh(arena.ot[1] + 3, &arena.mesh[k], &shapes[k], tpage);
            }
            PsyX_Trace_OTag(arena.ot[pass]);
            if (f >= 0)
                t[pass] += seconds() - start;
        }
    }
    printf("mesh: a frame of %d quads, built and parsed, not drawn: %.3f ms projected into packets, "
           "%.3f ms as meshes\n", POLYGONS, 1000 * t[0] / frames, 1000 * t[1] / frames);
}

/* PsyX_ThreadSeconds, which --frame-report's and --frame-times' CPU times
   are: to well under a millisecond (Windows' thread times count in the
   system clock's 15.6 ms, and read a frame's few milliseconds as 0 or
   15.6), and about the wall time of a thread kept busy. */
static void test_thread_seconds(void)
{
    double steps[21], wall, cpu, start;
    volatile unsigned int spin = 0;
    int i, n = (int)(sizeof steps / sizeof steps[0]);

    if (PsyX_ThreadSeconds() == 0)
    {
        printf("mesh: the system gives no thread time\n");
        return;
    }
    for (i = 0; i < n; i++)
    {
        double before = PsyX_ThreadSeconds();

        start = seconds();
        while (seconds() - start < 0.002)
            spin++;
        steps[i] = (PsyX_ThreadSeconds() - before) * 1000;
    }
    qsort(steps, (size_t)n, sizeof steps[0], compare_doubles);
    start = seconds();
    cpu = PsyX_ThreadSeconds();
    while (seconds() - start < 0.1)
        spin++;
    wall = (seconds() - start) * 1000;
    cpu = (PsyX_ThreadSeconds() - cpu) * 1000;
    printf("mesh: the thread's time over 2 ms kept busy: median %.3f ms (least %.3f, most %.3f); over %.1f ms: "
           "%.2f ms\n", steps[n / 2], steps[0], steps[n - 1], wall, cpu);
    CHECK(steps[n / 2] > 1.0 && steps[n / 2] < 3.0);
    /* a busy thread the system may set aside for a while, never more than
       the wall time */
    CHECK(cpu > wall * 0.5 && cpu < wall * 1.05 + 0.5);
}

static void test_trace(const char *work)
{
    char path[1024];
    unsigned int meshes, polygons, dropped, dropped_before;
    PsyX_MeshVertex v[4];
    int scenes, n, flat, tpage = getTPage(2, 0, TEX_X, TEX_Y);

    snprintf(path, sizeof path, "%s/mesh-trace.txt", work);
    CHECK(PsyX_Trace_Stream(path));

    set_camera();
    make_shapes(600, 0);

    /* scenes 0 and 1: the first buffer */
    set_buffer(0);
    n = build(arena.ot[0], arena.ot[1], tpage);
    PsyX_Trace_OTag(arena.ot[0]);
    PsyX_Trace_OTag(arena.ot[1]);

    /* scenes 2 and 3: the second buffer, below the first, and a drawing
       offset of the game's own */
    set_buffer(SCREEN_H);
    {
        DRAWENV draw;

        SetDefDrawEnv(&draw, 0, SCREEN_H, SCREEN_W, SCREEN_H);
        draw.ofs[0] = 8;
        draw.ofs[1] = SCREEN_H + 5;
        PutDrawEnv(&draw);
    }
    build(arena.ot[0], arena.ot[1], tpage);
    PsyX_Trace_OTag(arena.ot[0]);
    PsyX_Trace_OTag(arena.ot[1]);

    /* scene 4: a quad across the near plane is a polygon still, all four
       corners; scene 5, two scenes later, its packet draws nothing */
    PsyX_Mesh_Counts(&meshes, &polygons, &dropped_before);
    CHECK((int)meshes == 2 * n && (int)polygons == 2 * n && dropped_before == 0);
    set_buffer(SCREEN_H);
    ClearOTag(arena.ot[1], OT_SLOTS);
    near_quad(v, 4000);
    PsyX_Trace_Object(2, 7);
    PsyX_Mesh_Polygon(&arena.mesh[0], 0x28, 0, 0, v);
    PsyX_Trace_Object(0, 0);
    addPrim(arena.ot[1], &arena.mesh[0]);
    PsyX_Trace_OTag(arena.ot[1]);
    PsyX_Mesh_Counts(&meshes, &polygons, &dropped);
    CHECK((int)polygons == 2 * n + 1 && dropped == 0);
    PsyX_Trace_OTag(arena.ot[0]);
    PsyX_Trace_OTag(arena.ot[1]);
    PsyX_Mesh_Counts(&meshes, &polygons, &dropped);
    CHECK((int)polygons == 2 * n + 1 && dropped == 1);

    /* scene 7: lines and points */
    set_camera();
    ClearOTag(arena.ot[1], OT_SLOTS);
    flat = add_flat(arena.ot[1], &arena.mesh[1]);
    PsyX_Trace_OTag(arena.ot[1]);
    PsyX_Mesh_Counts(&meshes, &polygons, &dropped);
    CHECK((int)polygons == 2 * n + 1 + flat && dropped == 1);

    /* scenes 8 to 10: a packet nudged (PsyX_Nudge_Add) is drawn that part
       of a pixel off in the scene after the one it was nudged in, and at
       its whole pixels again in the next */
    {
        TILE_1 *const tile = &arena.nudged;

        setTile1(tile);
        setXY0(tile, 10, 20);
        ClearOTag(arena.ot[0], OT_SLOTS);
        addPrim(arena.ot[0], tile);
        PsyX_Nudge_Add(tile, 0.25f, -0.5f);
        PsyX_Trace_OTag(arena.ot[0]);
        PsyX_Trace_OTag(arena.ot[0]);
        PsyX_Trace_OTag(arena.ot[0]);
    }

    PsyX_Trace_Stream(NULL);
    time_parse(tpage);
    scenes = read_trace(path);
    CHECK(scenes == 11);
    if (scenes != 11)
        return;
    compare_flat(7, flat);
    CHECK(record_count[8] == 1 && record_count[9] == 1 && record_count[10] == 1);
    if (record_count[8] == 1 && record_count[9] == 1 && record_count[10] == 1)
    {
        CHECK(records[8][0].xy[0][0] == 10.0f && records[8][0].xy[0][1] == 20.0f);
        CHECK(records[9][0].xy[0][0] == 10.25f && records[9][0].xy[0][1] == 19.5f);
        CHECK(records[10][0].xy[0][0] == 10.0f && records[10][0].xy[0][1] == 20.0f);
    }
    compare(0, 1, "the first buffer");
    compare(2, 3, "the second buffer, offset");
    CHECK(record_count[4] == 1 && record_count[6] == 0);
    if (record_count[4] == 1)
    {
        const Record *r = &records[4][0];

        /* corners 0 and 1 on the horizon's side, where they fall; the
           trace's order is 0 1 3 2. The two behind the camera, 500 behind
           and 100 below it, are written where their lines through the
           camera meet the screen's plane: above the horizon */
        CHECK(r->code == 0x28 && r->corners == 4 && r->persp == 1);
        CHECK(strcmp(r->id[0], "2:7:0") == 0 && strcmp(r->id[2], "2:7:3") == 0);
        CHECK(fabs(r->xy[0][1] - (SCREEN_H / 2 + 100.0 * GEOM_H / 4000)) < 0.001);
        CHECK(fabs(r->xy[2][1] - (SCREEN_H / 2 - 100.0 * GEOM_H / 500)) < 0.001);
    }
}

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
/* The picture drawn so far, read from the frame's render target: the
   display's area of it, at the scale PsyCross draws at. */
static unsigned char *picture(int *w, int *h)
{
    GLint view[4];
    unsigned char *pixels;

    DrawSync(0);
    glGetIntegerv(GL_VIEWPORT, view);
    *w = view[2];
    *h = view[3];
    pixels = (unsigned char *)malloc((size_t)view[2] * view[3] * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(view[0], view[1], view[2], view[3], GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    return pixels;
}

/* The picture shown: the window's buffer the scene was drawn in, read after
   the scene's end (what a multisampled target, which cannot be read, is
   resolved for). */
static unsigned char *shown(int *w, int *h)
{
    unsigned char *pixels;

    SDL_GL_GetDrawableSize(SDL_GL_GetCurrentWindow(), w, h);
    pixels = (unsigned char *)malloc((size_t)*w * *h * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, *w, *h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    return pixels;
}

/* A quad facing the camera at depth 1000 (the camera's matrix the
   identity), its corners at (x0, y0) and (x1, y1) of the screen, its
   texture from (u0, v0) to (u1, v1). */
static void facing_quad(PsyX_MeshVertex v[4], int x0, int y0, int x1, int y1, int u0, int v0, int u1, int v1)
{
    int i;

    memset(v, 0, sizeof(PsyX_MeshVertex) * 4);
    for (i = 0; i < 4; i++)
    {
        const int right = i & 1, low = i >> 1;

        v[i].x = ((right ? x1 : x0) - SCREEN_W / 2) * 1000.0f / GEOM_H;
        v[i].y = ((low ? y1 : y0) - SCREEN_H / 2) * 1000.0f / GEOM_H;
        v[i].z = 1000.0f;
        v[i].r = v[i].g = v[i].b = 128;
        v[i].u = (unsigned char)(right ? u1 : u0);
        v[i].v = (unsigned char)(low ? v1 : v0);
        v[i].n = (unsigned short)i;
    }
}

static void frame(u_long *ot)
{
    RECT16 all = { 0, 0, SCREEN_W, SCREEN_H };

    ClearImage(&all, 0, 0, 0);
    DrawOTag(ot);
}

/* A texel's share of a pixel as PsyCross's sharp 2D textures take it: of
   the two texels a pixel covers along a row or a column, a share under a
   34th is none (a pixel whose side is on the line between two texels, give
   or take the arithmetic, is one texel whole). */
static double sharp_share(double s)
{
    s = (s - 0.5) * 1.0625 + 0.5;
    return s < 0.0 ? 0.0 : s > 1.0 ? 1.0 : s;
}

static int test_gpu(void)
{
    static u_short texture[64 * 64];
    RECT16 rect = { TEX_X, TEX_Y, 64, 64 };
    SDL_Window *probe;
    unsigned char *a, *b;
    int w, h, wb, hb, i, n, x, y, tpage = getTPage(2, 0, TEX_X, TEX_Y);
    long covered = 0, differ = 0, far = 0;
    PsyX_MeshVertex v[4];

    /* a window and a GL context of PsyCross's kind, or the test is skipped */
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        printf("alphaville-test: skipped: no display (%s)\n", SDL_GetError());
        return 0;
    }
#ifdef PSYX_GLES3
    /* asked for before the window is made, as PsyCross does: SDL chooses the
       window's EGL configuration as it makes it (macOS's EGL through ANGLE
       refuses an ES 3 context on one chosen otherwise) */
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#endif
    probe = SDL_CreateWindow("mesh", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!probe)
    {
        printf("alphaville-test: skipped: no window (%s)\n", SDL_GetError());
        return 0;
    }
#ifndef __EMSCRIPTEN__
    /* PsyCross's GL context (OpenGL 3, core), as it looks for one: a machine
       with no graphics card's driver (Windows CI) has only OpenGL 1.1, and
       there Windows gives a context of 1.1 when asked for 3: its version
       is read, not taken from what was asked */
    {
        typedef const unsigned char *(APIENTRY * GetString)(GLenum name);
        SDL_GLContext context = NULL;
        GetString get_string;
        const char *version = NULL;
        int minor;

#ifdef PSYX_GLES3
        /* OpenGL ES 3.0, whose version reads "OpenGL ES 3.x" */
        (void)minor;
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        context = SDL_GL_CreateContext(probe);
#else
        for (minor = 3; minor >= 0 && !context; minor--)
        {
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
            context = SDL_GL_CreateContext(probe);
        }
#endif
        get_string = context ? (GetString)SDL_GL_GetProcAddress("glGetString") : NULL;
        if (get_string)
            version = (const char *)get_string(GL_VERSION);
#ifdef PSYX_GLES3
        if (version && strncmp(version, "OpenGL ES ", 10) == 0)
            version += 10;
#endif
        if (!context || !version || atoi(version) < 3)
        {
            printf("alphaville-test: skipped: no OpenGL 3 context (%s)\n",
                   version ? version : SDL_GetError());
            if (context)
                SDL_GL_DeleteContext(context);
            SDL_DestroyWindow(probe);
            return 0;
        }
        SDL_GL_DeleteContext(context);
    }
#endif
    SDL_DestroyWindow(probe);

    PsyX_SetVirtualTime(1); /* the window hidden, no sound */
#ifdef ALPHAVILLE_POISON
    PsyX_SetPoison(1);
#endif
    PsyX_Initialise("mesh", 1280, 960, 0);
    if (!SDL_GL_GetCurrentContext())
    {
        printf("alphaville-test: skipped: no OpenGL context of PsyCross's kind\n");
        return 0;
    }
    SetVideoMode(MODE_NTSC);
    ResetGraph(0);
    SetDispMask(1);

    /* a texture of 16 bits, 64 texels square: a checker of 8, each square
       its own colour */
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++)
            texture[y * 64 + x] = (u_short)(0x8000 | (((x >> 3) * 4 + 3) << 10) | (((y >> 3) * 4 + 3) << 5) |
                                            (((x ^ y) & 8) ? 31 : 8));
    LoadImage(&rect, (u_long *)texture);

    set_camera();
    set_buffer(0);

    /* The same textured, shaded quads, projected and as meshes: the two
       pictures. Where a quad's corners are all projected between pixels
       (nine in ten) the two are the same triangles; the rest are drawn at
       whole pixels by the first, so the pictures differ along their edges. */
    make_shapes(400, 1);
    n = build(arena.ot[0], arena.ot[1], tpage);
    frame(arena.ot[0]);
    a = picture(&w, &h);
    PsyX_EndScene();
    build(arena.ot[0], arena.ot[1], tpage);
    frame(arena.ot[1]);
    b = picture(&wb, &hb);
    PsyX_EndScene();
    CHECK(w == wb && h == hb && w == SCREEN_W * 4 && h == SCREEN_H * 4);
    for (i = 0; i < w * h && w == wb && h == hb; i++)
    {
        int d = abs(a[i * 4] - b[i * 4]) + abs(a[i * 4 + 1] - b[i * 4 + 1]) + abs(a[i * 4 + 2] - b[i * 4 + 2]);

        covered += (b[i * 4] | b[i * 4 + 1] | b[i * 4 + 2]) != 0;
        differ += d != 0;
        far += d > 48;
    }
    printf("mesh: gpu: %d quads at %dx%d: %ld pixels covered, %ld differ from the projected "
           "polygons' picture (%.3f%%), %ld by more than a shade (%.3f%%)\n",
           n, w, h, covered, differ, 100.0 * differ / (covered ? covered : 1), far,
           100.0 * far / (covered ? covered : 1));
    CHECK(covered > (long)w * h / 20);
    CHECK(far * 100 < covered);
    free(a);
    free(b);

    /* The GL context lost and made again (PsyX_LoseContext, as Android's
       when the device does not keep it): the meshes drawn again in the new
       one are the same picture, VRAM's texture uploaded again from the
       CPU's copy; and every check after this one is made in the new
       context, with what PsyCross made again. */
    build(arena.ot[0], arena.ot[1], tpage);
    frame(arena.ot[1]);
    a = picture(&w, &h);
    PsyX_EndScene();
    CHECK(PsyX_LoseContext() == 1 && PsyX_ContextsMade() == 1);
    build(arena.ot[0], arena.ot[1], tpage);
    frame(arena.ot[1]);
    b = picture(&wb, &hb);
    PsyX_EndScene();
    differ = 0;
    for (i = 0; i < w * h && w == wb && h == hb; i++)
        differ += memcmp(a + i * 4, b + i * 4, 3) != 0;
    printf("mesh: gpu: the GL context lost and made again: %ld pixels of the meshes' picture differ\n", differ);
    CHECK(w == wb && h == hb && differ == 0);
    free(a);
    free(b);

    /* The ground from 4000 ahead to 500 behind, 100 below the camera: the
       screen from its far edge's row down, clipped at the near plane. The
       coprocessor cannot project the corners behind. */
    {
        SVECTOR behind = { 0, 0, 0, 0 };
        MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 100, -500 } };
        int sxy;
        long p, flag = 0;
        long white = 0, red = 0, expected;
        POLY_F4 *const backdrop = &arena.backdrop, *const glass = &arena.glass;

        SetRotMatrix(&id);
        SetTransMatrix(&id);
        RotTransPers(&behind, &sxy, &p, &flag);
        CHECK((unsigned int)flag & 0x80000000u);

        /* drawn after a console's polygon over the whole screen, red and
           opaque, in the same entry (the last linked is drawn first): the
           mesh covers it, as a polygon drawn later does, whatever their
           depths. A see-through polygon first, a pixel in the corner, as
           a game's frame has some: after one, PsyCross set the GL's depth
           test for the opaque ones, which a mesh, alone to have a depth,
           then failed wherever a polygon had been drawn */
        ClearOTag(arena.ot[1], OT_SLOTS);
        near_quad(v, 4000);
        PsyX_Mesh_Polygon(&arena.mesh[0], 0x28, 0, 0, v);
        addPrim(arena.ot[1], &arena.mesh[0]);
        setPolyF4(backdrop);
        setRGB0(backdrop, 200, 0, 0);
        setXYWH(backdrop, 0, 0, SCREEN_W, SCREEN_H);
        addPrim(arena.ot[1], backdrop);
        setPolyF4(glass);
        setSemiTrans(glass, 1);
        setRGB0(glass, 0, 0, 0);
        setXYWH(glass, 0, 0, 1, 1);
        addPrim(arena.ot[1], glass);
        frame(arena.ot[1]);
        a = picture(&w, &h);
        PsyX_EndScene();
        for (i = 0; i < w * h; i++)
        {
            white += a[i * 4] > 200 && a[i * 4 + 1] > 200 && a[i * 4 + 2] > 200;
            red += a[i * 4] > 150 && a[i * 4 + 1] < 50 && a[i * 4 + 2] < 50;
        }
        expected = (long)(w * (h - (SCREEN_H / 2 + 100.0 * GEOM_H / 4000) * 4));
        printf("mesh: gpu: a quad across the near plane covers %ld pixels, of %ld below its far edge, "
               "over a polygon drawn before it, which keeps %ld above\n",
               white, expected, red);
        CHECK(labs(white - expected) <= w);
        CHECK(labs(red - ((long)w * h - expected)) <= w);
        /* the first row the GL reads is the bottom one: covered */
        CHECK(a[0] > 200 && a[(w - 1) * 4] > 200);
        free(a);
    }

    /* Lines and points. A line across the screen's middle, 32 pixels
       long, and a point: as many pixels as the console's LINE_F2 and
       TILE_1 at the pixels they fall on, a pixel wide at four times the
       console's resolution. Then a line from ahead of the camera to behind
       it, straight down the screen from where its far end falls: drawn to
       the screen's edge, cut at the near plane. */
    {
        LINE_F2 *const line = &arena.line;
        TILE_1 *const tile = &arena.tile;
        MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };
        long got[3] = { 0, 0, 0 }, expected;
        int pass;

        SetRotMatrix(&id);
        SetTransMatrix(&id);
        for (pass = 0; pass < 3; pass++)
        {
            ClearOTag(arena.ot[1], OT_SLOTS);
            memset(v, 0, sizeof v);
            v[0].r = v[0].g = v[0].b = v[1].r = v[1].g = v[1].b = 255;
            if (pass == 0)
            {
                setLineF2(line);
                setRGB0(line, 255, 255, 255);
                setXY2(line, SCREEN_W / 2 - 16, SCREEN_H / 2, SCREEN_W / 2 + 16, SCREEN_H / 2);
                addPrim(arena.ot[1], line);
                setTile1(tile);
                setRGB0(tile, 255, 255, 255);
                setXY0(tile, SCREEN_W / 2, SCREEN_H / 2 + 40);
                addPrim(arena.ot[1], tile);
            }
            else
            {
                PsyX_Mesh_Begin(&arena.mesh[0]);
                if (pass == 1)
                {
                    /* the ends at the middles of the pixels the console's
                       line starts and ends on */
                    v[0].x = -15.5f * 1000 / GEOM_H;
                    v[1].x = 16.5f * 1000 / GEOM_H;
                    v[0].y = v[1].y = 0.5f * 1000 / GEOM_H;
                    v[0].z = v[1].z = 1000;
                    PsyX_Mesh_Line(0x40, v, 1.0f);
                    v[0].x = 0.5f * 1000 / GEOM_H;
                    v[0].y = 40.5f * 1000 / GEOM_H;
                    PsyX_Mesh_Point(0x60, v, 1.0f);
                }
                else
                {
                    v[0].y = v[1].y = 50;
                    v[0].z = 1000;
                    v[1].z = -500;
                    PsyX_Mesh_Line(0x40, v, 1.0f);
                }
                PsyX_Mesh_End();
                addPrim(arena.ot[1], &arena.mesh[0]);
            }
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            for (i = 0; i < w * h; i++)
                got[pass] += a[i * 4] > 200 && a[i * 4 + 1] > 200 && a[i * 4 + 2] > 200;
            if (pass == 2)
            {
                /* the column of the screen's middle, lit at the bottom
                   row (the first the GL reads) and not above the far end */
                CHECK(a[(w / 2) * 4] > 200);
                CHECK(a[((long)(h - 4 * (SCREEN_H / 2 + 4)) * w + w / 2) * 4] < 50);
            }
            free(a);
        }
        expected = (long)(4 * (h - 4 * (SCREEN_H / 2 + 50.0 * GEOM_H / 1000 - 0.5)));
        printf("mesh: gpu: a line and a point cover %ld pixels as a mesh's, %ld as the console's; "
               "a line across the near plane %ld of %ld to the screen's edge\n",
               got[1], got[0], got[2], expected);
        CHECK(got[0] == 33 * 16 + 16);
        CHECK(got[1] == got[0]);
        CHECK(labs(got[2] - expected) <= 8);
    }

    /* A texture drawn smaller than it is (PsyX_Mesh_SetAverage): the
       ground from 4000 ahead to behind the camera with a checker of single
       texels, white and not drawn, 64 square. The nearest texel is white
       or nothing at every pixel; averaged, the far ground, where a pixel
       covers many texels, is an even half of white over the black behind
       it, and near the camera, where a texel covers many pixels, it is the
       texels still. */
    {
        static u_short checker[64 * 64];
        RECT16 at = { TEX_X + 64, TEX_Y, 64, 64 };
        long white[2], grey[2], far_grey = 0, far_all = 0;
        int pass, row;

        for (y = 0; y < 64; y++)
            for (x = 0; x < 64; x++)
                checker[y * 64 + x] = ((x ^ y) & 1) ? 0xFFFF : 0;
        LoadImage(&at, (u_long *)checker);
        for (pass = 0; pass < 2; pass++)
        {
            MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };

            SetRotMatrix(&id);
            SetTransMatrix(&id);
            PsyX_Mesh_SetAverage(pass);
            ClearOTag(arena.ot[1], OT_SLOTS);
            near_quad(v, 4000);
            for (i = 0; i < 4; i++)
            {
                v[i].x = (i & 1) ? 400 : -400;
                v[i].u = (unsigned char)((i & 1) ? 127 : 64);
                v[i].v = (unsigned char)(i < 2 ? 0 : 63);
            }
            PsyX_Mesh_Polygon(&arena.mesh[0], 0x2D, getTPage(2, 0, TEX_X, TEX_Y), 0, v);
            addPrim(arena.ot[1], &arena.mesh[0]);
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            white[pass] = grey[pass] = 0;
            for (i = 0; i < w * h; i++)
            {
                white[pass] += a[i * 4] > 215;
                grey[pass] += a[i * 4] > 40 && a[i * 4] <= 215;
            }
            /* the far ground: ten rows below its far edge's (the first
               row the GL reads is the bottom one), across its middle,
               where a pixel covers two to three texels */
            if (pass == 1)
                for (row = 2; row < 12; row++)
                    for (x = w / 2 - 40; x < w / 2 + 40; x++)
                    {
                        const unsigned char *px = a + ((long)(h - (SCREEN_H / 2 + 4) * 4 - row) * w + x) * 4;

                        far_all++;
                        far_grey += px[0] > 64 && px[0] < 192;
                    }
            free(a);
        }
        PsyX_Mesh_SetAverage(0);
        printf("mesh: gpu: a checker of texels on the ground: %ld pixels white and %ld between as the nearest "
               "texel; averaged %ld and %ld, %ld of %ld of the far ground an even half\n",
               white[0], grey[0], white[1], grey[1], far_grey, far_all);
        CHECK(white[0] > 1000 && grey[0] == 0);
        CHECK(grey[1] > 2000);
        CHECK(white[1] > 1000); /* near the camera: the texels still */
        CHECK(far_grey * 10 >= far_all * 8);
    }

    /* The far ground as it moves (PsyX_Mesh_SetAverage with
       PsyX_Mesh_SetFilter, and without): the same checker of single texels
       on the ground, drawn twice, the second time a third of a texel
       nearer. In the far ground's rows, where a pixel covers one to four
       texels down, the pixels that change between the two: the nearest
       texel, or the filtered four, glitter (a pixel white, then nothing);
       averaged, little changes. The checker's rectangle has a mipmapped copy
       (PsyX_Mesh_FarCounts), so averaged it is drawn from it, filtered or
       not (its nearest texels, or trilinear): under a quarter of the
       nearest texel's (15 and 21 of 103). */
    {
        static const struct { int average, filter; const char *name; } modes[] = {
            { 0, 0, "the nearest texel" }, { 0, 1, "filtered" }, { 1, 0, "averaged" },
            { 1, 1, "averaged and filtered" },
        };
        double change[4];
        int mode, shift;

        for (mode = 0; mode < 4; mode++)
        {
            unsigned char *pic[2];
            long sum = 0, count = 0;
            int row;
            MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };

            SetRotMatrix(&id);
            SetTransMatrix(&id);
            PsyX_Mesh_SetAverage(modes[mode].average);
            PsyX_Mesh_SetFilter(modes[mode].filter);
            for (shift = 0; shift < 2; shift++)
            {
                ClearOTag(arena.ot[1], OT_SLOTS);
                near_quad(v, 4000);
                for (i = 0; i < 4; i++)
                {
                    /* 70 units a texel along: a third of one nearer */
                    v[i].x = (i & 1) ? 400 : -400;
                    v[i].z -= shift * 23.4f;
                    v[i].u = (unsigned char)((i & 1) ? 127 : 64);
                    v[i].v = (unsigned char)(i < 2 ? 0 : 63);
                }
                PsyX_Mesh_Polygon(&arena.mesh[0], 0x2D, getTPage(2, 0, TEX_X, TEX_Y), 0, v);
                addPrim(arena.ot[1], &arena.mesh[0]);
                frame(arena.ot[1]);
                pic[shift] = picture(&w, &h);
                PsyX_EndScene();
            }
            /* 12 rows from the ground's far edge down, across the middle,
               where a pixel covers one to four texels down */
            for (row = 2; row < 14; row++)
                for (x = w / 2 - 80; x < w / 2 + 80; x++)
                {
                    const long at = ((long)(h - (SCREEN_H / 2 + 4) * 4 - row) * w + x) * 4;

                    sum += abs(pic[0][at] - pic[1][at]);
                    count++;
                }
            change[mode] = (double)sum / count;
            free(pic[0]);
            free(pic[1]);
        }
        PsyX_Mesh_SetAverage(0);
        PsyX_Mesh_SetFilter(0);
        printf("mesh: gpu: the far ground a third of a texel nearer: its pixels change by %.1f of 255 on average with %s, "
               "%.1f %s, %.1f %s, %.1f %s\n",
               change[0], modes[0].name, change[1], modes[1].name, change[2], modes[2].name, change[3],
               modes[3].name);
        CHECK(change[2] * 4 < change[0]);
        CHECK(change[3] * 4 < change[1]);
    }

    /* The mipmapped copies sampled as the meshes' textures are
       (PsyX_Mesh_SetFilter): a checker of blocks of 8 texels, white and not
       drawn, on a quad facing the camera, so that a pixel covers 1.23
       texels and the quad is drawn from the copy. Unfiltered, the nearest
       texel of the levels about that size: a block is white or nothing in
       each (the levels' texels lie within a block), so no pixel is between;
       filtered, trilinear, a block's sides are. The quad's part of the
       texture 64 texels square, and 63 and 31 (as a quarter of the ground's
       faces are): the copy is of 64 texels or 32, as many as the next power
       of two, the texel past the face's with them, so that its levels' texels
       are the console's still and none is a mean of two of them. */
    {
        static u_short blocks[64 * 64];
        static const int spans[3] = { 64, 63, 31 };
        RECT16 at = { TEX_X + 64, TEX_Y, 64, 64 };
        long between[3][2], white[3][2];
        int pass, sp;
        MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };

        for (y = 0; y < 64; y++)
            for (x = 0; x < 64; x++)
                blocks[y * 64 + x] = (((x >> 3) ^ (y >> 3)) & 1) ? 0xFFFF : 0;
        LoadImage(&at, (u_long *)blocks);
        DrawSync(0);
        SetRotMatrix(&id);
        SetTransMatrix(&id);
        PsyX_Mesh_SetAverage(1);
        for (sp = 0; sp < 3; sp++)
            for (pass = 0; pass < 2; pass++)
            {
                /* 1.23 texels a pixel; the quad's edges' two pixels left out */
                const float unit = 1000.0f / GEOM_H / 4.0f, side = spans[sp] / 1.23f;
                const float half_side = side * 0.5f * unit;
                const int inner = (int)side - 4;
                int x0, y0;

                PsyX_Mesh_SetFilter(pass);
                ClearOTag(arena.ot[1], OT_SLOTS);
                memset(v, 0, sizeof v);
                for (i = 0; i < 4; i++)
                {
                    v[i].x = (i & 1) ? half_side : -half_side;
                    v[i].y = (i & 2) ? half_side : -half_side;
                    v[i].z = 1000.0f;
                    v[i].r = v[i].g = v[i].b = 255;
                    v[i].u = (unsigned char)((i & 1) ? 64 + spans[sp] : 64);
                    v[i].v = (unsigned char)((i & 2) ? spans[sp] : 0);
                }
                PsyX_Mesh_Polygon(&arena.mesh[0], 0x2D, getTPage(2, 0, TEX_X, TEX_Y), 0, v);
                addPrim(arena.ot[1], &arena.mesh[0]);
                frame(arena.ot[1]);
                a = picture(&w, &h);
                PsyX_EndScene();
                x0 = w / 2 - inner / 2;
                y0 = h / 2 - inner / 2;
                white[sp][pass] = between[sp][pass] = 0;
                for (y = y0; y < y0 + inner; y++)
                    for (x = x0; x < x0 + inner; x++)
                    {
                        const unsigned char q = a[((size_t)y * w + x) * 4];

                        white[sp][pass] += q > 215;
                        between[sp][pass] += q > 40 && q <= 215;
                    }
                free(a);
            }
        PsyX_Mesh_SetAverage(0);
        PsyX_Mesh_SetFilter(0);
        printf("mesh: gpu: a checker of blocks drawn from the mipmapped copy at 1.23 texels a pixel, pixels white and "
               "between: 64 texels square %ld and %ld unfiltered, %ld and %ld filtered; 63 texels %ld and %ld, "
               "%ld and %ld; 31 texels %ld and %ld, %ld and %ld\n",
               white[0][0], between[0][0], white[0][1], between[0][1], white[1][0], between[1][0], white[1][1],
               between[1][1], white[2][0], between[2][0], white[2][1], between[2][1]);
        for (sp = 0; sp < 3; sp++)
        {
            const long all = (long)((int)(spans[sp] / 1.23f) - 4) * ((int)(spans[sp] / 1.23f) - 4);

            CHECK(white[sp][0] > all / 3 && between[sp][0] == 0);
            CHECK(between[sp][1] > all / 20);
        }
    }

    /* The mipmapped copies (PsyX_Mesh_FarCounts): the checker's far
       ground is drawn from them, and the copy is made again when VRAM is
       written there. The checker drawn, then its texels all white: the far
       ground white too, not the even half of the copy before; and a
       polygon whose rectangle is larger than a copy's first level (128
       texels across) is given one too, its texels two to one, white. */
    {
        static u_short white_tex[64 * 64];
        RECT16 at = { TEX_X + 64, TEX_Y, 64, 64 };
        unsigned int found0, found1, found2, made0, made1, missed1, missed2;
        long far_white = 0, far_all = 0, wide_white = 0, wide_all = 0;
        int row, pass;

        PsyX_Mesh_FarCounts(&found0, NULL, &made0);
        PsyX_Mesh_SetAverage(1);
        for (pass = 0; pass < 2; pass++)
        {
            MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };

            if (pass == 1)
            {
                for (i = 0; i < 64 * 64; i++)
                    white_tex[i] = 0x7FFF;
                LoadImage(&at, (u_long *)white_tex);
            }
            SetRotMatrix(&id);
            SetTransMatrix(&id);
            ClearOTag(arena.ot[1], OT_SLOTS);
            near_quad(v, 4000);
            for (i = 0; i < 4; i++)
            {
                v[i].x = (i & 1) ? 400 : -400;
                v[i].u = (unsigned char)((i & 1) ? 127 : 64);
                v[i].v = (unsigned char)(i < 2 ? 0 : 63);
            }
            PsyX_Mesh_Polygon(&arena.mesh[0], 0x2D, getTPage(2, 0, TEX_X, TEX_Y), 0, v);
            addPrim(arena.ot[1], &arena.mesh[0]);
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            if (pass == 1)
                for (row = 2; row < 12; row++)
                    for (x = w / 2 - 40; x < w / 2 + 40; x++)
                    {
                        const unsigned char *px = a + ((long)(h - (SCREEN_H / 2 + 4) * 4 - row) * w + x) * 4;

                        far_all++;
                        far_white += px[0] > 215;
                    }
            free(a);
        }
        PsyX_Mesh_FarCounts(&found1, &missed1, &made1);

        /* larger than a copy's first level: 128 texels across, all white */
        {
            MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };
            RECT16 beside = { TEX_X + 128, TEX_Y, 64, 64 };

            LoadImage(&beside, (u_long *)white_tex);
            DrawSync(0);
            SetRotMatrix(&id);
            SetTransMatrix(&id);
            ClearOTag(arena.ot[1], OT_SLOTS);
            near_quad(v, 4000);
            for (i = 0; i < 4; i++)
            {
                v[i].x = (i & 1) ? 400 : -400;
                v[i].u = (unsigned char)((i & 1) ? 191 : 64);
                v[i].v = (unsigned char)(i < 2 ? 0 : 63);
            }
            PsyX_Mesh_Polygon(&arena.mesh[0], 0x2D, getTPage(2, 0, TEX_X, TEX_Y), 0, v);
            addPrim(arena.ot[1], &arena.mesh[0]);
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            for (row = 2; row < 12; row++)
                for (x = w / 2 - 40; x < w / 2 + 40; x++)
                {
                    const unsigned char *px = a + ((long)(h - (SCREEN_H / 2 + 4) * 4 - row) * w + x) * 4;

                    wide_all++;
                    wide_white += px[0] > 215;
                }
            free(a);
        }
        PsyX_Mesh_FarCounts(&found2, &missed2, NULL);
        PsyX_Mesh_SetAverage(0);
        printf("mesh: gpu: the mipmapped copies: %u polygons drawn from them, %u copies made; the checker made white: "
               "%ld of %ld of the far ground white; a polygon of 128 texels across: %u from them, %u without, "
               "%ld of %ld white\n",
               found1 - found0, made1 - made0, far_white, far_all, found2 - found1, missed2 - missed1, wide_white,
               wide_all);
        CHECK(found1 - found0 >= 2);
        CHECK(made1 - made0 >= 1); /* made again; the first, by the tests before */
        CHECK(far_white * 10 >= far_all * 9);
        CHECK(found2 > found1);
        CHECK(missed2 == missed1);
        CHECK(wide_white * 10 >= wide_all * 9);
    }

    /* The mipmapped copies made again at every frame, as the sea's are at
       every step of the game's, while the frames before are still being
       drawn: 64 small quads, each from a rectangle of 8 texels of its own,
       their texels written anew before each of 120 frames, drawn and shown
       one after another without waiting for the GPU. Then every copy the
       GPU holds is read back and compared with what was uploaded
       (PsyX_Mesh_FarCheck): an Adreno 740's driver lost a copy's first
       level now and then, written into the texture the frames still to be
       drawn read, with no error (docs/draw-distance.md). */
    {
        static u_short stream_tex[64 * 64];
        RECT16 at = { TEX_X + 192, TEX_Y, 64, 64 };
        const int tpage = getTPage(2, 0, TEX_X, TEX_Y);
        unsigned int made0, made1, switches0, switches1, checked, differ;
        int f, q;

        PsyX_Mesh_FarCounts(NULL, NULL, &made0);
        PsyX_Mesh_FarRing(&switches0, NULL);
        PsyX_Mesh_SetAverage(1);
        for (f = 0; f < 120; f++)
        {
            MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };

            for (i = 0; i < 64 * 64; i++)
                stream_tex[i] = (u_short)(((i * 7 + f * 13) & 0x7FFF) | 0x0421);
            LoadImage(&at, (u_long *)stream_tex);
            SetRotMatrix(&id);
            SetTransMatrix(&id);
            ClearOTag(arena.ot[1], OT_SLOTS);
            for (q = 0; q < 64; q++)
            {
                const int x0 = 32 + (q % 16) * 16, y0 = 40 + (q / 16) * 16;
                const int u0 = 192 + (q % 8) * 8, v0 = (q / 8) * 8;

                facing_quad(v, x0, y0, x0 + 3, y0 + 3, u0, v0, u0 + 7, v0 + 7);
                PsyX_Mesh_Polygon(&arena.mesh[q], 0x2D, tpage, 0, v);
                addPrim(arena.ot[1], &arena.mesh[q]);
            }
            frame(arena.ot[1]);
            PsyX_EndScene();
        }
        PsyX_Mesh_FarCounts(NULL, NULL, &made1);
        PsyX_Mesh_FarRing(&switches1, NULL);
        PsyX_Mesh_FarCheck(&checked, &differ);
        PsyX_Mesh_SetAverage(0);
        printf("mesh: gpu: the mipmapped copies made at every frame: %u made in 120 frames, %u switches of the "
               "ring; read back from the GPU, %u of %u not as uploaded\n",
               made1 - made0, switches1 - switches0, differ, checked);
        CHECK(made1 - made0 >= 64 * 100);
        CHECK(switches1 - switches0 >= 100);
        CHECK(checked >= 64);
        CHECK(differ == 0);
    }

    /* The mipmapped copies' smallest levels, those of the farthest ground: the
       checker of single texels, white and not drawn, on small quads facing
       the camera, its 64 texels across 4, 2 and 1 pixels, drawn from
       levels 4, 5 and 6 of its copy (each texel 16 to 64 of the copy's
       first). Every level past the first is half white, half not drawn, so
       each pixel drawn is an even half of white over the black behind it.
       Some GLs of OpenGL ES refuse those levels' storage where it is asked
       for level by level (more layers than their 3D textures' side at that
       level): the texture incomplete, the quads black, or a phone's memory
       as it was (static). The copies' layers the GL gave storage for, and
       no upload refused. */
    {
        {
            static u_short checker[64 * 64];
            static const float sides[3] = { 4.0f, 2.0f, 1.0f }; /* pixels */
            RECT16 at = { TEX_X + 64, TEX_Y, 64, 64 };
            long drawn[3] = { 0, 0, 0 }, half[3] = { 0, 0, 0 };
            unsigned int errors = 0;
            int layers, size, k = 0, gx, gy;
            MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };

            for (y = 0; y < 64; y++)
                for (x = 0; x < 64; x++)
                    checker[y * 64 + x] = ((x ^ y) & 1) ? 0xFFFF : 0;
            LoadImage(&at, (u_long *)checker);
            DrawSync(0);
            SetRotMatrix(&id);
            SetTransMatrix(&id);
            PsyX_Mesh_SetAverage(1);
            ClearOTag(arena.ot[1], OT_SLOTS);
            /* a band of the screen for each size, 16 by 8 quads 40 pixels
               apart, 1000 ahead (a pixel of the target is 1000 / GEOM_H / 4) */
            for (size = 0; size < 3; size++)
                for (gy = 0; gy < 8; gy++)
                    for (gx = 0; gx < 16; gx++, k++)
                    {
                        const float unit = 1000.0f / GEOM_H / 4.0f;
                        const float cx = (gx - 7.5f) * 40.0f * unit, cy = ((size - 1) * 300.0f + (gy - 3.5f) * 30.0f) * unit;
                        const float half_side = sides[size] * 0.5f * unit;

                        memset(v, 0, sizeof v);
                        for (i = 0; i < 4; i++)
                        {
                            v[i].x = cx + ((i & 1) ? half_side : -half_side);
                            v[i].y = cy + ((i & 2) ? half_side : -half_side);
                            v[i].z = 1000.0f;
                            v[i].r = v[i].g = v[i].b = 255;
                            v[i].u = (unsigned char)((i & 1) ? 128 : 64);
                            v[i].v = (unsigned char)((i & 2) ? 64 : 0);
                        }
                        PsyX_Mesh_Polygon(&arena.mesh[k], 0x2D, getTPage(2, 0, TEX_X, TEX_Y), 0, v);
                        addPrim(arena.ot[1], &arena.mesh[k]);
                    }
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            PsyX_Mesh_SetAverage(0);
            layers = PsyX_Mesh_FarStorage(&errors);
            for (y = 0; y < h; y++)
            {
                /* the band: the picture's rows from the bottom */
                const int band = (h - 1 - y) * 3 / h;

                for (x = 0; x < w; x++)
                {
                    const unsigned char *q = a + ((size_t)y * w + x) * 4;

                    if (!(q[0] | q[1] | q[2]))
                        continue;
                    drawn[band]++;
                    half[band] += q[0] >= 96 && q[0] <= 160 && abs(q[0] - q[1]) <= 8 && abs(q[0] - q[2]) <= 8;
                }
            }
            free(a);
            printf("mesh: gpu: the mipmapped copies' smallest levels: %d layers given storage, %u uploads refused; "
                   "quads of the checker 4, 2 and 1 pixels wide: %ld, %ld and %ld pixels drawn, %ld, %ld and %ld of "
                   "them an even half\n",
                   layers, errors, drawn[0], drawn[1], drawn[2], half[0], half[1], half[2]);
            CHECK(layers >= 64);
            CHECK(errors == 0);
            for (size = 0; size < 2; size++)
            {
                CHECK(drawn[size] >= 128 * (long)(sides[size] * sides[size]) / 2);
                CHECK(half[size] * 10 >= drawn[size] * 9);
            }
            /* a quad of one pixel covers the middle of one pixel or two, or none */
            CHECK(drawn[2] >= 64);
            CHECK(half[2] * 10 >= drawn[2] * 9);
        }
    }

    /* Depths (PsyX_Mesh_Depth). A table drawn in the wrong order: a green
       wall 1000 ahead first, then a red one 2000 ahead behind it and
       larger. In the table's order alone the red covers the green; by
       their depths the green stays. Then, by their depths: a white patch
       in the green wall's plane, with other corners, a few millionths
       nearer, drawn after it, is whole (the table's order decides in one
       plane); a see-through blue quad 500 ahead, first in the table, is
       drawn after the walls and over them; another 3000 ahead, last in the
       table, is behind and not drawn; and a polygon of the console's,
       after the meshes, covers them. */
    {
        static const struct { float x0, y0, x1, y1, z; unsigned char r, g, b; int code, mode; float nearer; } q[] = {
            { -100, -80, 100, 80, 2000, 255, 0, 0, 0x28, PSYX_MESH_DEPTH_WRITTEN, 0 },     /* red, far */
            { -60, -50, 60, 50, 1000, 0, 255, 0, 0x28, PSYX_MESH_DEPTH_WRITTEN, 0 },       /* green, near */
            { -20, -40, 30, -10, 1000, 255, 255, 255, 0x28, PSYX_MESH_DEPTH_WRITTEN, 8e-6f }, /* white, on it */
            { -50, 10, -10, 40, 500, 0, 0, 255, 0x2A, PSYX_MESH_DEPTH_TESTED, 0 },         /* blue glass, nearest */
            { 10, 10, 50, 40, 3000, 0, 0, 255, 0x2A, PSYX_MESH_DEPTH_TESTED, 0 },          /* blue glass, behind */
        };
        /* the order drawn: the last linked first */
        static const int order[] = { 3, 1, 2, 0, 4 };
        POLY_F4 *const hud = &arena.hud;
        DR_TPAGE *const blend = &arena.blend;
        MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };
        long green[2], red[2], white = 0, glass = 0, behind = 0, yellow = 0;
        int pass, k;

        SetRotMatrix(&id);
        SetTransMatrix(&id);
        for (pass = 0; pass < 2; pass++)
        {
            ClearOTag(arena.ot[1], OT_SLOTS);
            setPolyF4(hud);
            setRGB0(hud, 255, 255, 0);
            setXYWH(hud, SCREEN_W / 2 + 40, SCREEN_H / 2 - 45, 15, 10);
            addPrim(arena.ot[1], hud);
            for (k = 4; k >= 0; k--)
            {
                const int j = order[k];

                for (i = 0; i < 4; i++)
                {
                    const float px = (i & 1) ? q[j].x1 : q[j].x0, py = i < 2 ? q[j].y0 : q[j].y1;

                    memset(&v[i], 0, sizeof v[i]);
                    /* a wall leaning back to the right, so that depths
                       differ from pixel to pixel: a plane, whose depth's
                       reciprocal runs evenly across the screen */
                    v[i].z = q[j].z / (1 - px / 400);
                    v[i].x = px * v[i].z / GEOM_H;
                    v[i].y = py * v[i].z / GEOM_H;
                    v[i].r = q[j].r;
                    v[i].g = q[j].g;
                    v[i].b = q[j].b;
                }
                PsyX_Mesh_Depth(pass ? q[j].mode : PSYX_MESH_DEPTH_NONE, q[j].nearer);
                PsyX_Mesh_Polygon(&arena.mesh[j], q[j].code, 0, 0, v);
                addPrim(arena.ot[1], &arena.mesh[j]);
            }
            /* the see-through ones: half of each (the first drawn) */
            setDrawTPage(blend, 1, 0, getTPage(0, 0, 0, 0));
            addPrim(arena.ot[1], blend);
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            green[pass] = red[pass] = 0;
            for (i = 0; i < w * h; i++)
            {
                const unsigned char *px = a + i * 4;

                green[pass] += px[0] < 30 && px[1] > 220 && px[2] < 30;
                red[pass] += px[0] > 220 && px[1] < 30 && px[2] < 30;
                if (pass)
                {
                    white += px[0] > 220 && px[1] > 220 && px[2] > 220;
                    glass += px[0] < 30 && px[1] > 100 && px[1] < 150 && px[2] > 100 && px[2] < 150;
                    behind += px[0] > 100 && px[0] < 150 && px[2] > 100 && px[2] < 150;
                    yellow += px[0] > 220 && px[1] > 220 && px[2] < 30;
                }
            }
            free(a);
        }
        PsyX_Mesh_Depth(PSYX_MESH_DEPTH_NONE, 0);
        printf("mesh: gpu: a wall drawn before the one behind it: %ld of its pixels left in the table's order, "
               "%ld by the depths; a patch in its plane %ld of %d, see-through glass before it %ld of %d and "
               "behind it %ld, a polygon of the console's over them %ld of %d\n",
               green[0], green[1], white, 50 * 30 * 16, glass, 40 * 30 * 16, behind, yellow, 15 * 10 * 16);
        CHECK(green[0] == 0 && red[0] > 200L * 160 * 16 * 9 / 10);
        /* the green wall less the patch, the glass and the console's polygon on it */
        CHECK(labs(green[1] - (120L * 100 - 50 * 30 - 40 * 30 - 15 * 10) * 16) <= 2000);
        CHECK(labs(white - 50L * 30 * 16) <= 400);
        CHECK(labs(glass - 40L * 30 * 16) <= 400);
        CHECK(behind == 0);
        CHECK(labs(yellow - 15L * 10 * 16) <= 200);
    }

    /* The time a frame takes, built and drawn: POLYGONS quads projected
       into packets, and as meshes of one polygon each; and PsyCross's parts
       of it (PsyX_FrameCost): the tables parsed, the vertices uploaded, the
       draw calls. */
    {
        double t[2] = { 0, 0 }, parse[2] = { 0, 0 }, upload[2] = { 0, 0 }, draw[2] = { 0, 0 };
        int pass, frames = 40, f;
        unsigned int dropped, vertices[2] = { 0, 0 };

        set_camera();
        make_shapes(POLYGONS, 1);
        for (pass = 0; pass < 2; pass++)
        {
            for (f = -5; f < frames; f++)
            {
                double start;
                int k;

                glFinish();
                start = seconds();
                ClearOTag(arena.ot[pass], OT_SLOTS);
                for (k = 0; k < shape_count; k++)
                {
                    if (pass == 0)
                        add_projected(arena.ot[0] + 3, &arena.gt4[k], &shapes[k], tpage);
                    else
                        add_mesh(arena.ot[1] + 3, &arena.mesh[k], &shapes[k], tpage);
                }
                frame(arena.ot[pass]);
                DrawSync(0);
                glFinish();
                if (f >= 0)
                    t[pass] += seconds() - start;
                PsyX_EndScene();
                if (f >= 0)
                {
                    PsyX_FrameCost cost;

                    PsyX_FrameCost_Last(&cost);
                    parse[pass] += cost.parseMs;
                    upload[pass] += cost.uploadMs;
                    draw[pass] += cost.drawMs;
                    vertices[pass] = cost.vertices;
                }
            }
        }
        PsyX_Mesh_Counts(NULL, NULL, &dropped);
        CHECK(dropped == 0);
        printf("mesh: gpu: a frame of %d quads, built and drawn: %.2f ms projected into packets, "
               "%.2f ms as meshes\n", POLYGONS, 1000 * t[0] / frames, 1000 * t[1] / frames);
        for (pass = 0; pass < 2; pass++)
            printf("mesh: gpu: %s, %u vertices: parsed %.3f ms, uploaded %.3f ms, drawn %.3f ms\n",
                   pass ? "as meshes" : "projected", vertices[pass], parse[pass] / frames, upload[pass] / frames,
                   draw[pass] / frames);
    }

    /* Thin lines (PsyX_SetLineWidth): a line across, and a box of two
       LINE_F3 corners about a red tile that fills it, as the radar's frame
       and square are. A console's pixel wide the line is four of the
       target's rows; half of one, two, in the middle of the four. The box's
       sides keep against the inside: the tile still touches them, with no
       pixel of what is behind between, and its corners meet. */
    {
        LINE_F2 *const across = &arena.across;
        LINE_F3 *const corner = arena.corner;
        TILE *const fill = &arena.fill;
        int rows[2], gap[2], outside[2], width[2], pass;

        for (pass = 0; pass < 2; pass++)
        {
            int top = -1, row;

            PsyX_SetLineWidth(pass ? 0.5f : 1.0f);
            ClearOTag(arena.ot[1], OT_SLOTS);
            setLineF2(across);
            setRGB0(across, 255, 255, 255);
            setXY2(across, 40, 100, 100, 100);
            addPrim(arena.ot[1], across);
            setLineF3(&corner[0]);
            setRGB0(&corner[0], 255, 255, 255);
            setXY3(&corner[0], 150, 50, 210, 50, 210, 110);
            addPrim(arena.ot[1], &corner[0]);
            setLineF3(&corner[1]);
            setRGB0(&corner[1], 255, 255, 255);
            setXY3(&corner[1], 210, 110, 150, 110, 150, 50);
            addPrim(arena.ot[1], &corner[1]);
            setTile(fill);
            setRGB0(fill, 200, 0, 0);
            setXY0(fill, 151, 51);
            setWH(fill, 59, 59);
            addPrim(arena.ot[1], fill);
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            /* the line's column at x 70 (the first row the GL reads is the bottom one) */
            rows[pass] = 0;
            for (row = 0; row < h; row++)
            {
                const unsigned char *px = a + ((long)(h - 1 - row) * w + 70 * 4) * 4;

                if (px[0] > 200 && px[1] > 200)
                {
                    rows[pass]++;
                    if (top < 0)
                        top = row;
                }
            }
            CHECK(top == 400 + (pass ? 1 : 0));
            /* across the box's middle row, from left of it to right: white,
               red, white with nothing between; and outside the box's corner
               cell, nothing */
            gap[pass] = 0;
            {
                int first = -1, last = -1;

                for (x = 140 * 4; x < 220 * 4; x++)
                {
                    const unsigned char *px = a + ((long)(h - 1 - 80 * 4) * w + x) * 4;

                    if (px[0] > 150)
                    {
                        if (first < 0)
                            first = x;
                        last = x;
                    }
                }
                for (x = first; x <= last && first >= 0; x++)
                    gap[pass] += a[((long)(h - 1 - 80 * 4) * w + x) * 4] <= 150;
                width[pass] = last - first + 1;
            }
            outside[pass] = 0;
            for (y = 50 * 4; y < 51 * 4; y++)
                for (x = 150 * 4; x < 151 * 4; x++)
                {
                    const unsigned char *px = a + ((long)(h - 1 - y) * w + x) * 4;

                    outside[pass] += px[0] < 50;
                }
            free(a);
        }
        PsyX_SetLineWidth(1.0f);
        printf("mesh: gpu: a line a console's pixel wide %d rows of the target, half of one %d; "
               "a thin box about a tile: %d pixels between them across, %d of its corner's cell left out of 16\n",
               rows[0], rows[1], gap[1], outside[1]);
        CHECK(rows[0] == 4 && rows[1] == 2);
        CHECK(gap[0] == 0 && gap[1] == 0);
        CHECK(width[0] == 61 * 4 && width[1] == 60 * 4); /* the frame half a pixel in at each side */
        CHECK(outside[0] == 0);
        /* the corner cell: its inner two by two drawn, the rest not */
        CHECK(outside[1] == 12);
    }

    /* Dithering (PsyX_SetDither): a shaded polygon of one colour is drawn
       with the console's pattern by default, plain without. */
    {
        long shades[2] = { 0, 0 };
        int pass;

        for (pass = 0; pass < 2; pass++)
        {
            unsigned char first[3];

            PsyX_SetDither(!pass);
            ClearOTag(arena.ot[1], OT_SLOTS);
            facing_quad(v, 40, 40, 280, 200, 0, 0, 0, 0);
            for (i = 0; i < 4; i++)
            {
                v[i].r = 100;
                v[i].g = 60;
                v[i].b = 30;
            }
            PsyX_Mesh_Polygon(&arena.mesh[0], 0x38, 0, 0, v);
            addPrim(arena.ot[1], &arena.mesh[0]);
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            /* the pixels well inside the quad that are not its first's colour */
            memcpy(first, a + ((size_t)(h / 2) * w + w / 2) * 4, 3);
            for (y = h / 4; y < h * 3 / 4; y++)
                for (x = w / 4; x < w * 3 / 4; x++)
                    shades[pass] += memcmp(a + ((size_t)y * w + x) * 4, first, 3) != 0;
            free(a);
        }
        printf("mesh: gpu: a shaded quad of one colour: %ld of its pixels another shade dithered, %ld plain\n",
               shades[0], shades[1]);
        CHECK(shades[0] > (long)w * h / 16);
        CHECK(shades[1] == 0);
    }

    /* Filtering (PsyX_Mesh_SetFilter), the dither still off. The texture's
       top left quarter is a checker of red and blue, four texels a square;
       the rest of it, what lies beside that quarter in VRAM, is green. A
       mesh's quad shows the quarter, its corners at 0 and 32. Not
       filtered, every pixel is red or blue. Filtered, there are shades
       between, and no green: no texel is taken from outside the quad's own
       rectangle (with the whole texture given as its rectangle, there is).
       A console's textured polygon and a mesh's untextured one beside it
       are the same pixels filtered or not. */
    {
        POLY_FT4 *const console = &arena.console;
        long mixed[3] = { 0, 0, 0 }, green[3] = { 0, 0, 0 }, others = 0;
        unsigned char *plain = NULL;
        const unsigned char whole[4] = { 0, 0, 63, 63 };
        int pass;

        for (y = 0; y < 64; y++)
            for (x = 0; x < 64; x++)
                texture[y * 64 + x] = (u_short)(0x8000 | (x >= 32 || y >= 32 ? 31 << 5 : ((x ^ y) & 4) ? 31 : 31 << 10));
        LoadImage(&rect, (u_long *)texture);
        DrawSync(0);

        for (pass = 0; pass < 3; pass++)
        {
            PsyX_Mesh_SetFilter(pass > 0);
            ClearOTag(arena.ot[1], OT_SLOTS);
            /* the mesh's textured quad, raw, on the left: 3.4 pixels of the
               console's a texel, 13.6 of the target's */
            facing_quad(v, 20, 60, 129, 169, 0, 0, 32, 32);
            PsyX_Mesh_Begin(&arena.mesh[0]);
            if (pass == 2)
                PsyX_Mesh_Rect(whole);
            PsyX_Mesh_Add(0x2D, tpage, 0, v);
            PsyX_Mesh_End();
            addPrim(arena.ot[1], &arena.mesh[0]);
            /* on the right, a mesh's untextured quad over a console's
               textured one */
            facing_quad(v, 180, 130, 300, 200, 0, 0, 0, 0);
            v[0].r = 200;
            PsyX_Mesh_Polygon(&arena.mesh[1], 0x28, 0, 0, v);
            addPrim(arena.ot[1], &arena.mesh[1]);
            setPolyFT4(console);
            setShadeTex(console, 1);
            setXYWH(console, 180, 20, 109, 109);
            setUVWH(console, 0, 0, 32, 32);
            console->tpage = (u_short)tpage;
            console->clut = 0;
            addPrim(arena.ot[1], console);
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            for (y = 0; y < h; y++)
            {
                for (x = 0; x < w; x++)
                {
                    const unsigned char *q = a + ((size_t)y * w + x) * 4;

                    if (x >= w / 2)
                    {
                        if (pass == 1)
                            others += memcmp(q, plain + ((size_t)y * w + x) * 4, 3) != 0;
                        continue;
                    }
                    green[pass] += q[1] > 8;
                    mixed[pass] += q[0] > 8 && q[2] > 8;
                }
            }
            if (pass == 0)
                plain = a;
            else
                free(a);
        }
        free(plain);
        PsyX_Mesh_SetFilter(0);
        printf("mesh: gpu: a mesh's texture of red and blue with green beside it: not filtered %ld pixels "
               "between red and blue, %ld with green; filtered %ld and %ld; filtered within the whole texture "
               "%ld with green; %ld pixels of the polygons beside it differ\n",
               mixed[0], green[0], mixed[1], green[1], green[2], others);
        CHECK(mixed[0] == 0 && green[0] == 0);
        CHECK(mixed[1] > (long)w * h / 100);
        CHECK(green[1] == 0);
        CHECK(green[2] > 100);
        CHECK(others == 0);
    }

    /* Shading per pixel (PsyX_Mesh_Normals, PsyX_Mesh_Fog), the dither
       still off. A quad lit by the coprocessor's light, a normal a corner:
       with the corners' colours alone (what NCS makes of each normal) the
       colours run evenly between the corners; with the normals, a pixel at
       a corner is that corner's colour still, and the middle, half-way
       between two normals a right angle apart, is what the light makes of
       the normal between them, brighter than the two colours' mean.
       (An untextured polygon's colour is drawn times PsyCross's white, a
       texel of 31 of the console's 32 shades: 248 of 255.) */
    if (PsyX_Mesh_ShadingAvailable())
    {
        static const SVECTOR normal[4] = {
            { 4096, 0, 0, 0 }, { 0, -4096, 0, 0 }, { 0, 0, 4096, 0 }, { -2365, 2365, -2365, 0 }
        };
        MATRIX id = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0, 0, 0 } };
        MATRIX light = { { { 4096, -4096, 4096 }, { 0, -4096, 0 }, { 0, 4096, 0 } }, { 0, 0, 0 } };
        MATRIX colour = { { { 0x44C, 0x300, 0 }, { 0x44C, 0x300, 0 }, { 0x44C, 0, 0 } }, { 0, 0, 0 } };
        const int x0 = 40, y0 = 20, x1 = 280, y1 = 220;
        const int at[5][2] = { { x0 + 1, y0 + 1 }, { x1 - 2, y0 + 1 }, { x0 + 1, y1 - 2 }, { x1 - 2, y1 - 2 },
                               { (x0 + x1) / 2, (y0 + y1) / 2 } };
        CVECTOR gte[4];
        short n[4][3];
        double middle[3], mean[3];
        int pass, worst[2] = { 0, 0 }, k, c, mid[2][3];

        SetRotMatrix(&id);
        SetTransMatrix(&id);
        SetLightMatrix(&light);
        SetColorMatrix(&colour);
        SetBackColor(0x40, 0x40, 0x40);
        for (k = 0; k < 4; k++)
        {
            NormalColor((SVECTOR *)&normal[k], &gte[k]);
            n[k][0] = normal[k].vx;
            n[k][1] = normal[k].vy;
            n[k][2] = normal[k].vz;
        }
        /* the middle is on the edge the quad's two triangles share, from
           corner 1 to corner 2: the normal between theirs, 4096 long, by
           the test's own arithmetic */
        {
            double m[3], len, ir[3];

            for (k = 0; k < 3; k++)
                m[k] = (n[1][k] + n[2][k]) / 2.0;
            len = sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
            for (k = 0; k < 3; k++)
            {
                ir[k] = (light.m[k][0] * m[0] + light.m[k][1] * m[1] + light.m[k][2] * m[2]) / len;
                ir[k] = ir[k] < 0 ? 0 : ir[k];
            }
            for (c = 0; c < 3; c++)
            {
                middle[c] = (0x400 + (colour.m[c][0] * ir[0] + colour.m[c][1] * ir[1] + colour.m[c][2] * ir[2]) / 4096.0) / 16.0;
                middle[c] = middle[c] > 255 ? 255 : middle[c];
            }
            mean[0] = (gte[1].r + gte[2].r) / 2.0 * 248 / 255;
            mean[1] = (gte[1].g + gte[2].g) / 2.0 * 248 / 255;
            mean[2] = (gte[1].b + gte[2].b) / 2.0 * 248 / 255;
            for (c = 0; c < 3; c++)
                middle[c] = middle[c] * 248 / 255;
        }
        for (pass = 0; pass < 2; pass++)
        {
            ClearOTag(arena.ot[1], OT_SLOTS);
            facing_quad(v, x0, y0, x1, y1, 0, 0, 0, 0);
            for (k = 0; k < 4; k++)
            {
                v[k].r = gte[k].r;
                v[k].g = gte[k].g;
                v[k].b = gte[k].b;
            }
            PsyX_Mesh_Begin(&arena.mesh[0]);
            if (pass)
                PsyX_Mesh_Normals(&n[0][0]);
            PsyX_Mesh_Add(0x38, 0, 0, v);
            PsyX_Mesh_End();
            addPrim(arena.ot[1], &arena.mesh[0]);
            frame(arena.ot[1]);
            a = picture(&w, &h);
            PsyX_EndScene();
            for (k = 0; k < 5; k++)
            {
                const unsigned char *q = a + ((size_t)(h - 1 - (at[k][1] * 4 + 2)) * w + at[k][0] * 4 + 2) * 4;

                for (c = 0; c < 3; c++)
                {
                    if (k < 4)
                    {
                        const int want = (c == 0 ? gte[k].r : c == 1 ? gte[k].g : gte[k].b) * 248 / 255;

                        if (worst[pass] < abs(q[c] - want))
                            worst[pass] = abs(q[c] - want);
                    }
                    else
                        mid[pass][c] = q[c];
                }
            }
            free(a);
        }
        printf("mesh: gpu: a lit quad's corners are %d,%d,%d %d,%d,%d %d,%d,%d %d,%d,%d by the coprocessor; "
               "drawn, a corner is within %d of its own with the corners' colours and within %d lit per pixel; "
               "the middle is %d,%d,%d (the two corners' mean %.1f,%.1f,%.1f) and %d,%d,%d (the light on the "
               "normal between, %.1f,%.1f,%.1f)\n",
               gte[0].r, gte[0].g, gte[0].b, gte[1].r, gte[1].g, gte[1].b, gte[2].r, gte[2].g, gte[2].b,
               gte[3].r, gte[3].g, gte[3].b, worst[0], worst[1], mid[0][0], mid[0][1], mid[0][2], mean[0], mean[1],
               mean[2], mid[1][0], mid[1][1], mid[1][2], middle[0], middle[1], middle[2]);
        if (worst[0] > 3 || worst[1] > 3)
            printf("mesh: the light: a corner %d from the coprocessor's colour with the corners' colours, %d lit "
                   "per pixel (3 at most)\n",
                   worst[0], worst[1]);
        CHECK(worst[0] <= 3 && worst[1] <= 3);
        for (c = 0; c < 3; c++)
        {
            CHECK(fabs(mid[0][c] - mean[c]) <= 2.0);
            CHECK(fabs(mid[1][c] - middle[c]) <= 2.0);
        }
        CHECK(middle[0] > mean[0] + 10.0);

        /* The fog: a white floor from depth 600 to 1400, fading from 500 to
           1500 into a blue, fast at first (k (2 - k)): a pixel is the
           colour between white and the blue that its own depth gives, row
           by row; then the fog's end at 1000, with the cut: nothing is
           drawn past the row where the floor is 1000 away. */
        {
            static const float fog[3] = { 0.2f, 0.4f, 0.8f };
            const float fy = 150.0f;
            long past = 0, before = 0;
            int worst_fog = 0, rows = 0, edge;

            for (pass = 0; pass < 2; pass++)
            {
                ClearOTag(arena.ot[1], OT_SLOTS);
                memset(v, 0, sizeof v);
                for (k = 0; k < 4; k++)
                {
                    v[k].x = (k & 1) ? 300.0f : -300.0f;
                    v[k].y = fy;
                    v[k].z = k < 2 ? 1400.0f : 600.0f;
                    v[k].r = v[k].g = v[k].b = 255;
                }
                PsyX_Mesh_Fog(fog, 500.0f, pass ? 1000.0f : 1500.0f, 1.0f, pass);
                PsyX_Mesh_Polygon(&arena.mesh[0], 0x28, 0, 0, v);
                PsyX_Mesh_Fog(NULL, 0, 0, 0, 0);
                addPrim(arena.ot[1], &arena.mesh[0]);
                frame(arena.ot[1]);
                a = picture(&w, &h);
                PsyX_EndScene();
                /* the floor's rows on the screen: 120 + 150 * 160 / depth,
                   from 137.1 (1400 away) to 160 (600) */
                for (y = 138 * 4; y < 160 * 4; y++)
                {
                    const unsigned char *q = a + ((size_t)(h - 1 - y) * w + w / 2) * 4;
                    const double depth = fy * GEOM_H / ((y + 0.5) / 4.0 - SCREEN_H / 2);
                    double part = (depth - 500.0) / ((pass ? 1000.0 : 1500.0) - 500.0);

                    if (pass)
                    {
                        /* (a row and more from the edge) */
                        if (part > 1.02)
                            past += (q[0] | q[1] | q[2]) != 0;
                        else if (part < 0.98)
                            before += (q[0] | q[1] | q[2]) == 0;
                        continue;
                    }
                    part = part * (2.0 - part);
                    rows++;
                    for (c = 0; c < 3; c++)
                    {
                        const int want = (int)(248.0 + (255.0 * fog[c] - 248.0) * part + 0.5);

                        if (worst_fog < abs(q[c] - want))
                            worst_fog = abs(q[c] - want);
                    }
                }
                free(a);
            }
            edge = (int)(SCREEN_H / 2 + fy * GEOM_H / 1000.0);
            printf("mesh: gpu: a floor in the fog: over %d rows a pixel is within %d of the colour its depth "
                   "gives; with the fog's end at 1000 and the cut, %ld pixels drawn past row %d and %ld missing "
                   "before it\n",
                   rows, worst_fog, past, edge, before);
            if (!(rows > 80 && worst_fog <= 2) || past != 0 || before != 0)
                printf("mesh: the fog: %d rows looked at (more than 80 wanted), a pixel %d from its depth's "
                       "colour at most (2), %ld drawn past the end (0), %ld missing before it (0)\n",
                       rows, worst_fog, past, before);
            CHECK(rows > 80 && worst_fog <= 2);
            CHECK(past == 0 && before == 0);
        }
        SetBackColor(0, 0, 0);
    }
    else
        printf("mesh: gpu: no shading per pixel here\n");

    /* Smooth edges (PsyX_SetScreenSamples): a white triangle on black, as
       the window shows it. With a sample a pixel every pixel is white or
       black; with four, the pixels along its edges are between, the rest
       the same; with one again, the first picture. */
    {
        unsigned char *shot[3];
        long white[3], grey[3], differ01 = 0, differ02 = 0;
        int pass, got[3], top = 255;

        for (pass = 0; pass < 3; pass++)
        {
            got[pass] = PsyX_SetScreenSamples(pass == 1 ? 4 : 1);
            /* twice: the window shows the second scene drawn since the
               target was made */
            for (i = 0; i < 2; i++)
            {
                ClearOTag(arena.ot[1], OT_SLOTS);
                memset(v, 0, sizeof v);
                v[0].x = -400.0f;
                v[0].y = -310.0f;
                v[1].x = 520.0f;
                v[1].y = -90.0f;
                v[2].x = -130.0f;
                v[2].y = 420.0f;
                v[0].z = v[1].z = v[2].z = 1000.0f;
                v[0].r = v[0].g = v[0].b = 255;
                PsyX_Mesh_Polygon(&arena.mesh[0], 0x20, 0, 0, v);
                addPrim(arena.ot[1], &arena.mesh[0]);
                frame(arena.ot[1]);
                DrawSync(0);
                PsyX_EndScene();
            }
            shot[pass] = shown(&w, &h);
            white[pass] = grey[pass] = 0;
            /* the triangle's own shade: the picture's middle is inside it */
            top = shot[pass][((size_t)(h / 2) * w + w / 2) * 4];
            for (i = 0; i < w * h; i++)
            {
                const unsigned char *q = shot[pass] + (size_t)i * 4;

                white[pass] += q[0] == top;
                grey[pass] += q[0] > 0 && q[0] < top;
            }
        }
        for (i = 0; i < w * h; i++)
        {
            differ01 += memcmp(shot[0] + (size_t)i * 4, shot[1] + (size_t)i * 4, 3) != 0;
            differ02 += memcmp(shot[0] + (size_t)i * 4, shot[2] + (size_t)i * 4, 3) != 0;
        }
        printf("mesh: gpu: a white triangle in a window of %dx%d: %ld white pixels and %ld between with a "
               "sample a pixel; %ld and %ld with %d; %ld and %ld with one again, %ld pixels not the first's\n",
               w, h, white[0], grey[0], white[1], grey[1], got[1], white[2], grey[2], differ02);
        CHECK(got[0] == 1 && got[2] == 1);
        /* (a window of other than the target's pixels is scaled smoothly,
           and has pixels between on its own: none at four times the
           console's, the target's scale) */
        CHECK(white[0] > (long)w * h / 20 && (grey[0] == 0 || w != SCREEN_W * 4));
        CHECK(differ02 == 0);
        if (got[1] > 1)
        {
            /* the edges' pixels alone: some, and fewer than four for each
               pixel of the picture's width and height */
            CHECK(grey[1] > grey[0] + (w + h) / 4 && grey[1] < grey[0] + 4L * (w + h));
            CHECK(differ01 >= grey[1] - grey[0] && differ01 < 4L * (w + h));
            CHECK(labs(white[1] - white[0]) < 4L * (w + h));
        }
        else
            printf("mesh: gpu: no multisampled target here\n");
        for (pass = 0; pass < 3; pass++)
            free(shot[pass]);
    }

    /* A texture page's first texels with smooth edges: quads of the
       page's first 32 columns of texels (white), the columns before the
       page red, as the title's sky tiles that start a mirrored half there
       (u 0 at the screen's middle). With four samples a pixel the edges'
       pixels are shaded where their middles lie outside the quad, at a
       place in the texture before the quad's: before the page's first
       texel, that was the column of video memory before the page's, a
       seam down the middle of the title's sky. None red. */
    {
        static u_short edge[64 * 32];
        POLY_FT4 *const quads = arena.quads;
        RECT16 at = { 480, 256, 64, 32 };
        unsigned char *shot;
        long red = 0, white = 0;
        int got, k;

        for (y = 0; y < 32; y++)
            for (x = 0; x < 64; x++)
                edge[y * 64 + x] = (u_short)(x < 32 ? 0x801F : 0xFFFF);
        LoadImage(&at, (u_long *)edge);
        PsyX_SetDither(0);
        got = PsyX_SetScreenSamples(4);
        /* twice: the window shows the second scene drawn since the target
           was made */
        for (i = 0; i < 2; i++)
        {
            ClearOTag(arena.ot[1], OT_SLOTS);
            for (k = 0; k < 4; k++)
            {
                POLY_FT4 *q = &quads[k];

                setPolyFT4(q);
                setShadeTex(q, 1);
                setRGB0(q, 128, 128, 128);
                q->tpage = (u_short)getTPage(2, 0, 512, 256);
                /* slanted, as projected */
                setXY4(q, 100 + k * 50, 100, 140 + k * 50, 100, 90 + k * 51, 160, 140 + k * 50, 160);
                setUVWH(q, 0, 0, 31, 31);
                addPrim(arena.ot[1], q);
            }
            frame(arena.ot[1]);
            DrawSync(0);
            PsyX_EndScene();
        }
        shot = shown(&w, &h);
        for (i = 0; i < w * h; i++)
        {
            const unsigned char *q = shot + (size_t)i * 4;

            red += q[0] > 100 && q[1] < 80 && q[2] < 80;
            white += q[0] > 150 && q[1] > 150 && q[2] > 150;
        }
        printf("mesh: gpu: a texture page's first texels with %d samples a pixel: %ld pixels of them, %ld of the "
               "video memory before the page\n",
               got, white, red);
        CHECK(white > 0);
        CHECK(red == 0);
        free(shot);
        PsyX_SetScreenSamples(1);
        PsyX_SetDither(1);
    }

    /* 2D primitives' sharp textures (PsyX_SetSharp2D): sprites and upright
       quads of a checker of single texels over a grey tile, not
       see-through, with texels the console does not draw, and see-through
       in each of the console's four modes; the quads one and a half times
       their texture's size, one mirrored. Green lies beside the checkers
       in VRAM. At four times the console's resolution the pictures with
       and without are the same bytes. At four and a half (a window of
       1440x1080) the nearest texel draws texels four pixels wide and five;
       sharp, each pixel is the cells of the checker it covers by their
       shares, each cell the colour the nearest texel gives it (so a pixel
       within a cell is that colour and one across two their blend), every
       texel four and a half pixels wide, and no green. (The sprites are at
       an odd place, so that their far edges fall in the middle of a
       pixel.) */
    if (PsyX_Sharp2DAvailable())
    {
        static u_short checker[34 * 18];
        static const struct { int quad, u, semi, abr, mirror; const char *name; } cases[] = {
            { 0, 0, 0, 0, 0, "a sprite" },
            { 0, 16, 0, 0, 0, "a sprite with texels not drawn" },
            { 0, 16, 1, 0, 0, "a see-through sprite, averaged" },
            { 0, 16, 1, 1, 0, "a see-through sprite, added" },
            { 0, 16, 1, 2, 0, "a see-through sprite, subtracted" },
            { 0, 16, 1, 3, 0, "a see-through sprite, a quarter added" },
            { 0, 0, 1, 0, 0, "a sprite with see-through texels" },
            { 1, 0, 0, 0, 0, "a quad one and a half times its texture" },
            { 1, 16, 1, 0, 1, "a see-through quad, mirrored" },
        };
        enum { CASES = sizeof cases / sizeof cases[0], AT_X = 41, AT_Y = 41 };
        SPRT *const sprite = &arena.sprite;
        POLY_FT4 *const quad = &arena.quad;
        TILE *const ground = &arena.ground;
        DR_TPAGE *const page = &arena.page;
        RECT16 at = { TEX_X, TEX_Y + 64, 34, 18 };
        unsigned char *shot[2];
        SDL_Event resized;
        int size, c, on, k;

        /* u 0 to 15: white, and blue marked see-through; 16 to 31: yellow
           marked see-through, and not drawn; green right of and below them */
        for (y = 0; y < 18; y++)
            for (x = 0; x < 34; x++)
                checker[y * 34 + x] = (u_short)(x >= 32 || y >= 16 ? 0x83E0
                                                : x < 16 ? (((x ^ y) & 1) ? 0x7FFF : 0x8000 | (20 << 10) | (4 << 5) | 2)
                                                         : (((x ^ y) & 1) ? 0x8000 | (2 << 10) | (28 << 5) | 30 : 0));
        LoadImage(&at, (u_long *)checker);
        PsyX_SetDither(0);
        PsyX_SetScreenSamples(1);

        for (size = 0; size < 2; size++)
        {
            /* a pixel of the console's, in the target's */
            const double scale = size ? 4.5 : 4.0;
            long between = 0, uneven = 0, greens = 0;
            int worst = 0, widest = 0, narrowest = 99;
            double sharp_wide = 0.0, sharp_narrow = 99.0;

            if (size)
            {
                /* the window resized, as PsyCross hears of it */
                SDL_SetWindowSize(SDL_GL_GetCurrentWindow(), 1440, 1080);
                memset(&resized, 0, sizeof resized);
                resized.type = SDL_WINDOWEVENT;
                resized.window.windowID = SDL_GetWindowID(SDL_GL_GetCurrentWindow());
                resized.window.event = SDL_WINDOWEVENT_RESIZED;
                resized.window.data1 = 1440;
                resized.window.data2 = 1080;
                SDL_PushEvent(&resized);
                for (i = 0; i < 2; i++)
                {
                    ClearOTag(arena.ot[1], OT_SLOTS);
                    frame(arena.ot[1]);
                    DrawSync(0);
                    PsyX_EndScene();
                }
            }
            for (c = 0; c < CASES; c++)
            {
                /* a cell of the checker, in the console's pixels */
                const double cell = cases[c].quad ? 1.5 : 1.0;
                /* what is drawn at a scale that is not whole is placed a 256th of
                   a pixel of the console's right and down */
                const double nudge = size ? 1.0 / 256.0 : 0.0;
                /* (dark enough see-through that adding it does not reach white) */
                const int shade = cases[c].semi ? 40 : 128;

                for (on = 0; on < 2; on++)
                {
                    PsyX_SetSharp2D(on);
                    /* (the last linked is drawn first) */
                    ClearOTag(arena.ot[1], OT_SLOTS);
                    if (cases[c].quad)
                    {
                        setPolyFT4(quad);
                        setSemiTrans(quad, cases[c].semi);
                        setRGB0(quad, shade, shade, shade);
                        setXYWH(quad, AT_X, AT_Y, 24, 24);
                        if (cases[c].mirror)
                            setUV4(quad, cases[c].u + 16, 64, cases[c].u, 64, cases[c].u + 16, 80, cases[c].u, 80);
                        else
                            setUVWH(quad, cases[c].u, 64, 16, 16);
                        quad->tpage = (u_short)getTPage(2, cases[c].abr, TEX_X, TEX_Y);
                        quad->clut = 0;
                        addPrim(arena.ot[1], quad);
                    }
                    else
                    {
                        setSprt(sprite);
                        setSemiTrans(sprite, cases[c].semi);
                        setRGB0(sprite, shade, shade, shade);
                        setXY0(sprite, AT_X, AT_Y);
                        setWH(sprite, 16, 16);
                        setUV0(sprite, cases[c].u, 64);
                        sprite->clut = 0;
                        addPrim(arena.ot[1], sprite);
                    }
                    setDrawTPage(page, 1, 0, getTPage(2, cases[c].abr, TEX_X, TEX_Y));
                    addPrim(arena.ot[1], page);
                    setTile(ground);
                    setRGB0(ground, 150, 140, 130);
                    setXY0(ground, 0, 0);
                    setWH(ground, SCREEN_W, SCREEN_H);
                    addPrim(arena.ot[1], ground);
                    frame(arena.ot[1]);
                    shot[on] = picture(&w, &h);
                    PsyX_EndScene();
                }
                CHECK(w == (int)(SCREEN_W * scale) && h == (int)(SCREEN_H * scale));
                if (!size)
                {
                    /* a whole scale: the same bytes */
                    {
                        long differ = 0;

                        for (i = 0; i < w * h; i++)
                            differ += memcmp(shot[0] + (size_t)i * 4, shot[1] + (size_t)i * 4, 3) != 0;
                        printf("mesh: sharp 2D, %s, at a whole scale: %ld pixels are not the nearest texel's\n",
                               cases[c].name, differ);
                        CHECK(differ == 0);
                    }
                }
                else
                {
                    /* each pixel wholly inside the checker: the cells it
                       covers by their shares, a cell's colour the nearest
                       texel's at its middle */
                    const int first = (int)(AT_X * scale) + 1, last = (int)((AT_X + 16 * cell) * scale) - 1;
                    int runs = 0;

                    for (y = first; y < last; y++)
                    {
                        for (x = first; x < last; x++)
                        {
                            const unsigned char *q0 = shot[0] + ((size_t)(h - 1 - y) * w + x) * 4;
                            const unsigned char *q1 = shot[1] + ((size_t)(h - 1 - y) * w + x) * 4;
                            double want[3] = { 0.0, 0.0, 0.0 };
                            int cx, cy, far0 = 0, far1 = 0;

                            for (cy = 0; cy < 16; cy++)
                            {
                                const double top = (AT_Y + cy * cell + nudge) * scale, bottom = (AT_Y + (cy + 1) * cell + nudge) * scale;
                                double sy = (bottom < y + 1 ? bottom : y + 1) - (top > y ? top : y);

                                if (sy <= 0.0)
                                    continue;
                                sy = sharp_share(sy);
                                for (cx = 0; cx < 16; cx++)
                                {
                                    const double left = (AT_X + cx * cell + nudge) * scale, right = (AT_X + (cx + 1) * cell + nudge) * scale;
                                    double sx = (right < x + 1 ? right : x + 1) - (left > x ? left : x);
                                    const unsigned char *m;

                                    if (sx <= 0.0)
                                        continue;
                                    sx = sharp_share(sx);
                                    m = shot[0] + ((size_t)(h - 1 - (int)((top + bottom) / 2)) * w + (int)((left + right) / 2)) * 4;
                                    for (k = 0; k < 3; k++)
                                        want[k] += sx * sy * m[k];
                                }
                            }
                            for (k = 0; k < 3; k++)
                            {
                                const int d0 = abs(q0[k] - (int)(want[k] + 0.5)), d1 = abs(q1[k] - (int)(want[k] + 0.5));

                                if (far0 < d0)
                                    far0 = d0;
                                if (far1 < d1)
                                    far1 = d1;
                            }
                            uneven += far0 > 3;
                            between += memcmp(q0, q1, 3) != 0;
                            if (worst < far1)
                                worst = far1;
                        }
                    }
                    /* green: more of it than of red and blue, as none of
                       the checkers' colours nor the tile's blended with
                       them has; anywhere (the sprite's right and lower
                       edges are in the middle of a pixel, which the sprite
                       covers and whose part past the edge is the green's
                       in VRAM) */
                    for (i = 0; i < w * h; i++)
                    {
                        const unsigned char *q1 = shot[1] + (size_t)i * 4;

                        greens += q1[1] > q1[0] + 40 && q1[1] > q1[2] + 40;
                    }
                    /* the first case's texels' widths along a row in a
                       cell's middle: runs of the nearest texel's pixels;
                       sharp, the white texels' shares of the pixels from
                       the blue before each to the blue after */
                    if (c == 0)
                    {
                        const int row = h - 1 - (int)((AT_Y + 0.5) * scale);
                        const int blue = shot[0][((size_t)row * w + (int)((AT_X + 0.5) * scale)) * 4];
                        const int white = shot[0][((size_t)row * w + (int)((AT_X + 1.5) * scale)) * 4];
                        int was = -1, length = 0;

                        for (x = (int)(AT_X * scale); x <= (int)((AT_X + 16) * scale); x++)
                        {
                            const int now = x < (int)((AT_X + 16) * scale) ? shot[0][((size_t)row * w + x) * 4] : -1;

                            if (now != was)
                            {
                                /* (but the first and the last, cut by the sprite's edges) */
                                if (was >= 0 && runs++ > 0 && now >= 0)
                                {
                                    if (widest < length)
                                        widest = length;
                                    if (narrowest > length)
                                        narrowest = length;
                                }
                                was = now;
                                length = 0;
                            }
                            length++;
                        }
                        for (k = 1; k < 15; k += 2)
                        {
                            double wide = 0.0;

                            for (x = (int)((AT_X + k - 0.5) * scale); x < (int)((AT_X + k + 1.5) * scale); x++)
                                wide += (double)(shot[1][((size_t)row * w + x) * 4] - blue) / (white - blue);
                            if (sharp_wide < wide)
                                sharp_wide = wide;
                            if (sharp_narrow > wide)
                                sharp_narrow = wide;
                        }
                        CHECK(white > blue + 100);
                    }
                }
                free(shot[0]);
                free(shot[1]);
                if (size)
                {
                    printf("mesh: gpu: sharp 2D at 4.5 times, %s: a pixel within %d of its cells' shares, %ld pixels "
                           "not the nearest texel's; the nearest texel's, %ld more than 3 from them\n",
                           cases[c].name, worst, between, uneven);
                    if (worst > 3 || between == 0 || uneven == 0 || greens != 0)
                        printf("mesh: sharp 2D, %s: a pixel %d from its cells' shares (3 at most), %ld pixels changed "
                               "and %ld of the nearest texel's uneven (some of each wanted), %ld green (0)\n",
                               cases[c].name, worst, between, uneven, greens);
                    CHECK(worst <= 3);
                    CHECK(between > 0 && uneven > 0);
                    CHECK(greens == 0);
                    between = uneven = greens = 0;
                    worst = 0;
                }
            }
            if (!size)
                printf("mesh: gpu: sharp 2D at 4 times: %d pictures of %dx%d the same bytes as the nearest texel's\n",
                       (int)CASES, w, h);
            else
            {
                printf("mesh: gpu: at 4.5 times a texel is %d to %d pixels wide as the nearest texel, %.2f to %.2f "
                       "sharp\n",
                       narrowest, widest, sharp_narrow, sharp_wide);
                CHECK(widest - narrowest == 1);
                CHECK(sharp_wide - sharp_narrow < 0.1 && fabs(sharp_wide - 4.5) < 0.1);
            }
        }
        PsyX_SetSharp2D(0);

        /* The text filter (PsyX_SetTextFilter) beside the pictures'
           (PsyX_SetPictureFilter), both smooth, at four and a half times: a
           sprite of 8 by 8 texels and one of 16 by 8 are text, filtered and
           counted by the text's filter alone, one of 16 by 16 a picture, by
           the pictures' alone; without the filters none is. The 8 by 8, the
           corner of the checker's white and blue part, smoothed is another
           picture than the nearest texel's and has none of the yellow right
           of it nor of the green below: no texel from outside the
           primitive. */
        {
            static const struct { int w, h, text, picture; } sprites[] = { { 8, 8, 1, 0 }, { 16, 8, 1, 0 },
                                                                         { 16, 16, 0, 1 } };
            const int tpage = getTPage(2, 0, TEX_X, TEX_Y);
            unsigned int text0, pictures0;
            unsigned char *pic, *plain = NULL;
            long yellows = 0, others = 0, differ = 0;
            int s, filtered;

            for (s = 0; s < 3; s++)
            {
                for (filtered = 0; filtered < 2; filtered++)
                {
                    PsyX_SetTextFilter(filtered ? PSYX_PICTURE_SMOOTH : 0);
                    PsyX_SetPictureFilter(filtered ? PSYX_PICTURE_SMOOTH : 0);
                    text0 = PsyX_TextFilterCount();
                    pictures0 = PsyX_PictureFilterCount();
                    ClearOTag(arena.ot[1], OT_SLOTS);
                    setSprt(sprite);
                    setSemiTrans(sprite, 0);
                    setRGB0(sprite, 128, 128, 128);
                    setXY0(sprite, AT_X, AT_Y);
                    setWH(sprite, sprites[s].w, sprites[s].h);
                    setUV0(sprite, 16 - sprites[s].w, 80 - sprites[s].h);
                    sprite->clut = 0;
                    addPrim(arena.ot[1], sprite);
                    setDrawTPage(page, 1, 0, tpage);
                    addPrim(arena.ot[1], page);
                    setTile(ground);
                    setRGB0(ground, 150, 140, 130);
                    setXY0(ground, 0, 0);
                    setWH(ground, SCREEN_W, SCREEN_H);
                    addPrim(arena.ot[1], ground);
                    frame(arena.ot[1]);
                    pic = picture(&w, &h);
                    PsyX_EndScene();
                    CHECK(PsyX_TextFilterCount() - text0 == (unsigned int)(filtered && sprites[s].text));
                    CHECK(PsyX_PictureFilterCount() - pictures0 == (unsigned int)(filtered && sprites[s].picture));
                    if (s == 0 && !filtered)
                    {
                        plain = pic;
                        continue;
                    }
                    if (s == 0)
                    {
                        for (i = 0; i < w * h; i++)
                        {
                            const unsigned char *q = pic + (size_t)i * 4;

                            yellows += q[0] > q[2] + 80 && q[1] > q[2] + 80;
                            others += q[1] > q[0] + 40 && q[1] > q[2] + 40;
                            differ += memcmp(q, plain + (size_t)i * 4, 3) != 0;
                        }
                        free(plain);
                    }
                    free(pic);
                }
            }
            printf("mesh: gpu: text smoothed at 4.5 times: %ld pixels another than the nearest texel's, %ld yellow, "
                   "%ld green\n",
                   differ, yellows, others);
            CHECK(differ > 0 && yellows == 0 && others == 0);
            PsyX_SetTextFilter(0);
            PsyX_SetPictureFilter(0);
        }
    }
    else
        printf("mesh: gpu: no sharp 2D here\n");
    /* The screen's resolution (PsyX_SetScreenResolution) and its upscale to
       the window (PsyX_SetScreenUpscale): a checker of single texels, black
       and white, on a quad a texel a console's pixel, drawn at 100, 75 and
       50 of the window's pixels each way with each filter, and the target
       made at 25 and at the console's own. The target is that share of the
       window; the console's has its 240 rows. At 100 the three filters
       give the same picture, without a pixel between black and white. At
       50 (two of the window's pixels a target's, each way) nearest and
       sharp give the same picture, blocks of black and white, and bilinear
       pixels between along the texels' edges. At 75 (a scale of 4/3)
       nearest still gives none between, its blocks uneven; sharp some, at
       a block's sides; bilinear more. */
    {
        static u_short checker2[64 * 64];
        static const int percents[5] = { 100, 75, 50, 25, 0 };
        static const int kinds[3] = { PSYX_UPSCALE_NEAREST, PSYX_UPSCALE_SHARP, PSYX_UPSCALE_BILINEAR };
        static const char *const kind_names[3] = { "nearest", "sharp", "bilinear" };
        POLY_FT4 *const q = &arena.quads[0];
        RECT16 at = { 768, 256, 64, 64 };
        unsigned char *shot[3][3] = { { NULL } };
        long between[3][3] = { { 0 } };
        int sizes[5][2], ww, wh, p, k, pass;

        for (y = 0; y < 64; y++)
            for (x = 0; x < 64; x++)
                checker2[y * 64 + x] = (u_short)(((x + y) & 1) ? 0x7FFF : 0x8000);
        LoadImage(&at, (u_long *)checker2);
        PsyX_SetScreenSamples(1);
        PsyX_GetScreenSize(&ww, &wh);
        for (p = 0; p < 5; p++)
            for (k = 0; k < 3; k++)
            {
                if (p >= 3 && k > 0)
                    break;
                PsyX_SetScreenResolution(percents[p]);
                PsyX_SetScreenUpscale(kinds[k]);
                /* twice: the window shows the second scene drawn since the
                   target was made */
                for (pass = 0; pass < 2; pass++)
                {
                    ClearOTag(arena.ot[1], OT_SLOTS);
                    setPolyFT4(q);
                    setShadeTex(q, 1);
                    setRGB0(q, 128, 128, 128);
                    q->tpage = (u_short)getTPage(2, 0, 768, 256);
                    setXY4(q, 128, 88, 192, 88, 128, 152, 192, 152);
                    setUVWH(q, 0, 0, 64, 64);
                    addPrim(arena.ot[1], q);
                    frame(arena.ot[1]);
                    DrawSync(0);
                    PsyX_EndScene();
                }
                PsyX_GetScreenTargetSize(&sizes[p][0], &sizes[p][1]);
                if (p >= 3)
                    continue;
                shot[p][k] = shown(&w, &h);
                /* the quad's inside in the window, a pixel of the console's in */
                for (y = 89 * h / SCREEN_H; y < 151 * h / SCREEN_H; y++)
                    for (x = 129 * w / SCREEN_W; x < 191 * w / SCREEN_W; x++)
                    {
                        const unsigned char *px = shot[p][k] + ((size_t)(h - 1 - y) * w + x) * 4;

                        between[p][k] += px[0] > 24 && px[0] < 224;
                    }
            }
        PsyX_SetScreenResolution(100);
        PsyX_SetScreenUpscale(PSYX_UPSCALE_SHARP);
        printf("mesh: gpu: the screen's resolution in a window of %dx%d: 100 %dx%d, 75 %dx%d, 50 %dx%d, 25 %dx%d, "
               "console %dx%d\n",
               ww, wh, sizes[0][0], sizes[0][1], sizes[1][0], sizes[1][1], sizes[2][0], sizes[2][1], sizes[3][0],
               sizes[3][1], sizes[4][0], sizes[4][1]);
        for (p = 0; p < 3; p++)
            printf("mesh: gpu: upscaled from %d: pixels between black and white: %s %ld, %s %ld, %s %ld\n",
                   percents[p], kind_names[0], between[p][0], kind_names[1], between[p][1], kind_names[2],
                   between[p][2]);
        CHECK(sizes[0][0] == ww && sizes[0][1] == wh);
        CHECK(sizes[1][0] == ww * 75 / 100 && sizes[1][1] == wh * 75 / 100);
        CHECK(sizes[2][0] == ww / 2 && sizes[2][1] == wh / 2);
        CHECK(sizes[3][1] >= SCREEN_H && sizes[4][1] >= SCREEN_H);
        if (ww * 3 == wh * 4 && wh >= SCREEN_H * 4)
        {
            /* a window of 4:3: the console's is 320x240, as is a quarter of
               four times it */
            CHECK(sizes[4][0] == SCREEN_W && sizes[4][1] == SCREEN_H);
            CHECK(sizes[3][0] == ww / 4 && sizes[3][1] == wh / 4);
        }
        CHECK(between[0][0] == 0 && between[0][1] == 0 && between[0][2] == 0);
        CHECK(memcmp(shot[0][0], shot[0][1], (size_t)w * h * 4) == 0);
        CHECK(memcmp(shot[0][0], shot[0][2], (size_t)w * h * 4) == 0);
        CHECK(between[2][0] == 0 && between[2][1] == 0 && between[2][2] > 0);
        CHECK(memcmp(shot[2][0], shot[2][1], (size_t)w * h * 4) == 0);
        CHECK(between[1][0] == 0 && between[1][1] > 0 && between[1][2] > between[1][1]);
        for (p = 0; p < 3; p++)
            for (k = 0; k < 3; k++)
                free(shot[p][k]);
    }

    return 1;
}
#endif

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: alphaville_mesh WORK [--gpu]\n");
        return 2;
    }
    /* each line written at once: what was checked before a crash is kept */
    setvbuf(stdout, NULL, _IONBF, 0);
    PsyX_SetPrimBase(&arena);

    if (argc > 2 && strcmp(argv[2], "--gpu") == 0)
    {
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
        if (!test_gpu())
            return 0;
#else
        printf("alphaville-test: skipped: no GL to read back\n");
        return 0;
#endif
    }
    else
    {
        test_thread_seconds();
        test_trace(argv[1]);
    }

    if (failed)
        printf("mesh: %d check(s) failed\n", failed);
    else
        printf("mesh: all checks passed\n");
    fflush(stdout);
    /* With a window, leave without PsyCross's shutdown (its exit handler):
       under Mesa's software GL in CI, deleting its GL objects there crashed
       after the checks had passed. */
    if (argc > 2)
        _Exit(failed ? 1 : 0);
    return failed ? 1 : 0;
}
