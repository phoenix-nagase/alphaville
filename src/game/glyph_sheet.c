/* --glyph-sheet FILE (glyph_sheet.h, docs/hud-vector.md "Checking the
   shapes"): a page of rows, one a shape, each with the game's sprite, the
   shape as PsyCross rasterises it and the two over one another, at the same
   whole scale, in the palette's colour; and what the shape measures. The
   page has its pictures in it (PNG, as data: URIs) and its script, and asks
   for nothing from elsewhere: it is shown in a sandboxed frame. It holds
   the player's disc's pictures: it is never committed or published with the
   port. */
#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "miniz.h"

#include "develop.h"
#include "glyph_sheet.h"
#include "text.h"

#define SHEET_ROWS 1024

typedef struct
{
    char group[16];
    char id[48];
    int page, u, v, w, h, shape, ink;
} SheetRow;

static FILE *sheet_file;
static const char *sheet_path;
static SheetRow sheet_rows[SHEET_ROWS];
static int sheet_count;
static int sheet_written;

/* Each screen's rows, as HTML, once made (FLIGHT, MENUS) */
typedef struct
{
    char *text;
    size_t len, cap;
} SheetText;

static SheetText sheet_screens[2];
static int sheet_screen_rows[2];
static int sheet_screen_done[2];

static void text_add(SheetText *t, const char *s, size_t n)
{
    if (t->len + n + 1 > t->cap)
    {
        size_t cap = t->cap ? t->cap : 65536;
        char *more;

        while (t->len + n + 1 > cap)
            cap *= 2;
        more = (char *)realloc(t->text, cap);
        if (!more)
            return;
        t->text = more;
        t->cap = cap;
    }
    memcpy(t->text + t->len, s, n);
    t->len += n;
    t->text[t->len] = 0;
}

