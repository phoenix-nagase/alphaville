/* The port's own glyphs (glyphs.h).

   Each is drawn on a grid 4 units wide (some narrower) and 6 high for a
   capital, y down: lines from point to point ("x,y x,y ..."), several of
   them apart by ";". A point alone is a dot. The style is the plainest
   that reads at six pixels: straight strokes, corners cut at 45 degrees
   by one unit, one pen for all. Designed for Alphaville (MIT, as the rest
   of it); not traced or measured from any font. */
#include <stdlib.h>
#include <string.h>

#include "glyphs.h"

typedef struct
{
    char c;
    unsigned char width;
    const char *lines;
} Glyph;

static const Glyph glyphs[] = {
    { ' ', 2, "" },
    /* digits */
    { '0', 4, "1,0 3,0 4,1 4,5 3,6 1,6 0,5 0,1 1,0" },
    { '1', 4, "1,1 2,0 2,6; 1,6 3,6" },
    { '2', 4, "0,1 1,0 3,0 4,1 4,2 0,6 4,6" },
    { '3', 4, "0,1 1,0 3,0 4,1 4,2 3,3 4,4 4,5 3,6 1,6 0,5; 2,3 3,3" },
    { '4', 4, "3,6 3,0 0,4 4,4" },
    { '5', 4, "4,0 0,0 0,3 3,3 4,4 4,5 3,6 1,6 0,5" },
    { '6', 4, "4,1 3,0 1,0 0,1 0,5 1,6 3,6 4,5 4,4 3,3 0,3" },
    { '7', 4, "0,0 4,0 4,1 1,6" },
    { '8', 4, "1,0 3,0 4,1 4,2 3,3 1,3 0,2 0,1 1,0; 1,3 0,4 0,5 1,6 3,6 4,5 4,4 3,3" },
    { '9', 4, "0,5 1,6 3,6 4,5 4,1 3,0 1,0 0,1 0,2 1,3 4,3" },
    /* capitals */
    { 'A', 4, "0,6 0,2 2,0 4,2 4,6; 0,4 4,4" },
    { 'B', 4, "0,0 3,0 4,1 4,2 3,3 4,4 4,5 3,6 0,6 0,0; 0,3 3,3" },
    { 'C', 4, "4,1 3,0 1,0 0,1 0,5 1,6 3,6 4,5" },
    { 'D', 4, "0,0 3,0 4,1 4,5 3,6 0,6 0,0" },
    { 'E', 4, "4,0 0,0 0,6 4,6; 0,3 3,3" },
    { 'F', 4, "4,0 0,0 0,6; 0,3 3,3" },
    { 'G', 4, "4,1 3,0 1,0 0,1 0,5 1,6 3,6 4,5 4,3 2,3" },
    { 'H', 4, "0,0 0,6; 4,0 4,6; 0,3 4,3" },
    { 'I', 2, "1,0 1,6; 0,0 2,0; 0,6 2,6" },
    { 'J', 4, "4,0 4,5 3,6 1,6 0,5 0,4" },
    { 'K', 4, "0,0 0,6; 4,0 1,3 4,6; 0,3 1,3" },
    { 'L', 4, "0,0 0,6 4,6" },
    { 'M', 4, "0,6 0,0 2,3 4,0 4,6" },
    { 'N', 4, "0,6 0,0 4,6 4,0" },
    { 'O', 4, "1,0 3,0 4,1 4,5 3,6 1,6 0,5 0,1 1,0" },
    { 'P', 4, "0,6 0,0 3,0 4,1 4,2 3,3 0,3" },
    { 'Q', 4, "1,0 3,0 4,1 4,5 3,6 1,6 0,5 0,1 1,0; 2.5,4.5 4,6" },
    { 'R', 4, "0,6 0,0 3,0 4,1 4,2 3,3 0,3; 2,3 4,6" },
    { 'S', 4, "4,1 3,0 1,0 0,1 0,2 1,3 3,3 4,4 4,5 3,6 1,6 0,5" },
    { 'T', 4, "0,0 4,0; 2,0 2,6" },
    { 'U', 4, "0,0 0,5 1,6 3,6 4,5 4,0" },
    { 'V', 4, "0,0 2,6 4,0" },
    { 'W', 4, "0,0 1,6 2,3 3,6 4,0" },
    { 'X', 4, "0,0 4,6; 4,0 0,6" },
    { 'Y', 4, "0,0 2,3 4,0; 2,3 2,6" },
    { 'Z', 4, "0,0 4,0 0,6 4,6" },
    /* small letters */
    { 'a', 4, "0.5,2 3,2 4,3 4,6 1,6 0,5 1,4 4,4" },
    { 'b', 4, "0,0 0,6 3,6 4,5 4,3 3,2 0,2" },
    { 'c', 4, "4,2 1,2 0,3 0,5 1,6 4,6" },
    { 'd', 4, "4,0 4,6 1,6 0,5 0,3 1,2 4,2" },
    { 'e', 4, "0,4 4,4 4,3 3,2 1,2 0,3 0,5 1,6 4,6" },
    { 'f', 3, "3,0 2,0 1,1 1,6; 0,2 3,2" },
    { 'g', 4, "4,6 1,6 0,5 0,3 1,2 4,2 4,7 3,8 0.5,8" },
    { 'h', 4, "0,0 0,6; 0,3 1,2 3,2 4,3 4,6" },
    { 'i', 0, "0,2 0,6; 0,0" },
    { 'j', 2, "2,2 2,7 1,8 0,8; 2,0" },
    { 'k', 3, "0,0 0,6; 3,2 0.5,4 3,6" },
    { 'l', 1, "0,0 0,5 1,6" },
    { 'm', 4, "0,6 0,2; 0,3 1,2 2,3 2,6; 2,3 3,2 4,3 4,6" },
    { 'n', 4, "0,6 0,2; 0,3 1,2 3,2 4,3 4,6" },
    { 'o', 4, "1,2 3,2 4,3 4,5 3,6 1,6 0,5 0,3 1,2" },
    { 'p', 4, "0,8 0,2 3,2 4,3 4,5 3,6 0,6" },
    { 'q', 4, "4,8 4,2 1,2 0,3 0,5 1,6 4,6" },
    { 'r', 3, "0,6 0,2; 0,3 1,2 3,2" },
    { 's', 4, "4,2 1,2 0,3 1,4 3,4 4,5 3,6 0,6" },
    { 't', 3, "1,0 1,5 2,6 3,6; 0,2 3,2" },
    { 'u', 4, "0,2 0,5 1,6 3,6 4,5; 4,2 4,6" },
    { 'v', 4, "0,2 2,6 4,2" },
    { 'w', 4, "0,2 1,6 2,3.5 3,6 4,2" },
    { 'x', 4, "0,2 4,6; 4,2 0,6" },
    { 'y', 4, "0,2 0,5 1,6 4,6; 4,2 4,7 3,8 0.5,8" },
    { 'z', 4, "0,2 4,2 0,6 4,6" },
    /* marks */
    { '.', 0, "0,6" },
    { ',', 1, "1,5.5 0,7" },
    { ':', 0, "0,2; 0,5" },
    { ';', 1, "1,2; 1,5.5 0,7" },
    { '!', 0, "0,0 0,4; 0,6" },
    { '?', 4, "0,1 1,0 3,0 4,1 4,2 2,3.5 2,4; 2,6" },
    { '\'', 0, "0,0 0,1.5" },
    { '"', 2, "0,0 0,1.5; 2,0 2,1.5" },
    { '-', 3, "0,3 3,3" },
    { '+', 4, "0,3 4,3; 2,1 2,5" },
    { '=', 4, "0,2 4,2; 0,4 4,4" },
    { '/', 4, "4,0 0,6" },
    { '\\', 4, "0,0 4,6" },
    { '%', 4, "4,0 0,6; 0,0 1,0 1,1 0,1 0,0; 3,5 4,5 4,6 3,6 3,5" },
    { '(', 2, "2,0 1,1 1,5 2,6" },
    { ')', 2, "0,0 1,1 1,5 0,6" },
    { '[', 2, "2,0 0,0 0,6 2,6" },
    { ']', 2, "0,0 2,0 2,6 0,6" },
    { '<', 3, "3,1 0,3 3,5" },
    { '>', 3, "0,1 3,3 0,5" },
    { '*', 4, "0,3 4,3; 1,1 3,5; 3,1 1,5" },
    { '#', 4, "1,0 1,6; 3,0 3,6; 0,2 4,2; 0,4 4,4" },
    { '&', 4, "4,6 1,2 1,1 2,0 3,1 0,4 0,5 1,6 2,6 4,4" },
    { '_', 4, "0,6 4,6" },
    { '@', 4, "3,4 2,4 2,2 3,2 3,4 4,4 4,1 3,0 1,0 0,1 0,5 1,6 3,6" },
    { '$', 4, "4,1 1,1 0,2 1,3 3,3 4,4 3,5 0,5; 2,0 2,6" },
    { '^', 4, "0,2 2,0 4,2" },
    { '~', 4, "0,3 1,2 3,4 4,3" },
};

