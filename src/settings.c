#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>

#include "prefs.h"
#include "settings.h"
#include "trace.h"
#include "view.h"

#define SETTINGS_FILE "alphaville.cfg"
#define SETTINGS_MAX 64
#define SETTINGS_LINE 4200 /* a disc's path and its key */

static char *settings_lines[SETTINGS_MAX];
static int settings_count;
static int settings_loaded;

/* A copy of s (strdup is not in C99, and MSVC warns of it). */
static char *settings_copy(const char *s)
{
    size_t n = strlen(s) + 1;
    char *c = malloc(n);

    if (c)
        memcpy(c, s, n);
    return c;
}

/* Reads the file once; a missing file is no settings. */
static void settings_load(void)
{
    char *path;
    char line[SETTINGS_LINE];
    FILE *f;

    if (settings_loaded)
        return;
    settings_loaded = 1;

    path = alphaville_prefs_path(SETTINGS_FILE);
    if (!path)
        return;
    f = fopen(path, "r");
    free(path);
    if (!f)
        return;

    while (settings_count < SETTINGS_MAX && fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] && (settings_lines[settings_count] = settings_copy(line)) != NULL)
            settings_count++;
    }
    fclose(f);
}

/* The line that sets key, or -1. */
static int settings_find(const char *key)
{
    size_t n = strlen(key);
    int i;

    for (i = 0; i < settings_count; i++)
    {
        if (strncmp(settings_lines[i], key, n) == 0 && settings_lines[i][n] == '=')
            return i;
    }
    return -1;
}

const char *alphaville_setting(const char *key)
{
    int i;

    settings_load();
    i = settings_find(key);
    return i < 0 ? NULL : settings_lines[i] + strlen(key) + 1;
}

int alphaville_setting_set(const char *key, const char *value)
{
    size_t len = strlen(key) + strlen(value) + 2;
    char *line;
    char *path;
    FILE *f;
    int i;

    settings_load();
    line = malloc(len);
    if (!line)
        return 0;
    snprintf(line, len, "%s=%s", key, value);

    i = settings_find(key);
    if (i >= 0)
    {
        free(settings_lines[i]);
        settings_lines[i] = line;
    }
    else if (settings_count < SETTINGS_MAX)
    {
        settings_lines[settings_count++] = line;
    }
    else
    {
        free(line);
        return 0;
    }

    path = alphaville_prefs_path(SETTINGS_FILE);
    if (!path)
        return 0;
    f = fopen(path, "w");
    free(path);
    if (!f)
        return 0;
    for (i = 0; i < settings_count; i++)
        fprintf(f, "%s\n", settings_lines[i]);
    fclose(f);
    alphaville_prefs_sync();
    return 1;
}

/* model=replay: the player's aircraft behind it from its whole model
   (src/game/replace/dat00/flt_main.c); anything else, the game's own. */
int alphaville_model_replay;

/* framerate=display: the flight drawn at the display's rate, frames between
   the game's (src/game/replace/dat00/flt_main.c); anything else, one frame
   for each of the game's, 30 a second, as on the console. */
int alphaville_framerate_display;

/* logic=display: the flight's logic stepped once a frame the display shows,
   by the clock (src/game/clock.h, src/game/replace/dat00/flt_main.c);
   anything else, the game's 30 steps a second. */
int alphaville_logic_display;
/* vertices=native (the default): the ground given to PsyCross as meshes, in
   3D (src/game/replace/dat00/flt_main_ground.inc); precise or console, as
   the game's polygons. Meshes are drawn in perspective, so textures=console
   keeps the polygons too. */
int alphaville_vertices_native;
/* vertices=native or precise: what is drawn is placed between the
   console's pixels (the HUD's target boxes with it, hud_targets.c). */
int alphaville_vertices_between;
/* far=smooth (the default): with vertices=native, the ground's far faces
   keep the whole picture of their texture, and PsyCross averages a mesh's
   texture where it is drawn smaller than it is; console: the game's
   half-size copies far, and the nearest texel
   (src/game/replace/dat00/flt_main_ground.inc). */
