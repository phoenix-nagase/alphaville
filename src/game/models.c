/* Replacement aircraft models (models.h; docs/models.md): the reader of
   the player's files and what the drawer asks of a model read. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "models.h"
#include "../platform/log.h"
#include "../platform/prefs.h"

static void cross(const float a[3], const float b[3], float out[3])
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static float dot(const float a[3], const float b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/* --- The reader: Wavefront OBJ

   Read: "v x y z" with an optional colour "r g b" (0 to 1) after it, "vn
   x y z", and "f" with three corners or more (a polygon is cut into
   triangles about its first corner), each "v", "v/vt", "v//vn" or
   "v/vt/vn", numbers from 1 or, negative, back from the last. Everything
   else (textures, materials, groups, lines) is passed over. A corner with
   a normal keeps it; a file without normals is given smooth ones, the sum
   of the faces about each vertex. A face's corners run anti-clockwise
   seen from outside, as the format has them. */

typedef struct
{
    AlphavilleModel model;
    AlphavilleModelVertex *v;
    unsigned short *t;
} Read;

/* A corner (a vertex and a normal of the file) as a vertex of the model:
   the one made for the pair before, or a new one. */
typedef struct
{
    int v, n, made;
} Corner;

static void fail(char *error, int size, const char *why)
{
    if (error && size > 0)
        snprintf(error, (size_t)size, "%s", why);
}

