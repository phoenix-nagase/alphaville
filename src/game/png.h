/* A PNG picture's pixels (src/game/png.c), for the textures of the
   player's own models (docs/models.md). */
#ifndef ALPHAVILLE_PNG_H
#define ALPHAVILLE_PNG_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The largest picture read, a side. */
#define ALPHAVILLE_PNG_SIDE 8192

/* Decodes the bytes of a PNG file: its pixels, four bytes each (red,
   green, blue, alpha), its rows from the top, in a block the caller frees
   with free(); its size in width and height. Every colour type and depth
   of the format is read, with its transparency (tRNS); not an interlaced
   picture. NULL, and why in error, when it cannot be read. */
unsigned char *alphaville_png_read(const unsigned char *data, size_t size, int *width, int *height, char *error,
                                   int error_size);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_PNG_H */
