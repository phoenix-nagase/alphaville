/* Replacement aircraft models (models.h; docs/models.md): the readers of
   the player's files, OBJ and glTF (through cgltf, extern/cgltf), and what
   the drawer asks of a model read. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "models.h"
#include "png.h"
#include "cgltf.h"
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

typedef struct
{
    AlphavilleModel model;
    AlphavilleModelVertex *v;
    unsigned short *t;
    unsigned char *texture, *textured;
} Read;

static void fail(char *error, int size, const char *why)
{
    if (error && size > 0)
        snprintf(error, (size_t)size, "%s", why);
}

/* What every reader does last, its vertices and triangles made: the
   triangles put in the game's order, the box found and the model's length
   checked. Frees r and returns 0 (why in error) for a model with no
   length. */
static int model_finish(Read *r, char *error, int error_size)
{
    int i, k;

    /* the game's order: seen from outside the corners run clockwise on
       the screen, so the cross product of a triangle's first two sides
       points inward; by the corners' normals */
    for (i = 0; i < r->model.triangle_count * 3; i += 3)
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
        return 0;
    }
    return 1;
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

/* A corner (a vertex and a normal of the file) as a vertex of the model:
   the one made for the pair before, or a new one. */
typedef struct
{
    int v, n, made;
} Corner;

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
                v->uv[0] = v->uv[1] = 0;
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
    r->model.vertices = r->v;
    r->model.triangles = r->t;
    r->model.triangle_count = face_count / 3;
    if (!model_finish(r, error, error_size))
        r = NULL;
done:
    free(places);
    free(normals);
    free(corners);
    free(faces);
    return r ? &r->model : NULL;
}

/* --- The reader: glTF 2.0 (cgltf, extern/cgltf)

   Read: the triangles of every mesh in the file's scene (its default, else
   its first; without one every node that has no parent, and without nodes
   every mesh), each node's mesh placed by the node's transform and its
   parents'; of each triangle list, strip or fan, the positions, the normals
   (NORMAL), the vertices' colours (COLOR_0) and the material's base
   colour (its factor). Points and lines, skins, morph targets, animations,
   cameras and lights are passed over; a file compressed with Draco or
   meshopt is refused. Without normals a vertex is given a smooth one, the
   sum over the faces about each place, as an OBJ's. The format's colours
   are linear, the game's are as shown: they are converted (sRGB). Its
   axes are y up and the nose towards +z, the right wing towards -x: turned
   about y into an OBJ's, then into the game's as an OBJ's. */

/* A linear colour (0 to 1) as shown, a byte. */
static unsigned char shown(float x)
{
    x = x < 0 ? 0 : x > 1 ? 1 : x;
    x = x <= 0.0031308f ? 12.92f * x : 1.055f * powf(x, 1.0f / 2.4f) - 0.055f;
    return (unsigned char)(x * 255.0f + 0.5f);
}

typedef struct
{
    Read *r;
    int vertices, indices; /* made so far */
    unsigned char *own_normal; /* by vertex: the file gave it */
    const char *why;           /* the first reason to refuse */
    /* the texture: the first base colour texture's picture of a triangle
       met; the triangles with another, and the places in it past 0 to 1 */
    const cgltf_image *image;
    int others, clamped;
} GltfRead;

/* The texture view of the material's base colour, NULL without one. */
static const cgltf_texture_view *base_texture(const cgltf_material *mat)
{
    if (!mat || !mat->has_pbr_metallic_roughness)
        return NULL;
    if (!mat->pbr_metallic_roughness.base_color_texture.texture ||
        !mat->pbr_metallic_roughness.base_color_texture.texture->image)
        return NULL;
    return &mat->pbr_metallic_roughness.base_color_texture;
}

/* How many triangles a list, strip or fan of triangles makes. */
static int triangles_of(const cgltf_primitive *p)
{
    const int n = p->indices ? (int)p->indices->count : p->attributes_count ? (int)p->attributes[0].data->count : 0;

    return p->type == cgltf_primitive_type_triangles ? n / 3 : n >= 3 ? n - 2 : 0;
}

