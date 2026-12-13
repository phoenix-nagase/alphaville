/* text=vector (text.h, docs/hud-vector.md). */
#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>

#include <stdio.h>
#include <string.h>

#include "glyphs.h"
#include "text.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

static int text_vector;
static int text_screen;  /* the screen whose shapes are given */
static int text_shapes;  /* how many parts have one */
static int text_found;   /* its textures are the ones the shapes are for */
static int text_message; /* the message line's letters are given */
static int text_tries;   /* frames its textures were looked for */

/* The frames a screen's textures are looked for from its first: the
   flight's are loaded by its tenth. */
#define TEXT_TRIES 300

#define TEXT_STROKES 1024
static PsyX_VectorStroke text_strokes[TEXT_STROKES];

/* --- The flight's HUD ------------------------------------------------------

   The HUD's texture is one page of video memory, 256 by 256 texels of 16
   colours at (576, 256): page 25. */
#define HUD_PAGE 25
#define HUD_PAGE_X 576
#define HUD_PAGE_Y 256
/* The palette's brightest entry: the HUD's pictures are drawn in entries
   2 to 15, dark to bright, of palettes that are one colour. */
#define HUD_INK 15

/* A page's texels summed (FNV-1a over its words), to know the texture the
   shapes are for. */
static unsigned int text_page_sum(int x, int y, int w, int h)
{
    static u_long words[64 * 256 / 2];
    RECT rect;
    unsigned int sum = 0x811C9DC5u;
    int i;

    if (w * h > 64 * 256)
        return 0;
    rect.x = (short)x;
    rect.y = (short)y;
    rect.w = (short)w;
    rect.h = (short)h;
    StoreImage(&rect, words);
    for (i = 0; i < w * h / 2; i++)
    {
        sum ^= (unsigned int)words[i];
        sum *= 0x01000193u;
    }
    return sum;
}

/* The page as the shapes were made for: its texels' sum on the USA disc,
   the same in every mission and the demo. Another page there (another
   release's) keeps the game's textures. */
#define HUD_PAGE_SUM 0xEC28A56Bu

/* How a part's text is drawn. */
enum
{
    TEXT_PLAIN,  /* the text alone */
    TEXT_FRAMED, /* in a frame along the part's edge */
    TEXT_INVERSE /* cut out of the part filled */
};

typedef struct
{
    unsigned char u, v, w, h;
    unsigned char style;
    unsigned char ink;
    float pen;
    float x0, y0, x1, y1;
    const char *text;
} TextPart;

static const TextPart hud_parts[] = {
#include "text_hud.inc"
};

#define HUD_PARTS ((int)(sizeof(hud_parts) / sizeof(hud_parts[0])))

/* The message line's letters (the radio's), which the game finds in a
   table of its own, a record a character from the space on: the part of
   the page and its size (Bellissima's Glyph). A capital is 7 texels high;
   a letter with a tail has a taller part. */
typedef struct
{
    unsigned char u, v;
    unsigned short w, h, yo;
} TextMsgGlyph;

extern void *hud_msg_glyphs;

#define HUD_MSG_INK 7
#define HUD_MSG_CAP 7.0f
#define HUD_PEN 0.8f

static void text_strokes_add(int *n, float x0, float y0, float x1, float y1, int kind)
{
    if (*n < TEXT_STROKES)
    {
        text_strokes[*n].x0 = x0;
        text_strokes[*n].y0 = y0;
        text_strokes[*n].x1 = x1;
        text_strokes[*n].y1 = y1;
        text_strokes[*n].kind = kind;
    }
    (*n)++;
}

/* The shape of the table's rows from `first` that are one part's, given to
   PsyCross; returns the row after them. */
static int text_part(int page, const TextPart *parts, int count, int first)
{
    const TextPart *p = &parts[first];
    int n = 0;
    int i = first;
    int shape;

    if (p->style == TEXT_INVERSE)
        text_strokes_add(&n, 0.0f, 0.0f, (float)p->w, (float)p->h, PSYX_VECTOR_BOX);
    if (p->style == TEXT_FRAMED)
    {
        /* the frame a texel wide whatever the text's pen: four boxes */
        const float w = (float)p->w, h = (float)p->h;

        text_strokes_add(&n, 0.0f, 0.0f, w, 1.0f, PSYX_VECTOR_BOX);
        text_strokes_add(&n, 0.0f, h - 1.0f, w, h, PSYX_VECTOR_BOX);
        text_strokes_add(&n, 0.0f, 0.0f, 1.0f, h, PSYX_VECTOR_BOX);
        text_strokes_add(&n, w - 1.0f, 0.0f, w, h, PSYX_VECTOR_BOX);
    }
    for (; i < count && parts[i].u == p->u && parts[i].v == p->v && parts[i].w == p->w && parts[i].h == p->h; i++)
    {
        const TextPart *q = &parts[i];
        int before = n;
        int k;

        n += alphaville_glyphs_fit(q->text, q->x0, q->y0, q->x1 - q->x0, q->y1 - q->y0, q->pen, 1.0f,
                                   n < TEXT_STROKES ? text_strokes + n : NULL, TEXT_STROKES - n);
        if (p->style == TEXT_INVERSE)
            for (k = before; k < n && k < TEXT_STROKES; k++)
                text_strokes[k].kind = PSYX_VECTOR_CUT;
    }
    if (n > 0 && n <= TEXT_STROKES)
    {
        shape = PsyX_Vector_Shape(text_strokes, n, p->pen);
        if (shape)
        {
            PsyX_Vector_Map(page, p->u, p->v, p->w, p->h, shape, p->ink);
            text_shapes++;
        }
    }
    return i;
}

