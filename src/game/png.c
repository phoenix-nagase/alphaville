/* A PNG picture's pixels (png.h): the chunks read here, the image data
   inflated by miniz (bundled with libchdr), the rows' filters undone and
   every colour type made RGBA. Checksums are not checked: a broken file
   shows as broken data or a picture the wrong size. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "miniz.h"
#include "png.h"

static unsigned long be32(const unsigned char *p)
{
    return (unsigned long)p[0] << 24 | (unsigned long)p[1] << 16 | (unsigned long)p[2] << 8 | p[3];
}

static unsigned char *refuse(char *error, int size, const char *why)
{
    if (error && size > 0)
        snprintf(error, (size_t)size, "%s", why);
    return NULL;
}

static int paeth(int a, int b, int c)
{
    const int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);

    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

unsigned char *alphaville_png_read(const unsigned char *data, size_t size, int *width, int *height, char *error,
                                   int error_size)
{
    static const unsigned char signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    unsigned char palette[256][4], *idat = NULL, *raw = NULL, *rgba = NULL;
    size_t at = 8, idat_size = 0, raw_size = 0, stride, need;
    unsigned long w = 0, h = 0;
    int depth = 0, type = -1, interlace = 0, channels, bpp, i, x, y, k;
    int trns = 0, key[3] = { -1, -1, -1 }, colours = 0;

    if (size < 8 || memcmp(data, signature, 8) != 0)
        return refuse(error, error_size, "it is not a PNG");
    for (i = 0; i < 256; i++)
    {
        palette[i][0] = palette[i][1] = palette[i][2] = 0;
        palette[i][3] = 255;
    }
    while (at + 12 <= size)
    {
        const unsigned long length = be32(data + at);
        const unsigned char *kind = data + at + 4, *body = data + at + 8;

        if (length > size - at - 12)
            break;
        if (memcmp(kind, "IHDR", 4) == 0 && length >= 13)
        {
            w = be32(body);
            h = be32(body + 4);
            depth = body[8];
            type = body[9];
            interlace = body[12];
        }
        else if (memcmp(kind, "PLTE", 4) == 0)
        {
            colours = (int)(length / 3 > 256 ? 256 : length / 3);
            for (i = 0; i < colours; i++)
                memcpy(palette[i], body + i * 3, 3);
        }
        else if (memcmp(kind, "tRNS", 4) == 0)
        {
            trns = 1;
            if (type == 3)
                for (i = 0; i < (int)length && i < 256; i++)
                    palette[i][3] = body[i];
            else if (type == 0 && length >= 2)
                key[0] = (int)(body[0] << 8 | body[1]);
            else if (type == 2 && length >= 6)
                for (k = 0; k < 3; k++)
                    key[k] = (int)(body[k * 2] << 8 | body[k * 2 + 1]);
        }
        else if (memcmp(kind, "IDAT", 4) == 0)
        {
            unsigned char *more = (unsigned char *)realloc(idat, idat_size + length);

            if (!more)
            {
                free(idat);
                return refuse(error, error_size, "it is too large");
            }
            idat = more;
            memcpy(idat + idat_size, body, length);
            idat_size += length;
        }
        else if (memcmp(kind, "IEND", 4) == 0)
            break;
        at += 12 + length;
    }

    channels = type == 0 ? 1 : type == 2 ? 3 : type == 3 ? 1 : type == 4 ? 2 : type == 6 ? 4 : 0;
    if (channels == 0 || w == 0 || h == 0 ||
        !(depth == 8 || depth == 16 || ((type == 0 || type == 3) && (depth == 1 || depth == 2 || depth == 4))) ||
        (type == 3 && depth == 16))
    {
        free(idat);
        return refuse(error, error_size, "its head (IHDR) is broken");
    }
    if (w > ALPHAVILLE_PNG_SIDE || h > ALPHAVILLE_PNG_SIDE)
    {
        free(idat);
        return refuse(error, error_size, "it is larger than 8192 pixels a side");
    }
    if (interlace)
    {
        free(idat);
        return refuse(error, error_size, "it is interlaced, which is not read");
    }
    if (!idat)
        return refuse(error, error_size, "it has no picture (IDAT)");
    raw = (unsigned char *)tinfl_decompress_mem_to_heap(idat, idat_size, &raw_size, TINFL_FLAG_PARSE_ZLIB_HEADER);
    free(idat);
    stride = ((size_t)w * (size_t)channels * (size_t)depth + 7) / 8;
    need = (size_t)h * (stride + 1);
    if (!raw || raw_size < need)
    {
        free(raw);
        return refuse(error, error_size, "its picture (IDAT) is broken");
    }

    /* the filters undone, row by row, over the bytes of whole pixels */
    bpp = channels * depth / 8 < 1 ? 1 : channels * depth / 8;
    for (y = 0; y < (int)h; y++)
    {
        unsigned char *row = raw + (size_t)y * (stride + 1), *line = row + 1;
        const unsigned char *up = y > 0 ? raw + (size_t)(y - 1) * (stride + 1) + 1 : NULL;
        const int filter = row[0];

        for (i = 0; i < (int)stride; i++)
        {
            const int a = i >= bpp ? line[i - bpp] : 0, b = up ? up[i] : 0, c = up && i >= bpp ? up[i - bpp] : 0;

            switch (filter)
            {
            case 1: line[i] = (unsigned char)(line[i] + a); break;
            case 2: line[i] = (unsigned char)(line[i] + b); break;
            case 3: line[i] = (unsigned char)(line[i] + ((a + b) >> 1)); break;
            case 4: line[i] = (unsigned char)(line[i] + paeth(a, b, c)); break;
            default: break;
            }
        }
    }

    rgba = (unsigned char *)malloc((size_t)w * (size_t)h * 4);
    if (!rgba)
    {
        free(raw);
        return refuse(error, error_size, "it is too large");
    }
    for (y = 0; y < (int)h; y++)
    {
        const unsigned char *line = raw + (size_t)y * (stride + 1) + 1;

        for (x = 0; x < (int)w; x++)
        {
            unsigned char *out = rgba + ((size_t)y * w + (size_t)x) * 4;
            int s[4]; /* the samples, at the file's depth */

            for (k = 0; k < channels; k++)
            {
                if (depth == 16)
                    s[k] = line[(x * channels + k) * 2] << 8 | line[(x * channels + k) * 2 + 1];
                else if (depth == 8)
                    s[k] = line[x * channels + k];
                else
                {
                    const int bit = x * depth; /* one channel */

                    s[k] = (line[bit >> 3] >> (8 - depth - (bit & 7))) & ((1 << depth) - 1);
                }
            }
            if (type == 3)
            {
                memcpy(out, palette[s[0]], 4);
                continue;
            }
            /* to 8 bits */
            for (k = 0; k < channels; k++)
            {
                const int v = depth == 16 ? s[k] >> 8 : depth == 8 ? s[k] : s[k] * 255 / ((1 << depth) - 1);

                out[k < 1 || type == 2 || type == 6 ? k : 3] = (unsigned char)v;
            }
            if (type == 0 || type == 4)
                out[1] = out[2] = out[0];
            if (type == 0 || type == 2)
            {
                out[3] = 255;
                if (trns && s[0] == key[0] && (type == 0 || (s[1] == key[1] && s[2] == key[2])))
                    out[3] = 0;
            }
        }
    }
    free(raw);
    *width = (int)w;
    *height = (int)h;
    return rgba;
}