/* The triangles of the primitive p of a node whose transform is m (the
   format's 4x4, by columns) into g; counting only while g->r is NULL. */
static void gltf_primitive(GltfRead *g, const cgltf_primitive *p, const float *m)
{
    const cgltf_accessor *pos = NULL, *nor = NULL, *col = NULL, *tex = NULL;
    const cgltf_material *mat = p->material;
    const cgltf_texture_view *view = base_texture(mat);
    const int base = g->vertices;
    float *pf = NULL, *nf = NULL, *cf = NULL, *tf = NULL;
    float normal_m[9], det, factor[3];
    int count, triangles, i, j, k, n, colours = 0, set;

    if (p->type != cgltf_primitive_type_triangles && p->type != cgltf_primitive_type_triangle_strip &&
        p->type != cgltf_primitive_type_triangle_fan)
        return;
    if (p->has_draco_mesh_compression)
    {
        g->why = "it is compressed with Draco, which is not read";
        return;
    }
    /* the texture's coordinates: the set its view names */
    set = view ? (view->has_transform && view->transform.has_texcoord ? view->transform.texcoord : view->texcoord) : -1;
    for (i = 0; i < (int)p->attributes_count; i++)
    {
        const cgltf_attribute *a = &p->attributes[i];

        if (a->type == cgltf_attribute_type_texcoord && a->index == set && a->data->type == cgltf_type_vec2)
            tex = a->data;
        if (a->type == cgltf_attribute_type_position && a->index == 0)
            pos = a->data;
        else if (a->type == cgltf_attribute_type_normal && a->index == 0)
            nor = a->data;
        else if (a->type == cgltf_attribute_type_color && a->index == 0)
            col = a->data;
    }
    if (!pos || pos->type != cgltf_type_vec3)
        return;
    if (nor && (nor->type != cgltf_type_vec3 || nor->count != pos->count))
        nor = NULL;
    if (col && ((col->type != cgltf_type_vec3 && col->type != cgltf_type_vec4) || col->count != pos->count))
        col = NULL;
    if (tex && tex->count != pos->count)
        tex = NULL;
    /* one texture a model: the first met */
    if (view && tex && !g->image)
        g->image = view->texture->image;
    if (view && tex && view->texture->image != g->image)
    {
        if (g->r)
            g->others += triangles_of(p);
        tex = NULL;
    }
    count = (int)pos->count;
    n = p->indices ? (int)p->indices->count : count;
    triangles = p->type == cgltf_primitive_type_triangles ? n / 3 : n >= 3 ? n - 2 : 0;
    if (triangles == 0)
        return;
    if (count > ALPHAVILLE_MODEL_VERTICES - g->vertices)
    {
        g->vertices = ALPHAVILLE_MODEL_VERTICES + 1;
        return;
    }
    if (!g->r)
    {
        g->vertices += count;
        g->indices += triangles * 3;
        return;
    }

    pf = (float *)malloc(sizeof(float) * 3 * (size_t)count);
    nf = nor ? (float *)malloc(sizeof(float) * 3 * (size_t)count) : NULL;
    tf = tex ? (float *)malloc(sizeof(float) * 2 * (size_t)count) : NULL;
    if (col)
    {
        colours = (int)cgltf_num_components(col->type);
        cf = (float *)malloc(sizeof(float) * (size_t)colours * (size_t)count);
    }
    if (cgltf_accessor_unpack_floats(pos, pf, 3 * (size_t)count) != 3 * (size_t)count ||
        (nf && cgltf_accessor_unpack_floats(nor, nf, 3 * (size_t)count) != 3 * (size_t)count) ||
        (cf && cgltf_accessor_unpack_floats(col, cf, (size_t)colours * (size_t)count) !=
                   (size_t)colours * (size_t)count) ||
        (tf && cgltf_accessor_unpack_floats(tex, tf, 2 * (size_t)count) != 2 * (size_t)count))
    {
        g->why = "its vertices cannot be read";
        goto done;
    }

    /* a normal is turned by the transform's inverse transposed: its
       cofactors, by the sign of its determinant */
    {
        const float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], h = m[2], l = m[6], q = m[10];
        const float co[9] = { e * q - f * l, -(d * q - f * h), d * l - e * h,  -(b * q - c * l), a * q - c * h,
                              -(a * l - b * h), b * f - c * e,  -(a * f - c * d), a * e - b * d };

        det = a * co[0] + b * co[1] + c * co[2];
        for (i = 0; i < 9; i++)
            normal_m[i] = det < 0 ? -co[i] : co[i]; /* row r: co[r * 3 + column] */
    }
    for (k = 0; k < 3; k++)
        factor[k] = mat ? mat->pbr_metallic_roughness.base_color_factor[k] : -1.0f;

    for (i = 0; i < count; i++)
    {
        AlphavilleModelVertex *v = &g->r->v[base + i];
        const float *s = pf + i * 3;
        float at[3], nn[3] = { 0, 0, 0 }, length;

        for (k = 0; k < 3; k++)
            at[k] = m[k] * s[0] + m[4 + k] * s[1] + m[8 + k] * s[2] + m[12 + k];
        /* the format's axes into the game's: x and y the other way, z the same */
        v->at[0] = -at[0];
        v->at[1] = -at[1];
        v->at[2] = at[2];
        if (nf)
        {
            const float *t = nf + i * 3;

            for (k = 0; k < 3; k++)
                nn[k] = normal_m[k] * t[0] + normal_m[3 + k] * t[1] + normal_m[6 + k] * t[2];
        }
        length = sqrtf(dot(nn, nn));
        g->own_normal[base + i] = length > 0;
        v->normal[0] = length > 0 ? -nn[0] / length : 0;
        v->normal[1] = length > 0 ? -nn[1] / length : 0;
        v->normal[2] = length > 0 ? nn[2] / length : 0;
        for (k = 0; k < 3; k++)
        {
            const float c = cf ? cf[i * colours + k] : 1.0f;

            v->rgb[k] = !cf && !mat ? 191 : shown(c * (mat ? factor[k] : 1.0f));
        }
        v->uv[0] = v->uv[1] = 0;
        if (tf)
        {
            /* KHR_texture_transform: scaled, turned, then moved */
            float u = tf[i * 2], w = tf[i * 2 + 1];

            if (view->has_transform)
            {
                const cgltf_texture_transform *x = &view->transform;
                const float cs = cosf(x->rotation), sn = sinf(x->rotation);
                const float su = u * x->scale[0], sw = w * x->scale[1];

                u = cs * su + sn * sw + x->offset[0];
                w = -sn * su + cs * sw + x->offset[1];
            }
            if (u < 0 || u > 1 || w < 0 || w > 1)
                g->clamped++;
            v->uv[0] = u < 0 ? 0 : u > 1 ? 1 : u;
            v->uv[1] = w < 0 ? 0 : w > 1 ? 1 : w;
        }
        v->pad = 0;
    }
    for (i = 0; i < triangles; i++)
    {
        int corner[3];

        if (p->type == cgltf_primitive_type_triangles)
            for (k = 0; k < 3; k++)
                corner[k] = i * 3 + k;
        else if (p->type == cgltf_primitive_type_triangle_strip)
        {
            /* every other one the other way round, to keep the order */
            corner[0] = i + (i & 1);
            corner[1] = i + 1 - (i & 1);
            corner[2] = i + 2;
        }
        else
        {
            corner[0] = 0;
            corner[1] = i + 1;
            corner[2] = i + 2;
        }
        for (k = 0; k < 3; k++)
        {
            j = p->indices ? (int)cgltf_accessor_read_index(p->indices, (cgltf_size)corner[k]) : corner[k];
            if (j < 0 || j >= count)
            {
                g->why = "a triangle names a vertex the mesh does not have";
                goto done;
            }
            corner[k] = j;
        }
        if (corner[0] == corner[1] || corner[1] == corner[2] || corner[0] == corner[2])
            continue;
        if (det < 0)
        {
            /* a mirroring transform turns the triangles inside out */
            k = corner[1];
            corner[1] = corner[2];
            corner[2] = k;
        }
        g->r->textured[g->indices / 3] = tf != NULL;
        for (k = 0; k < 3; k++)
            g->r->t[g->indices++] = (unsigned short)(base + corner[k]);
    }
    g->vertices += count;
