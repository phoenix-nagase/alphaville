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
#include "glyph_sheet.h"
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

/* A shape given, for a development build's --glyph-sheet (glyph_sheet.h):
   its group, its text and the part of the page it stands for. */
static void text_sheet(const char *group, const char *id, int page, int u, int v, int w, int h, int shape, int ink)
{
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_glyph_sheet_add(group, id, page, u, v, w, h, shape, ink);
#else
    (void)group, (void)id, (void)page, (void)u, (void)v, (void)w, (void)h, (void)shape, (void)ink;
#endif
}

static void text_clear(void)
{
    PsyX_Vector_Clear();
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_glyph_sheet_clear();
#endif
}

/* --- The flight's HUD ------------------------------------------------------

   The HUD's texture is one page of video memory, 256 by 256 texels of 16
   colours at (576, 256): page 25. */
#define HUD_PAGE 25
#define HUD_PAGE_X 576
#define HUD_PAGE_Y 256
/* The palette's brightest entry: the HUD's pictures are drawn in entries
   2 to 15, dark to bright, of palettes that are one colour. */
#define HUD_INK 15
/* The HUD's palette in the usual case, green (hud_clut as hud_update sets
   it from the colour it picks outside the band of the mission's sky where
   the HUD blends otherwise; its 0x78C0 is red): --glyph-sheet's colour */
#define HUD_CLUT 0x7880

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

/* The kind of text a part of the HUD's page is, by where it is and how it
   is drawn (for --glyph-sheet's groups) */
static const char *text_hud_group(const TextPart *p)
{
    if (p->style == TEXT_FRAMED && p->h == 16)
        return "warnings";
    if (p->style != TEXT_PLAIN)
        return "labels";
    if (p->h == 12)
        return "large";
    if (p->h == 7)
        return "compass";
    if (p->v == 18)
        return "decimals";
    if (p->u >= 176 && p->v >= 184)
        return "ladder";
    return "words";
}

/* The shape of the table's rows from `first` that are one part's, given to
   PsyCross; returns the row after them. */
static int text_part(int page, const TextPart *parts, int count, int first)
{
    const TextPart *p = &parts[first];
    int n = 0;
    int i = first;
    int shape;
    char id[48] = "";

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

        /* its texts one after another, a space as _ */
        for (k = 0; q->text[k] && strlen(id) + 1 < sizeof id; k++)
            strncat(id, q->text[k] == ' ' ? "_" : &q->text[k], 1);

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
            text_sheet(text_hud_group(p), id, page, p->u, p->v, p->w, p->h, shape, p->ink);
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
    { 40, 0, 4, 6 },      { 44, 0, 4, 6 },     /* an arrow's halves, the small text's signs */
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
    int d, n, shape;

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
        shape = PsyX_Vector_Shape(text_strokes, n, HUD_PEN);
        PsyX_Vector_Map(HUD_PAGE, c->u, c->v, c->w, c->h, shape, HUD_MSG_INK);
        text_sheet("radio", s, HUD_PAGE, c->u, c->v, c->w, c->h, shape, HUD_MSG_INK);
        text_shapes++;
    }
    return 1;
}

static void text_hud(void)
{
    char s[2] = { 0, 0 };
    int d, i, n, shape;

    /* the small digits: 4 by 6, side by side from the page's corner; the
       blank after them is the game's own (nothing) */
    for (d = 0; d < 10; d++)
    {
        s[0] = (char)('0' + d);
        n = alphaville_glyphs_fit(s, 0.0f, 0.0f, 4.0f, 6.0f, HUD_PEN, 1.0f, text_strokes, TEXT_STROKES);
        shape = PsyX_Vector_Shape(text_strokes, n, HUD_PEN);
        PsyX_Vector_Map(HUD_PAGE, d * 4, 0, 4, 6, shape, HUD_INK);
        text_sheet("digits", s, HUD_PAGE, d * 4, 0, 4, 6, shape, HUD_INK);
        text_shapes++;
    }
    /* the small letters' two rows under the digits, A to M and N to Z, 4 by
       6 each (the game's own small text, hud_draw_small_text) */
    for (d = 0; d < 26; d++)
    {
        s[0] = (char)('A' + d);
        n = alphaville_glyphs_fit(s, 0.0f, 0.0f, 4.0f, 6.0f, HUD_PEN, 1.0f, text_strokes, TEXT_STROKES);
        shape = PsyX_Vector_Shape(text_strokes, n, HUD_PEN);
        PsyX_Vector_Map(HUD_PAGE, (d % 13) * 4, 6 + (d / 13) * 6, 4, 6, shape, HUD_INK);
        text_sheet("letters", s, HUD_PAGE, (d % 13) * 4, 6 + (d / 13) * 6, 4, 6, shape, HUD_INK);
        text_shapes++;
    }

    for (i = 0; i < HUD_PARTS;)
        i = text_part(HUD_PAGE, hud_parts, HUD_PARTS, i);
    text_hud_kept();
}

