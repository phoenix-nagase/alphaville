#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>
#include <PsyX/PsyX_audio.h>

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
   cell and model given, so it changes between two frames. */
int alphaville_shading_pixel;
/* distance=far or farther: with vertices=native, the ground, the map's
   objects, the aircraft and the effects drawn 2 or 4 times as far out as
   the console draws them, the fog with them
   (src/game/replace/dat00/flt_main_distance.inc); console (the default):
   1, the console's distances. Read once a scene drawn. */
int alphaville_distance_scale = 1;

/* --- The settings and their changes during play --------------------------

   Each setting's values, the first its default, and how a change takes
   effect: between two frames (FRAME), at a step of the game's (STEP: the
   logic's, at a frame of the flight that begins one), or at the next start
   (RESTART). A value the table does not list is the default, as it has
   always been read. The apply functions read the values in effect
   (setting_is) and may run at any frame, at the start too. */

static void apply_geometry(void);
static void apply_view(void);
static void apply_lines(void);
static void apply_sprites(void);
static void apply_model(void);
static void apply_framerate(void);
static void apply_logic(void);
static void apply_filtering(void);
static void apply_edges(void);
static void apply_dither(void);
static void apply_trace(void);
static void apply_resample(void);

static const AlphavilleSettingInfo settings_table[] = {
    { "vertices", "Graphics", { "native", "precise", "console" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "How the 3D is drawn. native: the GPU draws the ground, the models and the effects in 3D, "
      "as a modern game does. precise: the game's own polygons, between the console's pixels. "
      "console: the game's polygons at whole pixels of 320x240, wobbling as on the console." },
    { "textures", "Graphics", { "perspective", "console" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "How textures lie on polygons. perspective: as on a surface seen at an angle. console: "
      "across the screen, as the console draws them, sliding and bending on large polygons up "
      "close (vertices=native then draws as precise)." },
    { "filtering", "Graphics", { "console", "smooth" }, ALPHAVILLE_SETTING_FRAME, apply_filtering,
      "The 3D's textures with vertices=native. console: each texel a square. smooth: the four "
      "texels about each pixel blended (bilinear filtering), none taken from outside the polygon's "
      "own part of the texture." },
    { "far", "Graphics", { "smooth", "console" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "Textures drawn smaller than they are, with vertices=native. smooth: each pixel the average "
      "of the texels it covers, and the ground one picture at every distance. console: the nearest "
      "texel, and the game's half-size copies far." },
    { "depth", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "With vertices=native, what is drawn in 3D is drawn by its depth: the nearer of two things "
      "shows. off: the game's order alone, as on the console." },
    { "shading", "Graphics", { "pixel", "console" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "What the game shades at a polygon's corners, with vertices=native. pixel: the sun's light "
      "on your aircraft seen from behind and the ground's fade into the haze worked out at every "
      "pixel. console: at the corners and a face at a time, as the console does." },
    { "edges", "Graphics", { "smooth", "console" }, ALPHAVILLE_SETTING_FRAME, apply_edges,
      "smooth: every polygon's edges anti-aliased (four samples a pixel). console: each pixel "
      "drawn whole, which gives a slower GPU a few milliseconds a frame back." },
    { "dither", "Graphics", { "console", "off" }, ALPHAVILLE_SETTING_FRAME, apply_dither,
      "console: shaded polygons drawn with the console's 4x4 dither pattern. off: drawn plain." },
    { "lines", "Graphics", { "thin", "console" }, ALPHAVILLE_SETTING_FRAME, apply_lines,
      "The HUD's lines in the flight. thin: half a console's pixel wide, at the window's "
      "resolution. console: a console's pixel wide." },
    { "sprites", "Graphics", { "sharp", "console" }, ALPHAVILLE_SETTING_FRAME, apply_sprites,
      "The HUD's text and pictures and the menus', in a window that is not a whole number of "
      "times the console's 320x240. sharp: every texel the same width, the pixels between two "
      "blended. console: the nearest texel, some a pixel wider than others." },
    { "widescreen", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_view,
      "on: the flight fills the window, whatever its shape, with more of the world at the sides "
      "(or above and below). off: the console's 4:3, with black bars." },
    { "hud", "Graphics", { "center", "edges" }, ALPHAVILLE_SETTING_FRAME, apply_view,
      "In a window that is not 4:3: edges puts the HUD's corners (fuel, radar, map, damage, "
      "missiles, time) in the window's corners; center keeps the whole HUD around the console's "
      "320x240." },
    { "model", "Graphics", { "original", "replay" }, ALPHAVILLE_SETTING_FRAME, apply_model,
      "The player's aircraft seen from behind it. original: the game's model for that view, with "
      "moving control surfaces, but no faces below or ahead of it. replay: its whole model, as the "
      "replays draw it, complete from every side." },
    { "framerate", "Graphics", { "console", "display" }, ALPHAVILLE_SETTING_STEP, apply_framerate,
      "The flight's frames. console: one for each of the game's, 30 a second. display: as many "
      "as the display shows, drawn between the game's, whose logic keeps its 30 a second." },
    { "logic", "Graphics", { "console", "display" }, ALPHAVILLE_SETTING_STEP, apply_logic,
      "In the works: the flight's logic stepped once for each frame the display shows, not 30 "
      "times a second, the controls read for every frame." },
    { "distance", "Gameplay", { "console", "far", "farther" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "How far out the world is drawn, with vertices=native. console: as the console draws it, the "
      "ground to 17 cells and aircraft to half that. far: twice as far, the haze moved back with "
      "it. farther: four times. You see targets sooner, so it changes the game's balance; farther "
      "takes a faster computer." },
    { "resample", "Sound", { "console", "sinc", "linear" }, ALPHAVILLE_SETTING_FRAME, apply_resample,
      "How the sounds are played at their pitch, and the music taken to the output's rate. "
      "console: as the console's sound chip does, its highs soft. sinc: clear to the top of "
      "each sound, nothing added above it. linear: as before 0.5, brighter, with a harsh edge "
      "(aliasing) on high sounds." },
    { "trace", "Extras", { "off", "on" }, ALPHAVILLE_SETTING_FRAME, apply_trace,
      "on: the last frames drawn kept for F9 to write to a file, to find what moves unevenly." },
};

#define SETTINGS_TABLE ((int)(sizeof(settings_table) / sizeof(settings_table[0])))

/* The values in effect, one of each setting's listed values. */
static const char *settings_applied[SETTINGS_TABLE];

int alphaville_settings_count(void)
{
    return SETTINGS_TABLE;
}

const AlphavilleSettingInfo *alphaville_settings_info(int i)
{
    return i >= 0 && i < SETTINGS_TABLE ? &settings_table[i] : NULL;
}

static int settings_index(const char *key)
{
    int i;

    for (i = 0; i < SETTINGS_TABLE; i++)
        if (strcmp(settings_table[i].key, key) == 0)
            return i;
    return -1;
}

const AlphavilleSettingInfo *alphaville_settings_find(const char *key)
{
    return alphaville_settings_info(settings_index(key));
}

/* The listed value v is, or the default. */
static const char *settings_listed(const AlphavilleSettingInfo *s, const char *v)
{
    int i;

    for (i = 0; v && i < ALPHAVILLE_SETTING_VALUES && s->values[i]; i++)
        if (strcmp(s->values[i], v) == 0)
            return s->values[i];
    return s->values[0];
}

const char *alphaville_setting_saved(const AlphavilleSettingInfo *s)
{
    return settings_listed(s, alphaville_setting(s->key));
}

const char *alphaville_setting_applied(const AlphavilleSettingInfo *s)
{
    int i = (int)(s - settings_table);

    return settings_applied[i] ? settings_applied[i] : alphaville_setting_saved(s);
}

int alphaville_setting_waits(const AlphavilleSettingInfo *s)
{
    return strcmp(alphaville_setting_saved(s), alphaville_setting_applied(s)) != 0;
}

/* Whether the setting's value in effect is v. */
static int setting_is(const char *key, const char *v)
{
    return strcmp(settings_applied[settings_index(key)], v) == 0;
}

int alphaville_setting_change(const char *key, const char *value)
{
    const AlphavilleSettingInfo *s = alphaville_settings_find(key);
    int i;

    if (!s)
        return 0;
    for (i = 0; i < ALPHAVILLE_SETTING_VALUES && s->values[i]; i++)
        if (strcmp(s->values[i], value) == 0)
            break;
    if (i == ALPHAVILLE_SETTING_VALUES || !s->values[i])
        return 0;
    if (strcmp(alphaville_setting_saved(s), value) == 0)
        return 1;
    printf("alphaville: setting: %s=%s%s\n", key, value,
           s->when == ALPHAVILLE_SETTING_RESTART ? " (after a restart)" : "");
    return alphaville_setting_set(key, value);
}

const char *alphaville_setting_cycle(const char *key)
{
    const AlphavilleSettingInfo *s = alphaville_settings_find(key);
    const char *now;
    int i;

    if (!s)
        return NULL;
    now = alphaville_setting_saved(s);
    for (i = 0; s->values[i] != now; i++)
        ;
    i++;
    if (i == ALPHAVILLE_SETTING_VALUES || !s->values[i])
        i = 0;
    alphaville_setting_change(key, s->values[i]);
    return s->values[i];
}

/* The settings of one kind of change that wait, put in effect: their
   values first, then each apply function once. */
static void settings_apply_when(int when)
{
    void (*apply[SETTINGS_TABLE])(void);
    int n = 0;
    int i, j;

    for (i = 0; i < SETTINGS_TABLE; i++)
    {
        const AlphavilleSettingInfo *s = &settings_table[i];

        if (s->when != when || !alphaville_setting_waits(s))
            continue;
        settings_applied[i] = alphaville_setting_saved(s);
        printf("alphaville: setting: %s=%s in effect\n", s->key, settings_applied[i]);
        for (j = 0; j < n && apply[j] != s->apply; j++)
            ;
        if (j == n)
            apply[n++] = s->apply;
    }
    for (j = 0; j < n; j++)
        apply[j]();
}

void alphaville_settings_frame(void)
{
    settings_apply_when(ALPHAVILLE_SETTING_FRAME);
}

void alphaville_settings_step(void)
{
    settings_apply_when(ALPHAVILLE_SETTING_STEP);
}

int alphaville_settings_step_waits(void)
{
    int i;

    for (i = 0; i < SETTINGS_TABLE; i++)
        if (settings_table[i].when == ALPHAVILLE_SETTING_STEP && alphaville_setting_waits(&settings_table[i]))
            return 1;
    return 0;
}

static void apply_geometry(void)
{
    /* vertices=console: polygons at the whole pixels the game gives, as the
       console draws them; anything else, where they were projected. */
    PsyX_Subpixel_Enable(!setting_is("vertices", "console"));
    alphaville_vertices_between = !setting_is("vertices", "console");
    alphaville_vertices_native = setting_is("vertices", "native") && !setting_is("textures", "console");
    alphaville_far_smooth = alphaville_vertices_native && setting_is("far", "smooth");
    PsyX_Mesh_SetAverage(alphaville_far_smooth);
    alphaville_depth_on = alphaville_vertices_native && setting_is("depth", "on");
    alphaville_shading_pixel = alphaville_vertices_native && setting_is("shading", "pixel");
    alphaville_distance_scale = !alphaville_vertices_native ? 1
                                : setting_is("distance", "farther") ? 4 : setting_is("distance", "far") ? 2 : 1;
    /* textures=console: textures drawn across the screen, as the console
       draws them; anything else, in perspective (with precise vertices). */
    PsyX_Subpixel_Perspective(!setting_is("textures", "console"));
}

static void apply_view(void)
{
    /* widescreen=off: the flight at the console's 4:3 too. hud=edges: the
       HUD's corners at the wide view's sides; anything else, the whole HUD
       in the middle, as on the console. Read each frame (view.c). */
    alphaville_view_init(setting_is("widescreen", "on"), setting_is("hud", "edges"));
}

static void apply_lines(void)
{
    /* lines=console: the HUD's lines a console's pixel wide; anything
       else, thin. */
    alphaville_view_lines(setting_is("lines", "thin"));
}

static void apply_sprites(void)
{
    /* sprites=console: the 2D's textures the nearest texel; anything else,
       sharp at every scale (PsyX_SetSharp2D), which at a whole scale is the
       nearest. */
    PsyX_SetSharp2D(setting_is("sprites", "sharp"));
}

static void apply_model(void)
{
    alphaville_model_replay = setting_is("model", "replay");
}

static void apply_framerate(void)
{
    alphaville_framerate_display = setting_is("framerate", "display");
}

static void apply_logic(void)
{
    alphaville_logic_display = setting_is("logic", "display");
}

static void apply_filtering(void)
{
    /* filtering=smooth: the meshes' textures filtered, each within its own
       polygon's part of the texture; anything else, the console's nearest
       texel. */
    PsyX_Mesh_SetFilter(setting_is("filtering", "smooth"));
}

static void apply_edges(void)
{
    /* edges=console: one sample a pixel of the screen's render target;
       anything else (smooth, the default), four. The target is made again
       at the next frame. */
    PsyX_SetScreenSamples(setting_is("edges", "console") ? 1 : 4);
}

static void apply_dither(void)
{
    /* dither=off: shaded polygons plain; anything else, the console's
       pattern on them. */
    PsyX_SetDither(setting_is("dither", "console"));
}

static void apply_trace(void)
{
    /* trace=on: the last frames drawn kept for F9 (trace.c). */
    alphaville_trace_apply(setting_is("trace", "on"));
}

static void apply_resample(void)
{
    /* resample=sinc or linear: PsyCross's windowed sinc or linear; anything
       else, the console's Gaussian interpolation and the CD's zigzag. */
    PsyX_SPU_SetResample(setting_is("resample", "sinc")     ? PSYX_SPU_RESAMPLE_SINC
                         : setting_is("resample", "linear") ? PSYX_SPU_RESAMPLE_LINEAR
                                                            : PSYX_SPU_RESAMPLE_CONSOLE);
}

void alphaville_settings_apply(void)
{
    void (*apply[SETTINGS_TABLE])(void);
    int n = 0;
    int i, j;

    for (i = 0; i < SETTINGS_TABLE; i++)
    {
        settings_applied[i] = alphaville_setting_saved(&settings_table[i]);
        for (j = 0; j < n && apply[j] != settings_table[i].apply; j++)
            ;
        if (j == n)
            apply[n++] = settings_table[i].apply;
    }
    for (j = 0; j < n; j++)
        apply[j]();
}