#define GLYPHS ((int)(sizeof(glyphs) / sizeof(glyphs[0])))
#define GLYPH_STROKES 24

/* Each glyph's strokes on its grid, read from its lines once. */
typedef struct
{
    int count;
    float line[GLYPH_STROKES][4];
} GlyphStrokes;

static GlyphStrokes glyph_strokes[GLYPHS];
static signed char glyph_of[128];
static int glyphs_read;

static void glyphs_init(void)
{
    int i;

    if (glyphs_read)
        return;
    glyphs_read = 1;
    memset(glyph_of, -1, sizeof(glyph_of));
    for (i = 0; i < GLYPHS; i++)
    {
        const char *p = glyphs[i].lines;
        GlyphStrokes *g = &glyph_strokes[i];
        float px = 0.0f, py = 0.0f;
        int points = 0; /* of the line being read */

        glyph_of[(unsigned char)glyphs[i].c] = (signed char)i;
        while (*p)
        {
            char *end;
            float x, y;

            while (*p == ' ')
                p++;
            if (*p == ';' || !*p)
            {
                /* a point alone: a dot */
                if (points == 1 && g->count < GLYPH_STROKES)
                {
                    float *l = g->line[g->count++];

                    l[0] = l[2] = px;
                    l[1] = l[3] = py;
                }
                points = 0;
                if (*p)
                    p++;
                continue;
            }
            x = strtof(p, &end);
            p = end + 1; /* the comma */
            y = strtof(p, &end);
            p = end;
            if (points > 0 && g->count < GLYPH_STROKES)
            {
                float *l = g->line[g->count++];

                l[0] = px;
                l[1] = py;
                l[2] = x;
                l[3] = y;
            }
            px = x;
            py = y;
            points++;
        }
        if (points == 1 && g->count < GLYPH_STROKES)
        {
            float *l = g->line[g->count++];

            l[0] = l[2] = px;
            l[1] = l[3] = py;
        }
    }
}

