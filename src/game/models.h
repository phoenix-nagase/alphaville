/* Replacement aircraft models (docs/models.md): a model the player
   supplies for one of the game's aircraft, a file models/N.gltf, N.glb or
   N.obj in the player's folder (N the game's number of the aircraft, 0 the
   A-4), read
   when the aircraft is first drawn and drawn in place of the game's model
   of the player's aircraft (src/game/replace/dat00/flt_main_models.inc).
   Nothing is shipped: without a file the game's model is drawn. */
#ifndef ALPHAVILLE_MODELS_H
#define ALPHAVILLE_MODELS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A model read, in the game's axes: x to the right, y down, z forward (an
   OBJ's are x right, y up, z to the tail: both turned over; a glTF's x to
   the left, y up, z forward), in the file's units. */
typedef struct
{
    float at[3];     /* the place */
    float normal[3]; /* outward, of length 1 */
    unsigned char rgb[3], pad;
} AlphavilleModelVertex;

typedef struct
{
    int aircraft;
    const AlphavilleModelVertex *vertices;
    int vertex_count;
    /* three vertices' numbers a triangle, in the order of the game's
       faces: seen from outside, the corners run clockwise on the screen */
    const unsigned short *triangles;
    int triangle_count;
    float low[3], high[3]; /* the box of its vertices */
} AlphavilleModel;

/* The most a file's model may have (a larger one is refused, and said). */
#define ALPHAVILLE_MODEL_VERTICES 32768
#define ALPHAVILLE_MODEL_TRIANGLES 21845
#define ALPHAVILLE_MODEL_AIRCRAFT 24

/* The player's model for the aircraft of the game's number, read the
   first time it is asked for, from the first of models/N.gltf, N.glb and
   N.obj that is there; NULL without a file, or with one that cannot be
   read (the log says why, once). */
const AlphavilleModel *alphaville_model(int aircraft);

/* Reads a model from the text of a Wavefront OBJ file (docs/models.md says
   what of the format is read); NULL, and why in error, when it has none.
   The caller frees it with alphaville_model_free. */
AlphavilleModel *alphaville_model_read(const char *text, char *error, int error_size);
void alphaville_model_free(AlphavilleModel *m);

/* Reads a model from a glTF 2.0 file's bytes, a .gltf (its text) or a .glb
   (docs/models.md says what of the format is read); path is the file's, for
   the files of data a .gltf names beside it (NULL: only data within the
   file). NULL, and why in error, when it has none. Freed with
   alphaville_model_free. */
AlphavilleModel *alphaville_model_read_gltf(const void *data, size_t size, const char *path, char *error,
                                            int error_size);

/* The model put in the place of one of the game's, whose vertices' box is
   low to high in the game model's own units: what a place of the model is
   multiplied by, and what is added, to be in the game model's units. One
   scale for the three axes, the game model's length over the model's, so
   the model keeps its proportions; the middles of the two boxes
   together. */
void alphaville_model_fit(const AlphavilleModel *m, const float low[3], const float high[3], float *scale,
                          float add[3]);

/* The light on the model, in its own axes, as the game's coprocessor
   lights a normal: the three lights' directions a row each (times the
   normal, no less than 0), the colour each adds a column, and the colour
   without any, where 0.5 leaves a vertex's colour as it is. NULL to
   alphaville_model_colours: a fixed light from above and a little ahead,
   for where the game's models carry fixed shades. */
typedef struct
{
    float light[3][3], colour[3][3], back[3];
} AlphavilleModelLight;

/* Each vertex's colour by the light: rgb[vertex_count][3]. */
void alphaville_model_colours(const AlphavilleModel *m, const AlphavilleModelLight *light, unsigned char (*rgb)[3]);

/* The triangles that face the camera, the farthest first: at is each
   vertex's place in the camera's space (x right, y down, z forward, the
   camera at 0), order takes the triangles' numbers. Returns how many. */
int alphaville_model_facing(const AlphavilleModel *m, const float (*at)[3], unsigned short *order);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_MODELS_H */