done:
    free(pf);
    free(nf);
    free(cf);
    free(tf);
}

static void gltf_node(GltfRead *g, const cgltf_node *node)
{
    size_t i;

    if (node->mesh)
    {
        float m[16];

        cgltf_node_transform_world(node, m);
        for (i = 0; i < node->mesh->primitives_count; i++)
            gltf_primitive(g, &node->mesh->primitives[i], m);
    }
    for (i = 0; i < node->children_count; i++)
        gltf_node(g, node->children[i]);
}

/* Every triangle of the file's scene into g (see above). */
static void gltf_scene(GltfRead *g, const cgltf_data *d)
{
    static const float identity[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    const cgltf_scene *scene = d->scene ? d->scene : d->scenes_count ? &d->scenes[0] : NULL;
    size_t i, j;

    g->vertices = g->indices = 0;
    if (scene)
        for (i = 0; i < scene->nodes_count; i++)
            gltf_node(g, scene->nodes[i]);
    else if (d->nodes_count)
    {
        for (i = 0; i < d->nodes_count; i++)
            if (!d->nodes[i].parent)
                gltf_node(g, &d->nodes[i]);
    }
    else
        for (i = 0; i < d->meshes_count; i++)
            for (j = 0; j < d->meshes[i].primitives_count; j++)
                gltf_primitive(g, &d->meshes[i].primitives[j], identity);
}

static const AlphavilleModelVertex *sorting; /* the vertices by_position orders */

static int by_position(const void *a, const void *b)
{
    const float *p = sorting[*(const int *)a].at, *q = sorting[*(const int *)b].at;
    int k;

    for (k = 0; k < 3; k++)
        if (p[k] != q[k])
            return p[k] < q[k] ? -1 : 1;
    return *(const int *)a - *(const int *)b;
}

/* Smooth normals for the vertices the file gave none: the sum of the
   faces about each place (the vertices at one place counted as one), each
   as large as its face. */
static void gltf_normals(GltfRead *g)
{
    Read *r = g->r;
    const int nv = r->model.vertex_count;
    int *order = (int *)malloc(sizeof(int) * (size_t)nv), *place = (int *)malloc(sizeof(int) * (size_t)nv);
    float (*sum)[3] = (float (*)[3])calloc((size_t)nv, sizeof(*sum));
    int i, j, k;

    for (i = 0; i < nv; i++)
        order[i] = i;
    sorting = r->v;
    qsort(order, (size_t)nv, sizeof(int), by_position);
    for (i = 0; i < nv; i++)
        place[order[i]] = i > 0 && memcmp(r->v[order[i]].at, r->v[order[i - 1]].at, sizeof(float) * 3) == 0
                              ? place[order[i - 1]]
                              : order[i];
    for (i = 0; i < r->model.triangle_count * 3; i += 3)
    {
        const float *a = r->v[r->t[i]].at, *b = r->v[r->t[i + 1]].at, *c = r->v[r->t[i + 2]].at;
        const float ab[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
        const float ac[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
        float n[3];

        /* (the format's axes are only turned into the game's: the corners
           still run anti-clockwise seen from outside, as the file has them) */
        cross(ab, ac, n);
        for (j = 0; j < 3; j++)
            for (k = 0; k < 3; k++)
                sum[place[r->t[i + j]]][k] += n[k];
    }
    for (i = 0; i < nv; i++)
    {
        const float *n = sum[place[i]];
        const float length = sqrtf(dot(n, n));

        if (g->own_normal[i])
            continue;
        for (k = 0; k < 3; k++)
            r->v[i].normal[k] = length > 0 ? n[k] / length : k == 1 ? -1.0f : 0.0f;
    }
    free(order);
    free(place);
    free(sum);
}

/* The file's picture made the model's texture: ALPHAVILLE_MODEL_TEXTURE
   texels a side, each the mean of the picture's pixels it covers where
   the picture is larger, the pixel it falls on where it is smaller (so
   that a small picture's texels stay squares); opaque. */
static unsigned char *texture_from(const unsigned char *rgba, int w, int h)
{
    const int side = ALPHAVILLE_MODEL_TEXTURE;
    unsigned char *t = (unsigned char *)malloc((size_t)side * side * 4);
    int x, y, k;

    for (y = 0; y < side; y++)
    {
        const int y0 = h >= side ? (int)((long)y * h / side) : (int)(((long)y * 2 + 1) * h / (side * 2));
        const int y1 = h >= side ? (int)((long)(y + 1) * h / side) : y0 + 1;

        for (x = 0; x < side; x++)
        {
            const int x0 = w >= side ? (int)((long)x * w / side) : (int)(((long)x * 2 + 1) * w / (side * 2));
            const int x1 = w >= side ? (int)((long)(x + 1) * w / side) : x0 + 1;
            const unsigned long count = (unsigned long)((x1 - x0) * (y1 - y0));
            unsigned long sum[3] = { 0, 0, 0 };
            int i, j;

            for (j = y0; j < y1; j++)
                for (i = x0; i < x1; i++)
                    for (k = 0; k < 3; k++)
                        sum[k] += rgba[((size_t)j * w + i) * 4 + k];
            for (k = 0; k < 3; k++)
                t[((size_t)y * side + x) * 4 + k] = (unsigned char)((sum[k] + count / 2) / count);
            t[((size_t)y * side + x) * 4 + 3] = 255;
        }
    }
    return t;
}

/* The bytes of a glTF image: within the file (a buffer view, or a data
   URI's base64) or a file beside it. *owned: the caller frees them. NULL,
   and why, when they cannot be had. */
static const unsigned char *gltf_image_bytes(const cgltf_image *im, const char *path, size_t *size, int *owned,
                                             const char **why)
{
    *owned = 0;
    if (im->buffer_view)
    {
        const unsigned char *d = cgltf_buffer_view_data(im->buffer_view);

        *size = im->buffer_view->size;
        if (!d)
            *why = "its texture's data cannot be read";
        return d;
    }
    if (!im->uri)
    {
        *why = "its texture has no picture";
        return NULL;
    }
    if (strncmp(im->uri, "data:", 5) == 0)
    {
        const char *comma = strchr(im->uri, ',');
        cgltf_options options;
        void *out = NULL;
        size_t n;

        if (!comma || comma - im->uri < 7 || strncmp(comma - 7, ";base64", 7) != 0)
        {
            *why = "its texture's data URI is not base64";
            return NULL;
        }
        n = strlen(comma + 1);
        *size = n / 4 * 3 - (n >= 1 && comma[n] == '=') - (n >= 2 && comma[n - 1] == '=');
        memset(&options, 0, sizeof options);
        if (n % 4 != 0 || cgltf_load_buffer_base64(&options, *size, comma + 1, &out) != cgltf_result_success)
        {
            *why = "its texture's data URI is broken";
            return NULL;
        }
        *owned = 1;
        return (const unsigned char *)out;
    }
    if (strstr(im->uri, "://") || !path)
    {
        *why = "its texture's picture is not a file beside it";
        return NULL;
    }
    {
        /* the file named, from the folder of the model's */
        const char *slash = strrchr(path, '/'), *back = strrchr(path, '\\');
        const char *last = back && (!slash || back > slash) ? back : slash;
        const size_t folder = last ? (size_t)(last - path) + 1 : 0;
        char *name = (char *)malloc(folder + strlen(im->uri) + 1);
        unsigned char *bytes = NULL;
        FILE *f;
        long length;

        memcpy(name, path, folder);
        strcpy(name + folder, im->uri);
        cgltf_decode_uri(name + folder);
        f = fopen(name, "rb");
        free(name);
        if (!f)
        {
            *why = "its texture's picture is not there";
            return NULL;
        }
        if (fseek(f, 0, SEEK_END) == 0 && (length = ftell(f)) > 0 && length < (64L << 20) &&
            fseek(f, 0, SEEK_SET) == 0 && (bytes = (unsigned char *)malloc((size_t)length)) != NULL &&
            fread(bytes, 1, (size_t)length, f) == (size_t)length)
        {
            *size = (size_t)length;
            *owned = 1;
        }
        else
        {
            free(bytes);
            bytes = NULL;
            *why = "its texture's picture cannot be read";
        }
        fclose(f);
        return bytes;
    }
}

/* The model's texture from the image the reader chose; without it, why in
   the model's note and no triangle textured. */
static void gltf_texture(GltfRead *g, const char *path)
{
    Read *r = g->r;
    const char *why = NULL;
    char error[96] = "";
    size_t size = 0;
    int owned = 0, w = 0, h = 0, i;
    const unsigned char *bytes = gltf_image_bytes(g->image, path, &size, &owned, &why);
    unsigned char *rgba = NULL;

    if (bytes)
    {
        if (size >= 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF)
            why = "its texture is a JPEG, which is not read (PNG is)";
        else if ((rgba = alphaville_png_read(bytes, size, &w, &h, error, sizeof error)) == NULL)
            why = "";
    }
    if (owned)
        free((void *)bytes);
    if (rgba)
    {
        r->texture = texture_from(rgba, w, h);
        free(rgba);
        r->model.texture = r->texture;
        r->model.texture_width = w;
        r->model.texture_height = h;
        if (g->others)
            snprintf(r->model.note, sizeof r->model.note,
                     "%d triangles with another texture are drawn without it (one texture a model)", g->others);
        else if (g->clamped)
            snprintf(r->model.note, sizeof r->model.note,
                     "%d places in its texture past 0 to 1 are drawn at its edge (a texture is not repeated)",
                     g->clamped);
        return;
    }
    if (why && *why)
        snprintf(r->model.note, sizeof r->model.note, "%s", why);
    else
        snprintf(r->model.note, sizeof r->model.note, "its texture: %s", error);
    for (i = 0; i < r->model.triangle_count; i++)
        r->textured[i] = 0;
}

AlphavilleModel *alphaville_model_read_gltf(const void *data, size_t size, const char *path, char *error,
                                            int error_size)
{
    cgltf_options options;
    cgltf_data *d = NULL;
    cgltf_result result;
    GltfRead g;
    size_t i;

    memset(&options, 0, sizeof options);
    memset(&g, 0, sizeof g);
    result = cgltf_parse(&options, data, size, &d);
    if (result != cgltf_result_success)
    {
        fail(error, error_size,
             result == cgltf_result_legacy_gltf ? "it is glTF 1, not 2"
             : result == cgltf_result_invalid_json || result == cgltf_result_data_too_short
                 ? "it is not glTF (its text or its head is broken)"
                 : "it is not glTF 2.0 as cgltf reads it");
        return NULL;
    }
    result = cgltf_load_buffers(&options, d, path);
    if (result != cgltf_result_success)
    {
        fail(error, error_size, result == cgltf_result_file_not_found ? "a file of its data (.bin) is not there"
                                                                       : "its data (its buffers) cannot be read");
        goto done;
    }
    if (cgltf_validate(d) != cgltf_result_success)
    {
        fail(error, error_size, "its accessors or meshes do not fit its data (cgltf_validate)");
        goto done;
    }
    for (i = 0; i < d->buffer_views_count; i++)
        if (d->buffer_views[i].has_meshopt_compression)
        {
            fail(error, error_size, "it is compressed with meshopt, which is not read");
            goto done;
        }

    /* counted, then made */
    gltf_scene(&g, d);
    if (g.why)
    {
        fail(error, error_size, g.why);
        goto done;
    }
    if (g.vertices > ALPHAVILLE_MODEL_VERTICES)
    {
        fail(error, error_size, "more vertices than a model may have (32768)");
        goto done;
    }
    if (g.indices == 0)
    {
        fail(error, error_size, "no triangles in its scene");
        goto done;
    }
    g.r = (Read *)calloc(1, sizeof(*g.r));
    g.r->v = (AlphavilleModelVertex *)malloc(sizeof(*g.r->v) * (size_t)g.vertices);
    g.r->t = (unsigned short *)malloc(sizeof(*g.r->t) * (size_t)g.indices);
    g.r->textured = (unsigned char *)calloc((size_t)g.indices / 3, 1);
    g.own_normal = (unsigned char *)malloc((size_t)g.vertices);
    gltf_scene(&g, d);
    if (g.why)
    {
        fail(error, error_size, g.why);
        alphaville_model_free(&g.r->model);
        g.r = NULL;
        goto done;
    }
    if (g.indices / 3 > ALPHAVILLE_MODEL_TRIANGLES)
    {
        fail(error, error_size, "more triangles than a model may have (21845)");
        alphaville_model_free(&g.r->model);
        g.r = NULL;
        goto done;
    }
    if (g.indices == 0)
    {
        fail(error, error_size, "no triangles in its scene");
        alphaville_model_free(&g.r->model);
        g.r = NULL;
        goto done;
    }
    g.r->model.vertices = g.r->v;
    g.r->model.vertex_count = g.vertices;
    g.r->model.triangles = g.r->t;
    g.r->model.triangle_count = g.indices / 3;
    g.r->model.textured = g.r->textured;
    gltf_normals(&g);
    if (g.image)
        gltf_texture(&g, path);
    if (!model_finish(g.r, error, error_size))
        g.r = NULL;
done:
    free(g.own_normal);
    cgltf_free(d);
    return g.r ? &g.r->model : NULL;
}

void alphaville_model_free(AlphavilleModel *m)
{
    Read *r = (Read *)m; /* the model is its first member */

    if (!r)
        return;
    free(r->v);
    free(r->t);
    free(r->texture);
    free(r->textured);
    free(r);
}

/* --- The player's files */

static AlphavilleModel *loaded[ALPHAVILLE_MODEL_AIRCRAFT];
static int tried[ALPHAVILLE_MODEL_AIRCRAFT];

/* The kinds of file, in the order they are looked for. */
static const char *const kinds[] = { "gltf", "glb", "obj" };

const AlphavilleModel *alphaville_model(int aircraft)
{
    char name[32], error[128] = "";
    char *path = NULL, *text = NULL;
    FILE *f = NULL;
    long size;
    int kind;

    if (aircraft < 0 || aircraft >= ALPHAVILLE_MODEL_AIRCRAFT)
        return NULL;
    if (tried[aircraft])
        return loaded[aircraft];
    tried[aircraft] = 1;
    for (kind = 0; kind < 3 && !f; kind++)
    {
        snprintf(name, sizeof name, "models/%d.%s", aircraft, kinds[kind]);
        free(path);
        path = alphaville_prefs_path(name);
        if (!path)
            return NULL;
        f = fopen(path, "rb");
    }
    kind--;
    if (!f)
    {
        free(path);
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 0 && size < (64L << 20) && fseek(f, 0, SEEK_SET) == 0 &&
        (text = (char *)malloc((size_t)size + 1)) != NULL && fread(text, 1, (size_t)size, f) == (size_t)size)
    {
        text[size] = 0;
        loaded[aircraft] = kind == 2 ? alphaville_model_read(text, error, sizeof error)
                                     : alphaville_model_read_gltf(text, (size_t)size, path, error, sizeof error);
    }
    else
        snprintf(error, sizeof error, "it cannot be read");
    fclose(f);
    free(text);
    free(path);
    if (loaded[aircraft])
    {
        const AlphavilleModel *m = loaded[aircraft];
        int textured = 0, i;

        loaded[aircraft]->aircraft = aircraft;
        for (i = 0; m->texture && i < m->triangle_count; i++)
            textured += m->textured[i];
        if (m->texture)
            printf("alphaville: models: %s: aircraft %d from the player's file, %d vertices, %d triangles, %d of "
                   "them textured by a picture of %dx%d\n",
                   name, aircraft, m->vertex_count, m->triangle_count, textured, m->texture_width, m->texture_height);
        else
            printf("alphaville: models: %s: aircraft %d from the player's file, %d vertices, %d triangles\n", name,
                   aircraft, m->vertex_count, m->triangle_count);
        if (m->note[0])
            alphaville_error("models: %s: %s", name, m->note);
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

void alphaville_model_colours(const AlphavilleModel *m, const AlphavilleModelLight *light, float gain,
                              unsigned char (*rgb)[3])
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
            const float x = v->rgb[c] * (shade[c] < 0 ? 0 : shade[c]) * gain;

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