/* The page's pictures that stay the game's (the marks, the tapes, the
   arrows, the map's scale): named so that a part of the page drawn that
   is neither text given here nor one of these is counted as missed. */
static const unsigned char hud_kept[][4] = {
    { 48, 0, 4, 6 },      /* a digit's blank */
    { 92, 0, 13, 13 },    { 106, 0, 23, 23 },  { 130, 0, 17, 17 },  { 148, 0, 17, 17 }, /* sights and rings */
    { 166, 0, 9, 17 },    { 176, 0, 9, 17 },   { 186, 0, 15, 15 },  { 202, 0, 15, 15 },
    { 218, 0, 15, 15 },   { 60, 15, 3, 3 },    { 64, 16, 21, 8 },   { 204, 18, 15, 15 },
    { 220, 18, 15, 15 },  { 150, 50, 15, 15 }, { 166, 50, 15, 15 }, { 182, 50, 15, 15 },
    { 240, 208, 15, 15 }, { 240, 223, 15, 15 },
    { 130, 18, 73, 5 },   { 130, 23, 73, 5 },  { 130, 28, 73, 5 },  { 0, 38, 197, 6 }, /* scales and tapes */
    { 0, 51, 5, 73 },     { 6, 51, 5, 73 },    { 12, 51, 5, 73 },   { 204, 108, 6, 148 },
    { 222, 108, 6, 148 },
    { 0, 125, 7, 20 },    /* a missile */
    { 80, 158, 33, 6 },   { 114, 158, 33, 6 }, { 148, 158, 33, 6 }, /* the map's scale, S M L */
    { 246, 121, 2, 1 },   /* the message line's blank */
};

static void text_hud_kept(void)
{
    int i;

    for (i = 0; i < (int)(sizeof(hud_kept) / sizeof(hud_kept[0])); i++)
        PsyX_Vector_Map(HUD_PAGE, hud_kept[i][0], hud_kept[i][1], hud_kept[i][2], hud_kept[i][3], 0, 0);
    /* the arrows to a target, in 16 directions and three sizes */
    for (i = 0; i < 16; i++)
    {
        PsyX_Vector_Map(HUD_PAGE, i * 6, 24, 6, 6, 0, 0);
        PsyX_Vector_Map(HUD_PAGE, i * 8, 30, 8, 8, 0, 0);
        PsyX_Vector_Map(HUD_PAGE, 128 + i * 4, 34, 4, 4, 0, 0);
    }
}

/* The message line's letters, by the game's table, once it is there (the
   HUD's start sets it): 1 when given. */
static int text_hud_message(void)
{
    const TextMsgGlyph *g = (const TextMsgGlyph *)hud_msg_glyphs;
    char s[2] = { 0, 0 };
    int d, n;

    /* the table's capital A, as the page has it: 5 by 7 in its last columns */
    if (!g || g['A' - 0x20].w != 5 || g['A' - 0x20].h != 7 || g['A' - 0x20].u < 200)
        return 0;
    for (d = 0x21; d < 0x7F; d++)
    {
        const TextMsgGlyph *c = &g[d - 0x20];

        if (!c->w || !c->h || c->w > 16 || c->h > 16 || !alphaville_glyph_has(d))
            continue;
        s[0] = (char)d;
        n = alphaville_glyphs_fit(s, 0.0f, 0.0f, (float)c->w, HUD_MSG_CAP, HUD_PEN, 1.0f, text_strokes, TEXT_STROKES);
        if (n <= 0 || PsyX_Vector_Mapped(HUD_PAGE, c->u, c->v, c->w, c->h) >= 0)
            continue;
        PsyX_Vector_Map(HUD_PAGE, c->u, c->v, c->w, c->h, PsyX_Vector_Shape(text_strokes, n, HUD_PEN), HUD_MSG_INK);
        text_shapes++;
    }
    return 1;
}