static int glyph_index(int c)
{
    glyphs_init();
    return c >= 0 && c < 128 ? glyph_of[c] : -1;
}

int alphaville_glyph_has(int c)
{
    return glyph_index(c) >= 0;
}

float alphaville_glyph_width(int c)
{
    int i = glyph_index(c);

    return i < 0 ? 0.0f : (float)glyphs[i].width;
}

/* The text's glyphs: the grid units they take across in all, how many
   have ink (a pen's width each), and the gaps between two of them. A
   space has no ink and no gaps of its own. */
static void glyphs_extent(const char *text, float *units, int *inked, int *gaps)
{
    int before = 0;

    *units = 0.0f;
    *inked = *gaps = 0;
    for (; *text; text++)
    {
        int i = glyph_index((unsigned char)*text);

        if (i < 0)
            continue;
        *units += (float)glyphs[i].width;
        if (glyphs[i].c == ' ')
        {
            before = 0;
            continue;
        }
        (*inked)++;
        if (before)
            (*gaps)++;
        before = 1;
    }
}

float alphaville_glyphs_measure(const char *text, float unit, float pen, float gap)
{
    float units;
    int inked, gaps;

    glyphs_extent(text, &units, &inked, &gaps);
    return units * unit + (float)inked * pen + (float)gaps * gap;
}