/* --- The menus' text ---------------------------------------------------------

   The title's and the briefings' screens print with fonts of one page, 256
   by 256 texels of 16 colours at (448, 0): page 7. A font is three rows of
   32 cells, a character a cell from '!' on, 8 texels apart across; the game
   draws a character as a sprite of its cell (Bellissima's menu_print). The
   fonts' rows in the page, and their cells: */
#define MENU_PAGE 7
#define MENU_PAGE_X 448
#define MENU_PAGE_Y 0
#define MENU_INK 15
/* menu_print's palette for a font's plain text: --glyph-sheet's colour */
#define MENU_CLUT 0x7A88

static const struct
{
    unsigned char v, w, h;
} menu_fonts[] = {
    { 0, 8, 14 }, { 42, 8, 20 }, { 192, 8, 16 }, { 102, 8, 16 }, { 134, 6, 12 },
};

#define MENU_FONTS ((int)(sizeof(menu_fonts) / sizeof(menu_fonts[0])))

/* The page's texels, as they are now. */
static u_long menu_words[64 * 256 / 2];

static int menu_texel(int u, int v)
{
    const unsigned short *w = (const unsigned short *)menu_words;

    return (w[v * 64 + (u >> 2)] >> ((u & 3) * 4)) & 15;
}

/* Where a cell's ink is (texels of the brighter half of the palette: a
   font's soft edges are not its strokes): 0 without any. */
static int menu_ink(int u, int v, int w, int h, int *x0, int *y0, int *x1, int *y1)
{
    int i, j;

    *x0 = *y0 = 256;
    *x1 = *y1 = -1;
    for (j = 0; j < h; j++)
    {
        for (i = 0; i < w; i++)
        {
            if (menu_texel(u + i, v + j) < 8)
                continue;
            *x0 = i < *x0 ? i : *x0;
            *x1 = i > *x1 ? i : *x1;
            *y0 = j < *y0 ? j : *y0;
            *y1 = j > *y1 ? j : *y1;
        }
    }
    return *x1 >= 0;
}

static void menu_cell(int font, int c, int *u, int *v)
{
    const int k = (c - 0x21) * 8;

    *u = k & 255;
    *v = menu_fonts[font].v + (k >> 8) * menu_fonts[font].h;
}

/* A font's glyphs: each character the port has a glyph for, fitted across
   to where the game's own has its ink in the cell (so that the widths the
   game spaces its text by hold), and down between the lines the font's
   capitals stand between, found from its H, its small letters as high
   as its x. Returns the shapes
   given; none for rows of the page that are not a font's (another screen's
   pictures). */
static int text_menu_font(int font)
{
    const int w = menu_fonts[font].w, h = menu_fonts[font].h;
    int u, v, x0, y0, x1, y1, top, bottom, c;
    int given = 0;
    float pen, cap, small, tail, fx, fw;
    char s[2] = { 0, 0 };

    menu_cell(font, 'H', &u, &v);
    if (!menu_ink(u, v, w, h, &x0, &y0, &x1, &y1) || y1 - y0 < 4 || x1 - x0 < 2)
        return 0;
    top = y0;
    bottom = y1 + 1;
    /* the capitals of a font stand between the same lines */
    menu_cell(font, 'E', &u, &v);
    if (!menu_ink(u, v, w, h, &x0, &y0, &x1, &y1) || y0 != top || y1 + 1 != bottom)
        return 0;
    cap = (float)(bottom - top);
    /* its small letters' tops, from its x; its tails as deep as the cell
       has room below the line, a third of the capitals' height at most */
    small = 1.0f / 3.0f;
    menu_cell(font, 'x', &u, &v);
    if (menu_ink(u, v, w, h, &x0, &y0, &x1, &y1) && y0 > top && y0 < bottom - 2)
        small = (float)(y0 - top) / cap;
    tail = (float)(h - bottom) / cap;
    if (tail > 1.0f / 3.0f)
        tail = 1.0f / 3.0f;
    /* the pen a tenth of the capitals' height, between 0.8 and 1.6 texels:
       half as wide again for a bold font, whose exclamation mark is three
       texels wide or more */
    pen = cap / 10.0f;
    pen = pen < 0.8f ? 0.8f : pen > 1.6f ? 1.6f : pen;
    menu_cell(font, '!', &u, &v);
    if (menu_ink(u, v, w, h, &x0, &y0, &x1, &y1) && x1 - x0 >= 2)
        pen *= 1.5f;

    for (c = 0x21; c < 0x7F; c++)
    {
        int n;

        if (!alphaville_glyph_has(c))
            continue;
        menu_cell(font, c, &u, &v);
        if (v + h > 256 || !menu_ink(u, v, w, h, &x0, &y0, &x1, &y1))
            continue;
        s[0] = (char)c;
        /* a glyph narrower than the pen is the pen wide, about its middle */
        if ((float)(x1 + 1 - x0) < pen)
        {
            fx = ((float)(x0 + x1 + 1) - pen) * 0.5f;
            fw = pen;
        }
        else
        {
            fx = (float)x0;
            fw = (float)(x1 + 1 - x0);
        }
        n = alphaville_glyphs_fit_lines(s, fx, (float)top, fw, cap, pen, 1.0f, small, tail, text_strokes,
                                        TEXT_STROKES);
        if (n <= 0 || n > TEXT_STROKES)
            continue;
        {
            const int shape = PsyX_Vector_Shape(text_strokes, n, pen);
            char group[4];

            PsyX_Vector_Map(MENU_PAGE, u, v, w, h, shape, MENU_INK);
            snprintf(group, sizeof group, "%d", font);
            text_sheet(group, s, MENU_PAGE, u, v, w, h, shape, MENU_INK);
        }
        given++;
    }
    return given;
}