static void text_hud(void)
{
    char s[2] = { 0, 0 };
    int d, i, n;

    /* the small digits: 4 by 6, side by side from the page's corner; the
       blank after them is the game's own (nothing) */
    for (d = 0; d < 10; d++)
    {
        s[0] = (char)('0' + d);
        n = alphaville_glyphs_fit(s, 0.0f, 0.0f, 4.0f, 6.0f, HUD_PEN, 1.0f, text_strokes, TEXT_STROKES);
        PsyX_Vector_Map(HUD_PAGE, d * 4, 0, 4, 6, PsyX_Vector_Shape(text_strokes, n, HUD_PEN), HUD_INK);
        text_shapes++;
    }
    for (i = 0; i < HUD_PARTS;)
        i = text_part(HUD_PAGE, hud_parts, HUD_PARTS, i);
    text_hud_kept();
}

void alphaville_text_report(void)
{
    unsigned int drawn, missed;

    float off, past;

    PsyX_Vector_Counts(&drawn, &missed);
    PsyX_Vector_Placed(&off, &past);
    printf("alphaville: text: %u primitives drawn as shapes, %u of a page with shapes drawn without one; "
           "a shape at most %.3f of a console's pixel from its primitive's place, its ink %.3f past its "
           "rectangle\n",
           drawn, missed, off, past);
#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_log & ALPHAVILLE_LOG_TEXT)
    {
        int i, page, u, v, w, h;
        unsigned int count;

        for (i = 0; PsyX_Vector_Missed(i, &page, &u, &v, &w, &h, &count); i++)
            printf("alphaville: text: missed: screen %d page %d u %d v %d w %d h %d: %u\n", text_screen, page, u, v,
                   w, h, count);
    }
#endif
}

void alphaville_text_apply(int vector)
{
    text_vector = vector;
}

void alphaville_text_frame(int screen)
{
    if (!text_vector)
        screen = ALPHAVILLE_TEXT_NONE;
    if (screen != text_screen)
    {
#ifdef ALPHAVILLE_DEVELOPMENT
        if (text_screen != ALPHAVILLE_TEXT_NONE && (alphaville_develop_log & ALPHAVILLE_LOG_TEXT))
            alphaville_text_report();
#endif
        PsyX_Vector_Clear();
        text_shapes = 0;
        text_found = 0;
        text_message = 0;
        text_tries = 0;
        text_screen = screen;
        if (screen != ALPHAVILLE_TEXT_NONE)
            printf("alphaville: text: screen %d\n", screen);
    }
    if (screen == ALPHAVILLE_TEXT_FLIGHT && !text_found && text_tries < TEXT_TRIES)
    {
        /* the HUD's page as it is now: there once the flight's textures
           are loaded, a few frames in */
        unsigned int sum = text_page_sum(HUD_PAGE_X, HUD_PAGE_Y, 64, 256);

        text_tries++;
        if (sum == HUD_PAGE_SUM)
        {
            text_found = 1;
            text_hud();
            printf("alphaville: text: %d shapes for the HUD\n", text_shapes);
        }
        else if (text_tries == TEXT_TRIES)
        {
            printf("alphaville: text: the HUD's page is not the one the shapes are for (its sum %08x): "
                   "the game's text kept\n", sum);
        }
    }
    if (screen == ALPHAVILLE_TEXT_FLIGHT && text_found && !text_message && text_hud_message())
    {
        text_message = 1;
        printf("alphaville: text: %d shapes with the message line's\n", text_shapes);
    }
    PsyX_SetVector2D(text_screen != ALPHAVILLE_TEXT_NONE && text_shapes > 0);
#ifdef ALPHAVILLE_DEVELOPMENT
    if (text_screen != ALPHAVILLE_TEXT_NONE && (alphaville_develop_log & ALPHAVILLE_LOG_TEXT))
    {
        static unsigned int drawn_before, missed_before;
        unsigned int drawn, missed;

        PsyX_Vector_Counts(&drawn, &missed);
        printf("alphaville: text: frame: screen %d drawn %u missed %u\n", text_screen, drawn - drawn_before,
               missed - missed_before);
        drawn_before = drawn;
        missed_before = missed;
    }
#endif
}

void alphaville_text_counts(unsigned int *drawn, unsigned int *missed)
{
    PsyX_Vector_Counts(drawn, missed);
}

int alphaville_text_screen(int *shapes, int *found)
{
    if (shapes)
        *shapes = text_shapes;
    if (found)
        *found = text_found;
    return text_screen;
}