int alphaville_far_smooth;
/* depth=on (the default): with vertices=native, the meshes are drawn by
   their depths (PsyX_Mesh_Depth; flt_main_ground.inc's ground_depth_mode);
   off: in the game's order alone. */
int alphaville_depth_on;
/* shading=pixel (the default): with vertices=native, what the game shades
   at a polygon's corners is worked out at each pixel: the sun's light on
   the player's aircraft seen from behind (flt_main_models.inc) and the
   ground's fade into the fog (flt_main_ground.inc), where PsyCross can
   (PsyX_Mesh_ShadingAvailable, asked when a frame is drawn); console: at
   the corners and by the palettes, as the game's. Read anew for every
   face given, so it may change at any frame. */
int alphaville_shading_pixel;

void alphaville_settings_apply(void)
{
    const char *model = alphaville_setting("model");
    const char *framerate = alphaville_setting("framerate");
    const char *logic = alphaville_setting("logic");

    const char *vertices = alphaville_setting("vertices");
    const char *textures = alphaville_setting("textures");
    const char *widescreen = alphaville_setting("widescreen");
    const char *hud = alphaville_setting("hud");
    const char *trace = alphaville_setting("trace");
    const char *far_textures = alphaville_setting("far");
    const char *depth = alphaville_setting("depth");
    const char *filtering = alphaville_setting("filtering");
    const char *edges = alphaville_setting("edges");
    const char *dither = alphaville_setting("dither");
    const char *lines = alphaville_setting("lines");
    const char *shading = alphaville_setting("shading");

    /* vertices=console: polygons at the whole pixels the game gives, as the
       console draws them; anything else, where they were projected. */
    PsyX_Subpixel_Enable(!(vertices && strcmp(vertices, "console") == 0));
    alphaville_vertices_between = !(vertices && strcmp(vertices, "console") == 0);
    alphaville_vertices_native = !(vertices && (strcmp(vertices, "console") == 0 || strcmp(vertices, "precise") == 0)) &&
                                 !(textures && strcmp(textures, "console") == 0);
    alphaville_far_smooth = alphaville_vertices_native && !(far_textures && strcmp(far_textures, "console") == 0);
    PsyX_Mesh_SetAverage(alphaville_far_smooth);
    alphaville_depth_on = alphaville_vertices_native && !(depth && strcmp(depth, "off") == 0);
    alphaville_shading_pixel = alphaville_vertices_native && !(shading && strcmp(shading, "console") == 0);
    /* textures=console: textures drawn across the screen, as the console
       draws them; anything else, in perspective (with precise vertices). */
    PsyX_Subpixel_Perspective(!(textures && strcmp(textures, "console") == 0));
    /* widescreen=off: the flight at the console's 4:3 too. hud=edges: the
       HUD's corners at the wide view's sides; anything else, the whole HUD
       in the middle, as on the console. */
    alphaville_view_init(!(widescreen && strcmp(widescreen, "off") == 0),
                         hud && strcmp(hud, "edges") == 0);
    /* lines=console: the HUD's lines a console's pixel wide; anything
       else, thin. */
    alphaville_view_lines(!(lines && strcmp(lines, "console") == 0));
    alphaville_model_replay = model && strcmp(model, "replay") == 0;
    alphaville_framerate_display = framerate && strcmp(framerate, "display") == 0;
    alphaville_logic_display = logic && strcmp(logic, "display") == 0;
    /* filtering=smooth: the meshes' textures filtered, each within its own
       polygon's part of the texture; anything else, the console's nearest
       texel. */
    PsyX_Mesh_SetFilter(filtering && strcmp(filtering, "smooth") == 0);
    /* edges=console: one sample a pixel of the screen's render target;
       anything else (smooth, the default), four. */
    PsyX_SetScreenSamples(edges && strcmp(edges, "console") == 0 ? 1 : 4);
    /* dither=off: shaded polygons plain; anything else, the console's
       pattern on them. */
    PsyX_SetDither(!(dither && strcmp(dither, "off") == 0));
    /* trace=on: the last frames drawn kept for F9 (trace.c). */
    alphaville_trace_apply(trace && strcmp(trace, "on") == 0);
}