/* Where a small letter's grid height lies, the capitals' height being 1:
   the grid's third from the top moved to `small`, and what is below the
   line to `tail` below it. */
static float glyph_small_y(float gy, float small, float tail)
{
    const float third = ALPHAVILLE_GLYPH_SMALL / ALPHAVILLE_GLYPH_CAP;
    float t = gy / ALPHAVILLE_GLYPH_CAP;

    if (t <= third)
        return t / third * small;
    if (t <= 1.0f)
        return small + (t - third) / (1.0f - third) * (1.0f - small);
    return 1.0f + (t - 1.0f) / third * tail;
}

static int glyphs_place(const char *text, float x, float y, float unit, float h, float pen, float gap, float small,
                        float tail, PsyX_VectorStroke *out, int max)
{
    const float uy = (h - pen) / ALPHAVILLE_GLYPH_CAP;
    const float half = pen * 0.5f;
    int count = 0;
    int before = 0;

    for (; *text; text++)
    {
        int i = glyph_index((unsigned char)*text);
        int k;

        if (i < 0)
            continue;
        if (glyphs[i].c == ' ')
        {
            x += (float)glyphs[i].width * unit;
            before = 0;
            continue;
        }
        if (before)
            x += gap;
        before = 1;
        for (k = 0; k < glyph_strokes[i].count; k++, count++)
        {
            const float *l = glyph_strokes[i].line[k];

            if (!out || count >= max)
                continue;
            out[count].x0 = x + half + l[0] * unit;
            out[count].x1 = x + half + l[2] * unit;
            if ((glyphs[i].c >= 'a' && glyphs[i].c <= 'z') || glyphs[i].c == ',' || glyphs[i].c == ';')
            {
                out[count].y0 = y + half + glyph_small_y(l[1], small, tail) * (h - pen);
                out[count].y1 = y + half + glyph_small_y(l[3], small, tail) * (h - pen);
            }
            else
            {
                out[count].y0 = y + half + l[1] * uy;
                out[count].y1 = y + half + l[3] * uy;
            }
            out[count].kind = PSYX_VECTOR_LINE;
        }
        x += (float)glyphs[i].width * unit + pen;
    }
    return count;
}

#define GLYPH_THIRD (ALPHAVILLE_GLYPH_SMALL / ALPHAVILLE_GLYPH_CAP)

int alphaville_glyphs_set(const char *text, float x, float y, float unit, float h, float pen, float gap,
                          PsyX_VectorStroke *out, int max)
{
    return glyphs_place(text, x, y, unit, h, pen, gap, GLYPH_THIRD, GLYPH_THIRD, out, max);
}

int alphaville_glyphs_fit(const char *text, float x, float y, float w, float h, float pen, float gap,
                          PsyX_VectorStroke *out, int max)
{
    return alphaville_glyphs_fit_lines(text, x, y, w, h, pen, gap, GLYPH_THIRD, GLYPH_THIRD, out, max);
}

int alphaville_glyphs_fit_lines(const char *text, float x, float y, float w, float h, float pen, float gap,
                                float small, float tail, PsyX_VectorStroke *out, int max)
{
    float units;
    int inked, gaps;
    float unit;

    glyphs_extent(text, &units, &inked, &gaps);
    unit = units > 0.0f ? (w - (float)inked * pen - (float)gaps * gap) / units : 0.0f;
    if (unit < 0.0f)
        unit = 0.0f;
    return glyphs_place(text, x, y, unit, h, pen, gap, small, tail, out, max);
}