static void text_menus(void)
{
    RECT rect;
    int f;

    rect.x = MENU_PAGE_X;
    rect.y = MENU_PAGE_Y;
    rect.w = 64;
    rect.h = 256;
    StoreImage(&rect, menu_words);
    for (f = 0; f < MENU_FONTS; f++)
        text_shapes += text_menu_font(f);
}

/* The menus' pages the fonts are in as text_menus takes them: their
   texels' sums on the USA disc. Another page keeps the game's text. */
static unsigned int text_menu_sum;
#define MENU_LOOK 15

static int text_menu_known(unsigned int sum)
{
    static const unsigned int known[] = { 0xE3D0B78Au };
    int i;

    for (i = 0; i < (int)(sizeof(known) / sizeof(known[0])); i++)
        if (known[i] == sum)
            return 1;
    return 0;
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
#ifdef ALPHAVILLE_DEVELOPMENT
    /* --log text: the frame's pictures and movie quads drawn filtered
       (pictures, movies; PsyCross's counts), when there are any */
    if (alphaville_develop_log & ALPHAVILLE_LOG_TEXT)
    {
        static unsigned int pictures_before, movie_before;
        const unsigned int pictures = PsyX_PictureFilterCount(), movie = PsyX_RGBAFilterCount();

        if (pictures != pictures_before || movie != movie_before)
            printf("alphaville: filters: frame: pictures %u movie %u\n", pictures - pictures_before,
                   movie - movie_before);
        pictures_before = pictures;
        movie_before = movie;
    }
#endif

    if (!text_vector)
    {
#ifdef ALPHAVILLE_DEVELOPMENT
        if (!alphaville_glyph_sheet_wanted())
#endif
            screen = ALPHAVILLE_TEXT_NONE;
    }
    if (screen != text_screen)
    {
#ifdef ALPHAVILLE_DEVELOPMENT
        if (text_screen != ALPHAVILLE_TEXT_NONE && (alphaville_develop_log & ALPHAVILLE_LOG_TEXT))
            alphaville_text_report();
#endif
        text_clear();
        text_shapes = 0;
        text_found = 0;
        text_message = 0;
        text_tries = 0;
        text_menu_sum = 0;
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
#ifdef ALPHAVILLE_DEVELOPMENT
        alphaville_glyph_sheet_done(ALPHAVILLE_TEXT_FLIGHT, HUD_PAGE_X, HUD_PAGE_Y, HUD_CLUT);
#endif
    }
    if (screen == ALPHAVILLE_TEXT_MENUS && (text_tries++ % MENU_LOOK) == 0)
    {
        /* the menus' page as it is now: looked at four times a second, a
           screen's textures being loaded while another's are shown */
        unsigned int sum = text_page_sum(MENU_PAGE_X, MENU_PAGE_Y, 64, 256);

        if (sum != text_menu_sum)
        {
            text_menu_sum = sum;
            text_clear();
            text_shapes = 0;
            text_found = 0;
#ifdef ALPHAVILLE_DEVELOPMENT
            if (alphaville_develop_log & ALPHAVILLE_LOG_TEXT)
                printf("alphaville: text: the menus' page sums to %08x\n", sum);
#endif
            if (text_menu_known(sum))
            {
                text_found = 1;
                text_menus();
                printf("alphaville: text: %d shapes for the menus\n", text_shapes);
#ifdef ALPHAVILLE_DEVELOPMENT
                alphaville_glyph_sheet_done(ALPHAVILLE_TEXT_MENUS, MENU_PAGE_X, MENU_PAGE_Y, MENU_CLUT);
#endif
            }
        }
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