AlphavilleModel *alphaville_model_read(const char *text, char *error, int error_size)
{
    float (*places)[6] = NULL, (*normals)[3] = NULL;
    Corner *corners = NULL;
    int *faces = NULL; /* three corners' numbers a triangle */
    int place_count = 0, normal_count = 0, corner_count = 0, face_count = 0;
    int place_room = 0, normal_room = 0, corner_room = 0, face_room = 0;
    int with_normals = 1, i, j, k;
    const char *line = text;
    Read *r = NULL;

    while (*line)
    {
        const char *end = strchr(line, '\n');
        const char *p = line;

        if (!end)
            end = line + strlen(line);
        while (p < end && (*p == ' ' || *p == '\t'))
            p++;
        if (end - p > 2 && p[0] == 'v' && (p[1] == ' ' || p[1] == '\t'))
        {
            float x[6] = { 0, 0, 0, -1, -1, -1 };

            if (sscanf(p + 2, "%f %f %f %f %f %f", &x[0], &x[1], &x[2], &x[3], &x[4], &x[5]) >= 3)
            {
                if (place_count == place_room)
                {
                    place_room = place_room ? place_room * 2 : 1024;
                    places = (float (*)[6])realloc(places, sizeof(*places) * (size_t)place_room);
                }
                memcpy(places[place_count++], x, sizeof x);
            }
        }
        else if (end - p > 3 && p[0] == 'v' && p[1] == 'n' && (p[2] == ' ' || p[2] == '\t'))
        {
            float x[3] = { 0, 0, 0 };

            sscanf(p + 3, "%f %f %f", &x[0], &x[1], &x[2]);
            if (normal_count == normal_room)
            {
                normal_room = normal_room ? normal_room * 2 : 1024;
                normals = (float (*)[3])realloc(normals, sizeof(*normals) * (size_t)normal_room);
            }
            memcpy(normals[normal_count++], x, sizeof x);
        }
        else if (end - p > 2 && p[0] == 'f' && (p[1] == ' ' || p[1] == '\t'))
        {
            int first = -1, last = -1;

            p += 2;
            while (p < end)
            {
                char *after;
                long v, n = 0;
                int c;

                while (p < end && (*p == ' ' || *p == '\t' || *p == '\r'))
                    p++;
                if (p >= end)
                    break;
                v = strtol(p, &after, 10);
                if (after == p)
                    break;
                p = after;
                if (p < end && *p == '/')
                {
                    p++;
                    strtol(p, &after, 10); /* the texture's, passed over */
                    p = after;
                    if (p < end && *p == '/')
                    {
                        p++;
                        n = strtol(p, &after, 10);
                        p = after;
                    }
                }
                v = v < 0 ? place_count + v : v - 1;
                n = n < 0 ? normal_count + n : n - 1;
                if (v < 0 || v >= place_count)
                {
                    first = -2;
                    break;
                }
                if (n < 0 || n >= normal_count)
                {
                    n = -1;
                    with_normals = 0;
                }
                if (corner_count == corner_room)
                {
                    corner_room = corner_room ? corner_room * 2 : 4096;
                    corners = (Corner *)realloc(corners, sizeof(*corners) * (size_t)corner_room);
                }
                c = corner_count++;
                corners[c].v = (int)v;
                corners[c].n = (int)n;
                corners[c].made = -1;
                if (first < 0)
                    first = c;
                else if (last >= 0 && last != first)
                {
                    if (face_count + 3 > face_room)
                    {
                        face_room = face_room ? face_room * 2 : 4096;
                        faces = (int *)realloc(faces, sizeof(*faces) * (size_t)face_room);
                    }
                    faces[face_count++] = first;
                    faces[face_count++] = last;
                    faces[face_count++] = c;
                }
                last = c;
            }
            if (first == -2)
            {
                fail(error, error_size, "a face names a vertex the file does not have");
                goto done;
            }
        }
        line = *end ? end + 1 : end;
    }
    if (face_count == 0)
    {
        fail(error, error_size, "no faces (lines \"f\") in it");
        goto done;
    }
    if (face_count / 3 > ALPHAVILLE_MODEL_TRIANGLES)
    {
        fail(error, error_size, "more triangles than a model may have (21845)");
        goto done;
    }

    /* without normals: a vertex's is the sum over the faces about it, each
       as large as its face, and its corners are one vertex of the model */
    if (!with_normals)
    {
        free(normals);
        normals = (float (*)[3])calloc((size_t)place_count, sizeof(*normals));
        normal_count = place_count;
        for (i = 0; i < face_count; i += 3)
        {
            const float *a = places[corners[faces[i]].v], *b = places[corners[faces[i + 1]].v],
                        *c = places[corners[faces[i + 2]].v];
            const float ab[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
            const float ac[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
            float n[3];

            cross(ab, ac, n);
            for (j = 0; j < 3; j++)
                for (k = 0; k < 3; k++)
                    normals[corners[faces[i + j]].v][k] += n[k];
        }
        for (i = 0; i < corner_count; i++)
            corners[i].n = corners[i].v;
    }

    r = (Read *)calloc(1, sizeof(*r));
    r->v = (AlphavilleModelVertex *)malloc(sizeof(*r->v) * ALPHAVILLE_MODEL_VERTICES);
    r->t = (unsigned short *)malloc(sizeof(*r->t) * (size_t)face_count);
    {
        /* a vertex of the model for each pair of a place and a normal: the
           last made for the place is tried first (a list by place) */
        int *by_place = (int *)malloc(sizeof(int) * (size_t)place_count);
        int *next = (int *)malloc(sizeof(int) * ALPHAVILLE_MODEL_VERTICES);
        int *normal_of = (int *)malloc(sizeof(int) * ALPHAVILLE_MODEL_VERTICES);
        int count = 0, full = 0;

        for (i = 0; i < place_count; i++)
            by_place[i] = -1;
        for (i = 0; i < face_count && !full; i++)
        {
            const Corner *c = &corners[faces[i]];
            int at;

            for (at = by_place[c->v]; at >= 0; at = next[at])
                if (normal_of[at] == c->n)
                    break;
            if (at < 0)
            {
                AlphavilleModelVertex *v;
                const float *p = places[c->v], *n = normals[c->n];
                float length = sqrtf(dot(n, n));

                if (count >= ALPHAVILLE_MODEL_VERTICES)
                {
                    full = 1;
                    break;
                }
                at = count++;
                v = &r->v[at];
                /* the file's axes (x right, y up, z to the tail) turned
                   over into the game's (y down, z forward) */
                v->at[0] = p[0];
                v->at[1] = -p[1];
                v->at[2] = -p[2];
                v->normal[0] = length > 0 ? n[0] / length : 0;
                v->normal[1] = length > 0 ? -n[1] / length : -1;
                v->normal[2] = length > 0 ? -n[2] / length : 0;
                for (k = 0; k < 3; k++)
                {
                    const float x = p[3] < 0 ? 0.75f : p[3 + k] < 0 ? 0 : p[3 + k] > 1 ? 1 : p[3 + k];

                    v->rgb[k] = (unsigned char)(x * 255.0f + 0.5f);
                }
                v->pad = 0;
                normal_of[at] = c->n;
                next[at] = by_place[c->v];
                by_place[c->v] = at;
            }
            r->t[i] = (unsigned short)at;
        }
        free(by_place);
        free(next);
        free(normal_of);
        if (full)
        {
            fail(error, error_size, "more vertices than a model may have (32768)");
            alphaville_model_free(&r->model);
            r = NULL;
            goto done;
        }
        r->model.vertex_count = count;
    }
    /* the game's order: seen from outside the corners run clockwise on
       the screen, so the cross product of a triangle's first two sides
       points inward; by the corners' normals */
    for (i = 0; i < face_count; i += 3)
    {
        const AlphavilleModelVertex *a = &r->v[r->t[i]], *b = &r->v[r->t[i + 1]], *c = &r->v[r->t[i + 2]];
        const float ab[3] = { b->at[0] - a->at[0], b->at[1] - a->at[1], b->at[2] - a->at[2] };
        const float ac[3] = { c->at[0] - a->at[0], c->at[1] - a->at[1], c->at[2] - a->at[2] };
        const float n[3] = { a->normal[0] + b->normal[0] + c->normal[0], a->normal[1] + b->normal[1] + c->normal[1],
                             a->normal[2] + b->normal[2] + c->normal[2] };
        float g[3];

        cross(ab, ac, g);
        if (dot(g, n) > 0)
        {
            const unsigned short t = r->t[i + 1];

            r->t[i + 1] = r->t[i + 2];
            r->t[i + 2] = t;
        }
    }
    r->model.vertices = r->v;
    r->model.triangles = r->t;
    r->model.triangle_count = face_count / 3;
    for (k = 0; k < 3; k++)
    {
        r->model.low[k] = r->model.high[k] = r->v[0].at[k];
        for (i = 1; i < r->model.vertex_count; i++)
        {
            if (r->model.low[k] > r->v[i].at[k])
                r->model.low[k] = r->v[i].at[k];
            if (r->model.high[k] < r->v[i].at[k])
                r->model.high[k] = r->v[i].at[k];
        }
    }
    if (!(r->model.high[2] > r->model.low[2]))
    {
        fail(error, error_size, "it has no length (along z)");
        alphaville_model_free(&r->model);
        r = NULL;
    }
done:
    free(places);
    free(normals);
    free(corners);
    free(faces);
    return r ? &r->model : NULL;
}

void alphaville_model_free(AlphavilleModel *m)
{
    Read *r = (Read *)m; /* the model is its first member */

    if (!r)
        return;
    free(r->v);
    free(r->t);
    free(r);
}

/* --- The player's files */

static AlphavilleModel *loaded[ALPHAVILLE_MODEL_AIRCRAFT];
static int tried[ALPHAVILLE_MODEL_AIRCRAFT];

const AlphavilleModel *alphaville_model(int aircraft)
{
    char name[32], error[128] = "";
    char *path, *text = NULL;
    FILE *f;
    long size;

    if (aircraft < 0 || aircraft >= ALPHAVILLE_MODEL_AIRCRAFT)
        return NULL;
    if (tried[aircraft])
        return loaded[aircraft];
    tried[aircraft] = 1;
    snprintf(name, sizeof name, "models/%d.obj", aircraft);
    path = alphaville_prefs_path(name);
    if (!path)
        return NULL;
    f = fopen(path, "rb");
    free(path);
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 0 && size < (64L << 20) && fseek(f, 0, SEEK_SET) == 0 &&
        (text = (char *)malloc((size_t)size + 1)) != NULL && fread(text, 1, (size_t)size, f) == (size_t)size)
    {
        text[size] = 0;
        loaded[aircraft] = alphaville_model_read(text, error, sizeof error);
    }
    else
        snprintf(error, sizeof error, "it cannot be read");
    fclose(f);
    free(text);
    if (loaded[aircraft])
    {
        loaded[aircraft]->aircraft = aircraft;
        printf("alphaville: models: %s: aircraft %d from the player's file, %d vertices, %d triangles\n", name,
               aircraft, loaded[aircraft]->vertex_count, loaded[aircraft]->triangle_count);
    }
    else
        alphaville_error("models: %s is not used: %s", name, error);
    return loaded[aircraft];
}

/* --- For the drawer */

void alphaville_model_fit(const AlphavilleModel *m, const float low[3], const float high[3], float *scale,
                          float add[3])
{
    const float length = m->high[2] - m->low[2];
    int j;

    *scale = length > 0 ? (high[2] - low[2]) / length : 1.0f;
    for (j = 0; j < 3; j++)
        add[j] = (low[j] + high[j]) * 0.5f - *scale * (m->low[j] + m->high[j]) * 0.5f;
}

void alphaville_model_colours(const AlphavilleModel *m, const AlphavilleModelLight *light, unsigned char (*rgb)[3])
{
    /* the fixed light: towards it, up and a little ahead and aside */
    static const float sun[3] = { 0.2526f, -0.9093f, 0.3317f };
    int i, c, k;

    for (i = 0; i < m->vertex_count; i++)
    {
        const AlphavilleModelVertex *v = &m->vertices[i];
        float shade[3];

        if (light)
        {
            float lit[3];

            for (k = 0; k < 3; k++)
            {
                lit[k] = dot(light->light[k], v->normal);
                lit[k] = lit[k] < 0 ? 0 : lit[k];
            }
            for (c = 0; c < 3; c++)
                shade[c] = (light->back[c] + dot(light->colour[c], lit)) * 2.0f;
        }
        else
        {
            const float d = dot(sun, v->normal);

            shade[0] = shade[1] = shade[2] = 0.62f + 0.48f * (d < 0 ? 0 : d);
        }
        for (c = 0; c < 3; c++)
        {
            const float x = v->rgb[c] * (shade[c] < 0 ? 0 : shade[c]);

            rgb[i][c] = (unsigned char)(x > 255 ? 255 : x + 0.5f);
        }
    }
}

static float sort_depth[ALPHAVILLE_MODEL_TRIANGLES];

static int farther_first(const void *a, const void *b)
{
    const float da = sort_depth[*(const unsigned short *)a], db = sort_depth[*(const unsigned short *)b];

    return da > db ? -1 : da < db ? 1 : (int)*(const unsigned short *)a - (int)*(const unsigned short *)b;
}

int alphaville_model_facing(const AlphavilleModel *m, const float (*at)[3], unsigned short *order)
{
    int i, n = 0;

    for (i = 0; i < m->triangle_count; i++)
    {
        const float *a = at[m->triangles[i * 3]], *b = at[m->triangles[i * 3 + 1]], *c = at[m->triangles[i * 3 + 2]];
        const double det = (double)a[0] * ((double)b[1] * c[2] - (double)b[2] * c[1]) -
                           (double)a[1] * ((double)b[0] * c[2] - (double)b[2] * c[0]) +
                           (double)a[2] * ((double)b[0] * c[1] - (double)b[1] * c[0]);

        if (!(det > 0))
            continue;
        sort_depth[i] = a[2] + b[2] + c[2];
        order[n++] = (unsigned short)i;
    }
    qsort(order, (size_t)n, sizeof(order[0]), farther_first);
    return n;
}