static void text_printf(SheetText *t, const char *format, ...)
{
    char buf[1024];
    va_list ap;
    int n;

    va_start(ap, format);
    n = vsnprintf(buf, sizeof buf, format, ap);
    va_end(ap);
    if (n > 0)
        text_add(t, buf, (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1);
}

static void text_str(SheetText *t, const char *s)
{
    text_add(t, s, strlen(s));
}

/* Text for HTML: < > & " as entities */
static void text_escaped(SheetText *t, const char *s)
{
    for (; *s; s++)
    {
        switch (*s)
        {
        case '<': text_add(t, "&lt;", 4); break;
        case '>': text_add(t, "&gt;", 4); break;
        case '&': text_add(t, "&amp;", 5); break;
        case '"': text_add(t, "&quot;", 6); break;
        default: text_add(t, s, 1); break;
        }
    }
}

static void text_base64(SheetText *t, const unsigned char *data, size_t n)
{
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char out[4];
    size_t i;

    for (i = 0; i < n; i += 3)
    {
        const unsigned int a = data[i], b = i + 1 < n ? data[i + 1] : 0, c = i + 2 < n ? data[i + 2] : 0;
        const unsigned int k = a << 16 | b << 8 | c;

        out[0] = digits[k >> 18 & 63];
        out[1] = digits[k >> 12 & 63];
        out[2] = i + 1 < n ? digits[k >> 6 & 63] : '=';
        out[3] = i + 2 < n ? digits[k & 63] : '=';
        text_add(t, out, 4);
    }
}

/* An RGB picture as an <img> of a PNG in a data: URI, shown pixel for pixel */
static void text_image(SheetText *t, const unsigned char *rgb, int w, int h, const char *what)
{
    size_t len = 0;
    void *png = tdefl_write_image_to_png_file_in_memory_ex(rgb, w, h, 3, &len, 6, MZ_FALSE);

    text_printf(t, "<img alt=\"%s\" width=\"%d\" height=\"%d\" src=\"data:image/png;base64,", what, w, h);
    if (png)
        text_base64(t, (const unsigned char *)png, len);
    text_add(t, "\">", 2);
    mz_free(png);
}

int alphaville_glyph_sheet_open(const char *path)
{
    sheet_file = fopen(path, "w");
    sheet_path = path;
    return sheet_file != NULL;
}

int alphaville_glyph_sheet_wanted(void)
{
    return sheet_file != NULL && !sheet_written;
}

void alphaville_glyph_sheet_clear(void)
{
    sheet_count = 0;
}

void alphaville_glyph_sheet_add(const char *group, const char *id, int page, int u, int v, int w, int h, int shape,
                                int ink)
{
    SheetRow *r;
    int i;

    if (!alphaville_glyph_sheet_wanted() || sheet_count >= SHEET_ROWS || shape <= 0)
        return;
    r = &sheet_rows[sheet_count++];
    snprintf(r->group, sizeof r->group, "%s", group);
    /* one character other than a letter or a digit by its code */
    if (id[0] && !id[1] && !((id[0] >= '0' && id[0] <= '9') || (id[0] >= 'A' && id[0] <= 'Z') ||
                             (id[0] >= 'a' && id[0] <= 'z')))
        snprintf(r->id, sizeof r->id, "x%02X", (unsigned char)id[0]);
    else
        snprintf(r->id, sizeof r->id, "%s", id);
    /* the same text twice in a group: the second by its place too */
    for (i = 0; i < sheet_count - 1; i++)
    {
        if (strcmp(sheet_rows[i].group, r->group) == 0 && strcmp(sheet_rows[i].id, r->id) == 0)
        {
            char place[16];

            snprintf(place, sizeof place, "@%d,%d", u, v);
            strncat(r->id, place, sizeof r->id - strlen(r->id) - 1);
            break;
        }
    }
    r->page = page;
    r->u = u;
    r->v = v;
    r->w = w;
    r->h = h;
    r->shape = shape;
    r->ink = ink;
}

/* The groups' headings */
static const char *sheet_title(const char *group)
{
    static const struct
    {
        const char *group, *title;
    } titles[] = {
        { "digits", "Small digits (speed, altitude, tapes, ranges)" },
        { "letters", "Small letters" },
        { "words", "Words: targets' names, target boxes' labels, calls" },
        { "decimals", "Tapes' decimals and the per cent" },
        { "ladder", "Pitch ladder's numbers" },
        { "compass", "Compass points" },
        { "large", "Large digits (missiles left, time)" },
        { "labels", "Labels (framed, and dark on a filled box)" },
        { "warnings", "Warnings" },
        { "radio", "Radio letters (the message line)" },
    };
    int i;

    for (i = 0; i < (int)(sizeof titles / sizeof titles[0]); i++)
        if (strcmp(titles[i].group, group) == 0)
            return titles[i].title;
    return group;
}

static unsigned char sheet_page[256 * 256];
static unsigned short sheet_clut[16];

static void sheet_rgb(unsigned short c, int *r, int *g, int *b)
{
    *r = (c & 31) << 3;
    *g = (c >> 5 & 31) << 3;
    *b = (c >> 10 & 31) << 3;
}

static int sheet_lum(int r, int g, int b)
{
    return (r * 299 + g * 587 + b * 114) / 1000;
}

static unsigned char *sheet_mask;
static int sheet_mask_size;

static void sheet_put(unsigned char *p, int r, int g, int b)
{
    p[0] = (unsigned char)(r > 255 ? 255 : r);
    p[1] = (unsigned char)(g > 255 ? 255 : g);
    p[2] = (unsigned char)(b > 255 ? 255 : b);
}

/* One row: the three pictures at scale s, and the numbers */
static void sheet_row(SheetText *t, const char *screen, const SheetRow *r, int s)
{
    const int W = (r->w + 2) * s, H = (r->h + 2) * s;
    unsigned char *game = (unsigned char *)calloc((size_t)W * H, 3);
    unsigned char *ours = (unsigned char *)calloc((size_t)W * H, 3);
    unsigned char *both = (unsigned char *)calloc((size_t)W * H, 3);
    float *gshare = (float *)calloc((size_t)W * H, sizeof(float));
    float *oshare = (float *)calloc((size_t)W * H, sizeof(float));
    int ir, ig, ib, ilum, i, j, left = 0, top = 0, mw = 0, mh = 0;
    int gx0 = 1 << 20, gy0 = 1 << 20, gx1 = -1, gy1 = -1;
    int ox0 = 1 << 20, oy0 = 1 << 20, ox1 = -(1 << 20), oy1 = -(1 << 20);
    int ax0 = 1 << 20, ay0 = 1 << 20, ax1 = -(1 << 20), ay1 = -(1 << 20);
    float over;

    if (!game || !ours || !both || !gshare || !oshare)
        goto done;
    sheet_rgb(sheet_clut[r->ink & 15], &ir, &ig, &ib);
    ilum = sheet_lum(ir, ig, ib);
    if (ilum < 1)
        ilum = 1;

    /* the margin a shade lighter than the part's rectangle */
    for (j = 0; j < H; j++)
        for (i = 0; i < W; i++)
        {
            const int in = i >= s && i < W - s && j >= s && j < H - s;
            const int bg = in ? 0 : 40;

            sheet_put(game + ((size_t)j * W + i) * 3, bg, bg, bg);
        }
    memcpy(ours, game, (size_t)W * H * 3);
    memcpy(both, game, (size_t)W * H * 3);

    /* the game's texels, through the palette (its colour 0 is none) */
    for (j = 0; j < r->h; j++)
        for (i = 0; i < r->w; i++)
        {
            const int idx = sheet_page[(r->v + j) * 256 + r->u + i];
            const unsigned short c = sheet_clut[idx];
            int cr, cg, cb, x, y;
            float share;

            if (c == 0)
                continue;
            sheet_rgb(c, &cr, &cg, &cb);
            share = (float)sheet_lum(cr, cg, cb) / (float)ilum;
            share = share > 1.0f ? 1.0f : share;
            if (sheet_lum(cr, cg, cb) * 2 >= ilum)
            {
                gx0 = i < gx0 ? i : gx0;
                gy0 = j < gy0 ? j : gy0;
                gx1 = i + 1 > gx1 ? i + 1 : gx1;
                gy1 = j + 1 > gy1 ? j + 1 : gy1;
            }
            for (y = 0; y < s; y++)
                for (x = 0; x < s; x++)
                {
                    const size_t k = (size_t)(s + j * s + y) * W + s + i * s + x;

                    sheet_put(game + k * 3, cr, cg, cb);
                    gshare[k] = share;
                }
        }

    /* the shape, as drawn at this scale */
    if (!PsyX_Vector_Raster(r->shape, (float)s, (float)s, sheet_mask, sheet_mask_size, &left, &top, &mw, &mh) &&
        mw > 0 && mh > 0)
    {
        free(sheet_mask);
        sheet_mask_size = mw * mh;
        sheet_mask = (unsigned char *)malloc((size_t)sheet_mask_size);
        if (!sheet_mask)
            sheet_mask_size = 0;
        PsyX_Vector_Raster(r->shape, (float)s, (float)s, sheet_mask, sheet_mask_size, &left, &top, &mw, &mh);
    }
    for (j = 0; sheet_mask && j < mh; j++)
        for (i = 0; i < mw; i++)
        {
            const int a = sheet_mask[j * mw + i];
            const int x = left + i, y = top + j;

            if (!a)
                continue;
            ax0 = x < ax0 ? x : ax0;
            ay0 = y < ay0 ? y : ay0;
            ax1 = x + 1 > ax1 ? x + 1 : ax1;
            ay1 = y + 1 > ay1 ? y + 1 : ay1;
            if (a >= 128)
            {
                ox0 = x < ox0 ? x : ox0;
                oy0 = y < oy0 ? y : oy0;
                ox1 = x + 1 > ox1 ? x + 1 : ox1;
                oy1 = y + 1 > oy1 ? y + 1 : oy1;
            }
            if (x + s < 0 || x + s >= W || y + s < 0 || y + s >= H)
                continue;
            {
                const size_t k = (size_t)(y + s) * W + x + s;
                unsigned char *p = ours + k * 3;

                sheet_put(p, p[0] + ir * a / 255, p[1] + ig * a / 255, p[2] + ib * a / 255);
                oshare[k] = a / 255.0f;
            }
        }

    /* the two over one another: the game's magenta, ours green, both white */
    for (j = 0; j < W * H; j++)
    {
        unsigned char *p = both + (size_t)j * 3;
        const int g = (int)(gshare[j] * 255.0f + 0.5f), o = (int)(oshare[j] * 255.0f + 0.5f);

        sheet_put(p, p[0] + g, p[1] + o, p[2] + g);
    }

    /* how far the shape's ink goes past the part's rectangle */
    over = 0.0f;
    if (ax1 > ax0)
    {
        int most = -ax0;

        most = -ay0 > most ? -ay0 : most;
        most = ax1 - r->w * s > most ? ax1 - r->w * s : most;
        most = ay1 - r->h * s > most ? ay1 - r->h * s : most;
        over = most > 0 ? (float)most / s : 0.0f;
    }

    text_printf(t, "<div class=\"row\" data-page=\"%s\" data-id=\"", screen);
    text_escaped(t, screen);
    text_add(t, ":", 1);
    text_escaped(t, r->group);
    text_add(t, ":", 1);
    text_escaped(t, r->id);
    text_str(t, "\"><label class=\"mark\"><input type=\"checkbox\"><code>");
    text_escaped(t, screen);
    text_add(t, ":", 1);
    text_escaped(t, r->group);
    text_add(t, ":", 1);
    text_escaped(t, r->id);
    text_str(t, "</code></label><div class=\"pics\">");
    text_image(t, game, W, H, "game");
    text_image(t, ours, W, H, "vector");
    text_image(t, both, W, H, "overlay");
    text_str(t, "</div><div class=\"num\">");
    text_printf(t, "part %d,%d %dx%d &middot; x%d &middot; ", r->u, r->v, r->w, r->h, s);
    if (gx1 > gx0 && ox1 > ox0)
        text_printf(t, "ink: game %d,%d&ndash;%d,%d, ours %.2f,%.2f&ndash;%.2f,%.2f &middot; place offset "
                       "L%+.2f T%+.2f R%+.2f B%+.2f",
                    gx0, gy0, gx1, gy1, (float)ox0 / s, (float)oy0 / s, (float)ox1 / s, (float)oy1 / s,
                    (float)ox0 / s - gx0, (float)oy0 / s - gy0, (float)ox1 / s - gx1, (float)oy1 / s - gy1);
    else
        text_printf(t, "ink: game %s, ours %s", gx1 > gx0 ? "some" : "none", ox1 > ox0 ? "some" : "none");
    text_printf(t, " &middot; ink overhang %.2f</div><input class=\"note\" type=\"text\" placeholder=\"note\">"
                   "</div>\n",
                over);

done:
    free(game);
    free(ours);
    free(both);
    free(gshare);
    free(oshare);
}

static void sheet_write(void);

void alphaville_glyph_sheet_done(int screen, int page_x, int page_y, int clut)
{
    const int k = screen == ALPHAVILLE_TEXT_FLIGHT ? 0 : 1;
    const char *name = k == 0 ? "hud" : "menu";
    static u_long words[64 * 256 / 2];
    u_long cl[8];
    RECT rect;
    int i, j, g;

    if (!alphaville_glyph_sheet_wanted() || sheet_screen_done[k] ||
        (screen != ALPHAVILLE_TEXT_FLIGHT && screen != ALPHAVILLE_TEXT_MENUS))
        return;
    sheet_screen_done[k] = 1;

    /* the page's texels, an entry a byte, and the palette */
    rect.x = (short)page_x;
    rect.y = (short)page_y;
    rect.w = 64;
    rect.h = 256;
    StoreImage(&rect, words);
    for (j = 0; j < 256; j++)
        for (i = 0; i < 256; i++)
            sheet_page[j * 256 + i] =
                (unsigned char)((((const unsigned short *)words)[j * 64 + (i >> 2)] >> ((i & 3) * 4)) & 15);
    rect.x = (short)((clut & 63) * 16);
    rect.y = (short)((clut >> 6) & 511);
    rect.w = 16;
    rect.h = 1;
    StoreImage(&rect, cl);
    memcpy(sheet_clut, cl, sizeof sheet_clut);

    /* the groups in the order of their first rows, each at one scale: what
       makes its tallest part some 96 pixels high and its widest some 480
       wide, 2 to 8 */
    for (g = 0; g < sheet_count; g++)
    {
        int first = 1, maxw = 0, maxh = 0, n = 0, s;

        for (i = 0; i < g; i++)
            if (strcmp(sheet_rows[i].group, sheet_rows[g].group) == 0)
                first = 0;
        if (!first)
            continue;
        for (i = g; i < sheet_count; i++)
        {
            if (strcmp(sheet_rows[i].group, sheet_rows[g].group) != 0)
                continue;
            maxw = sheet_rows[i].w > maxw ? sheet_rows[i].w : maxw;
            maxh = sheet_rows[i].h > maxh ? sheet_rows[i].h : maxh;
            n++;
        }
        s = 96 / maxh;
        s = 480 / (maxw + 2) < s ? 480 / (maxw + 2) : s;
        s = s < 2 ? 2 : s > 8 ? 8 : s;
        text_printf(&sheet_screens[k], "<h3 id=\"%s-%s\">", name, sheet_rows[g].group);
        if (k == 1)
            text_printf(&sheet_screens[k], "Font %s, cells %dx%d", sheet_rows[g].group, sheet_rows[g].w,
                        sheet_rows[g].h);
        else
            text_escaped(&sheet_screens[k], sheet_title(sheet_rows[g].group));
        text_printf(&sheet_screens[k], " <small>(%d)</small></h3>\n", n);
        for (i = g; i < sheet_count; i++)
            if (strcmp(sheet_rows[i].group, sheet_rows[g].group) == 0)
                sheet_row(&sheet_screens[k], name, &sheet_rows[i], s);
    }
    sheet_screen_rows[k] = sheet_count;
    printf("alphaville: glyph sheet: %d rows of the %s\n", sheet_count, k == 0 ? "HUD" : "menus");
    if (sheet_screen_done[0] && sheet_screen_done[1])
        sheet_write();
}

static const char sheet_head[] =
    "<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
    "<title>Alphaville: text=vector shapes beside the game's sprites</title>\n<style>\n"
    ":root{color-scheme:light dark;--bg:#fafafa;--fg:#1a1a1a;--muted:#5a5a5a;--line:#d8d8d8;--card:#fff;--hi:#fff4c2}\n"
    "@media (prefers-color-scheme:dark){:root{--bg:#161616;--fg:#e8e8e8;--muted:#a0a0a0;--line:#333;--card:#1f1f1f;"
    "--hi:#3a3412}}\n"
    "body{margin:0;padding:16px 20px 80px;background:var(--bg);color:var(--fg);font:14px/1.45 system-ui,sans-serif}\n"
    "h1{font-size:20px;margin:0 0 6px}h2{font-size:17px;margin:28px 0 4px;border-bottom:1px solid var(--line)}\n"
    "h3{font-size:15px;margin:20px 0 6px}h3 small{color:var(--muted);font-weight:normal}\n"
    "p{margin:4px 0;max-width:62em}.muted{color:var(--muted)}nav a{margin-right:10px;white-space:nowrap}\n"
    "a{color:inherit}\n"
    ".bar{position:sticky;top:0;z-index:2;background:var(--bg);padding:8px 0;border-bottom:1px solid var(--line);"
    "display:flex;gap:12px;align-items:center;flex-wrap:wrap}\n"
    "button{font:inherit;padding:4px 12px;cursor:pointer}\n"
    "#out{width:100%;height:8em;font:12px/1.4 ui-monospace,monospace;margin-top:6px}\n"
    ".row{display:grid;grid-template-columns:15em 1fr;gap:4px 14px;padding:8px;margin:4px 0;background:var(--card);"
    "border:1px solid var(--line);border-radius:4px}\n"
    ".row.on{background:var(--hi)}\n"
    ".mark{display:flex;gap:6px;align-items:flex-start;cursor:pointer;word-break:break-all}\n"
    ".mark code{font:12px/1.4 ui-monospace,monospace}\n"
    ".pics{display:flex;gap:10px;flex-wrap:wrap;align-items:flex-start}\n"
    ".pics img{image-rendering:pixelated;image-rendering:crisp-edges;display:block}\n"
    ".num{grid-column:2;color:var(--muted);font:12px/1.4 ui-monospace,monospace}\n"
    ".note{grid-column:2;font:inherit;padding:3px 6px;max-width:40em}\n"
    ".key{display:inline-block;width:10px;height:10px;vertical-align:middle;margin:0 3px 0 8px}\n"
    "</style></head><body>\n";

static const char sheet_script[] =
    "<script>\n"
    "(function(){\n"
    "var rows=[].slice.call(document.querySelectorAll('.row'));\n"
    "var count=document.getElementById('count'),out=document.getElementById('out'),said=document.getElementById('said');\n"
    "function update(){var n=0;rows.forEach(function(r){var on=r.querySelector('input[type=checkbox]').checked;"
    "r.classList.toggle('on',on);if(on)n++;});count.textContent=n+' marked';}\n"
    "rows.forEach(function(r){r.querySelector('input[type=checkbox]').addEventListener('change',update);"
    "r.querySelector('.note').addEventListener('input',function(e){if(e.target.value.trim())"
    "r.querySelector('input[type=checkbox]').checked=true;update();});});\n"
    "function marked(){var lines=[];rows.forEach(function(r){if(!r.querySelector('input[type=checkbox]').checked)"
    "return;var n=r.querySelector('.note').value.trim();lines.push(r.getAttribute('data-id')+(n?' | '+n:''));});"
    "return lines;}\n"
    "function fallback(text){out.hidden=false;out.value=text;out.focus();out.select();var ok=false;"
    "try{ok=document.execCommand('copy');}catch(e){}"
    "said.textContent=ok?'Copied.':'Select the text below and copy it.';}\n"
    "document.getElementById('copy').addEventListener('click',function(){var lines=marked();"
    "var text=lines.length?lines.join('\\n')+'\\n':'';if(!text){said.textContent='Nothing marked.';return;}"
    "out.hidden=false;out.value=text;"
    "if(navigator.clipboard&&navigator.clipboard.writeText){navigator.clipboard.writeText(text).then(function(){"
    "said.textContent='Copied '+lines.length+' rows.';},function(){fallback(text);});}else fallback(text);});\n"
    "document.getElementById('clear').addEventListener('click',function(){rows.forEach(function(r){"
    "r.querySelector('input[type=checkbox]').checked=false;});update();});\n"
    "update();\n"
    "})();\n"
    "</script>\n";

static void sheet_write(void)
{
    SheetText t = { 0, 0, 0 };
    int k;

    text_add(&t, sheet_head, sizeof sheet_head - 1);
    text_printf(&t,
                "<h1>text=vector: the shapes beside the game's sprites</h1>\n"
                "<p>%d shapes: %d of the flight's HUD, %d of the menus' fonts. Each row: the game's sprite "
                "(its texels from video memory, in its palette's colour), the shape as Alphaville draws it, "
                "and the two over one another "
                "(<span class=\"key\" style=\"background:#f0f\"></span>the game's "
                "<span class=\"key\" style=\"background:#0f0\"></span>ours "
                "<span class=\"key\" style=\"background:#fff;outline:1px solid #888\"></span>both), "
                "at the same whole scale (xN), the part's rectangle black in a lighter margin of a texel.</p>\n"
                "<p class=\"muted\">The numbers, in texels: the part of the page (u,v w x h); the game's ink "
                "(its texels at least half as bright as the shape's colour) and ours (pixels at least half "
                "covered); the place offset, ours less the game's at each side (left, top, right, bottom); "
                "and the ink overhang, how far any of our ink reaches past the part's rectangle.</p>\n"
                "<p class=\"muted\">Mark a row (a note marks it too), then copy the marked rows' ids and notes "
                "as plain text.</p>\n",
                sheet_screen_rows[0] + sheet_screen_rows[1], sheet_screen_rows[0], sheet_screen_rows[1]);
    text_str(&t, "<div class=\"bar\"><button id=\"copy\" type=\"button\">Copy marked</button>"
                 "<button id=\"clear\" type=\"button\">Clear marks</button><span id=\"count\"></span>"
                 "<span id=\"said\" class=\"muted\"></span>"
                 "<nav><a href=\"#hud\">HUD</a><a href=\"#menu\">Menus</a></nav></div>\n"
                 "<textarea id=\"out\" hidden readonly></textarea>\n");
    for (k = 0; k < 2; k++)
    {
        text_printf(&t, "<h2 id=\"%s\">%s <small class=\"muted\">(%d)</small></h2>\n", k == 0 ? "hud" : "menu",
                    k == 0 ? "The flight's HUD (page at 576,256)" : "The menus' fonts (page at 448,0)",
                    sheet_screen_rows[k]);
        if (sheet_screens[k].text)
            text_add(&t, sheet_screens[k].text, sheet_screens[k].len);
    }
    text_add(&t, sheet_script, sizeof sheet_script - 1);
    text_str(&t, "</body></html>\n");

    if (t.text && fwrite(t.text, 1, t.len, sheet_file) == t.len && fclose(sheet_file) == 0)
        printf("alphaville: glyph sheet: %d rows of the HUD and %d of the menus written to %s (%lu bytes)\n",
               sheet_screen_rows[0], sheet_screen_rows[1], sheet_path, (unsigned long)t.len);
    else
        printf("alphaville: glyph sheet: could not write %s\n", sheet_path);
    sheet_file = NULL;
    sheet_written = 1;
    free(t.text);
    alphaville_develop_quit_soon();
}

void alphaville_glyph_sheet_end(void)
{
    if (!sheet_file || sheet_written)
        return;
    printf("alphaville: glyph sheet: not written: %s not given\n",
           !sheet_screen_done[0] && !sheet_screen_done[1] ? "the HUD's and the menus' shapes"
           : !sheet_screen_done[0]                       ? "the HUD's shapes"
                                                         : "the menus' shapes");
    fclose(sheet_file);
    sheet_file = NULL;
}
