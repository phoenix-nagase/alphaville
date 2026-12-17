#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>
#include <PsyX/PsyX_audio.h>

#include "log.h"
#include "prefs.h"
#include "settings.h"
#include "touch.h"
#include "trace.h"

#define SETTINGS_FILE "alphaville.cfg"
#define SETTINGS_MAX 64
#define SETTINGS_LINE 4200 /* a disc's path and its key */

static char *settings_lines[SETTINGS_MAX];
static int settings_count;
static int settings_loaded;
/* alphaville.cfg was there at the start without a preset line: an older
   release's (settings_load) */
static int settings_before_presets;

/* A copy of s (strdup is not in C99, and MSVC warns of it). */
static char *settings_copy(const char *s)
{
    size_t n = strlen(s) + 1;
    char *c = malloc(n);

    if (c)
        memcpy(c, s, n);
    return c;
}

/* The names before 1.0 (0.7 and earlier): a line of an older alphaville.cfg
   read as the setting it was renamed to, and written back under its new name.
   framerate and logic are one setting now: logic=display is
   framerate=deltatime, whatever the framerate line says (settings_load);
   logic=console is left to framerate's line. far and farbits are one too,
   mipmapping: far=console is mipmapping=console, else on. 1.0's
   mipmapping values 16 and 8 (the far copies' bits a channel) are on; its
   off, the game's own far textures, is console where the file's preset is
   console (settings_load), else the new off, the nearest texel. */
static const struct
{
    const char *old;
    const char *now;
} settings_renamed[] = {
    { "textures=perspective", "perspective=on" },
    { "textures=console", "perspective=off" },
    { "filtering=smooth", "bilinear=on" },
    { "filtering=console", "bilinear=off" },
    { "far=smooth", "mipmapping=on" },
    { "far=console", "mipmapping=console" },
    { "farbits=16", "mipmapping=on" },
    { "farbits=8", "mipmapping=on" },
    { "mipmapping=16", "mipmapping=on" },
    { "mipmapping=8", "mipmapping=on" },
    { "depth=on", "depthbuffer=on" },
    { "depth=off", "depthbuffer=off" },
    { "shading=pixel", "pixellighting=on" },
    { "shading=console", "pixellighting=off" },
    { "edges=smooth", "msaa=on" },
    { "edges=console", "msaa=off" },
    { "dither=console", "dithering=on" },
    { "dither=off", "dithering=off" },
    { "lines=thin", "thinlines=on" },
    { "lines=console", "thinlines=off" },
    { "sprites=sharp", "sharpbilinear=on" },
    { "sprites=console", "sharpbilinear=off" },
    { "framerate=display", "framerate=interpolation" },
    { "framerate=console", "framerate=console" },
    { "logic=display", "framerate=deltatime" },
    { "distance=console", "drawdistance=console" },
    { "distance=far", "drawdistance=far" },
    { "distance=farther", "drawdistance=farther" },
    { "pictures=console", "pictures=nearest" },
    { "pictures=smooth", "pictures=bilinear" },
    { "text=console", "text=nearest" },
    { "text=smooth", "text=bilinear" },
    { "movies=console", "movies=nearest" },
    { "movies=smooth", "movies=bilinear" },
    { "movies=cubic", "movies=bicubic" },
    { "resample=console", "resample=gaussian" },
};

/* line, or the renamed setting's line it stands for. */
static const char *settings_rename(const char *line)
{
    size_t i;

    for (i = 0; i < sizeof(settings_renamed) / sizeof(settings_renamed[0]); i++)
    {
        if (strcmp(line, settings_renamed[i].old) == 0)
            return settings_renamed[i].now;
    }
    return line;
}

/* The defaults before 1.0 where 1.0's (each setting's first value, the
   modern preset's) are others: a file of an older release, which has no
   preset line, has these where it has no line of its own, so that it keeps
   every value it had. */
static const char *const settings_before_defaults[] = {
    "dithering=on", "pictures=nearest", "text=nearest", "movies=nearest",
    "hud=center", "framerate=console", "drawdistance=console", "retarget=original",
};

static int settings_find(const char *key);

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
        const char *now = settings_rename(line);
        int at = strncmp(now, "framerate=", 10) == 0    ? settings_find("framerate")
                 : strncmp(now, "mipmapping=", 11) == 0 ? settings_find("mipmapping")
                                                        : -1;

        if (at >= 0)
        {
            /* an older file's framerate and logic lines: deltatime wins; its
               far and farbits lines: far=console wins */
            if (strcmp(now, "framerate=deltatime") == 0 || strcmp(now, "mipmapping=console") == 0)
            {
                char *copy = settings_copy(now);

                if (copy)
                {
                    free(settings_lines[at]);
                    settings_lines[at] = copy;
                }
            }
            continue;
        }
        if (line[0] && (settings_lines[settings_count] = settings_copy(now)) != NULL)
            settings_count++;
    }
    fclose(f);

    /* 1.0's mipmapping=off, the game's own far textures, under its console
       preset: console (the preset's now); a file written since has no such
       pair, the preset being custom where mipmapping is off */
    {
        const int preset = settings_find(ALPHAVILLE_SETTING_PRESET), mip = settings_find("mipmapping");

        if (preset >= 0 && mip >= 0 && strcmp(settings_lines[preset], "preset=console") == 0 &&
            strcmp(settings_lines[mip], "mipmapping=off") == 0)
        {
            char *copy = settings_copy("mipmapping=console");

            if (copy)
            {
                free(settings_lines[mip]);
                settings_lines[mip] = copy;
            }
        }
    }

    if (settings_find(ALPHAVILLE_SETTING_PRESET) < 0)
    {
        size_t i;

        settings_before_presets = 1;
        printf("alphaville: setting: alphaville.cfg from before presets: its values kept\n");
        for (i = 0; i < sizeof(settings_before_defaults) / sizeof(settings_before_defaults[0]); i++)
        {
            const char *before = settings_before_defaults[i];
            char key[32];

            snprintf(key, sizeof key, "%.*s", (int)strcspn(before, "="), before);
            if (settings_find(key) < 0 && settings_count < SETTINGS_MAX &&
                (settings_lines[settings_count] = settings_copy(before)) != NULL)
                settings_count++;
        }
    }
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

/* Sets key's line, without writing the file; 0 when there is no room. */
static int settings_put(const char *key, const char *value)
{
    size_t len = strlen(key) + strlen(value) + 2;
    char *line;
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
    return 1;
}

static void settings_put_preset(void);

/* Writes the file: its lines, the preset's as the settings have it. */
static int settings_write(void)
{
    char *path;
    FILE *f;
    int i;

    settings_put_preset();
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

int alphaville_setting_set(const char *key, const char *value)
{
    return settings_put(key, value) && settings_write();
}

/* --- The settings and their changes during play --------------------------

   Each setting's values, the first its default, and how a change takes
   effect: between two frames (FRAME), at a step of the game's (STEP: the
   logic's, at a frame of the flight that begins one), or at the next start
   (RESTART). A value the table does not list is the default, as it has
   always been read. The apply functions read the values in effect
   (alphaville_setting_is) and may run at any frame, at the start too.

   The table is the game's rows (alphaville_settings_register) with the
   platform's own among them: those below, which change only what the
   platform and PsyCross do. */

static void apply_edges(void);
static void apply_resolution(void);
static void apply_dither(void);
static void apply_sprites(void);
static void apply_resample(void);
static void apply_trace(void);
static void apply_touch(void);

static const AlphavilleSettingInfo platform_rows[] = {
    { "resolution", "Graphics", { "100", "75", "50", "25", "console" }, ALPHAVILLE_SETTING_FRAME, apply_resolution,
      "Rendering resolution, as a percentage of the window. Lower is faster on a weak GPU. "
      "console: the PSX's own. Never lower than the PSX's 240 lines." },
    { "upscale", "Graphics", { "sharp", "nearest", "bilinear" }, ALPHAVILLE_SETTING_FRAME, apply_resolution,
      "How a resolution below 100 is scaled to the window. sharp: even pixels, soft edges. "
      "nearest: blocky. bilinear: smooth." },
    { "msaa", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_edges,
      "4x multisample anti-aliasing." },
    { "dithering", "Graphics", { "off", "on" }, ALPHAVILLE_SETTING_FRAME, apply_dither,
      "on: PSX 4x4 dither pattern." },
    { "sharpbilinear", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_sprites,
      "Sharp bilinear scaling of 2D elements in HUD and menu." },
    { "resample", "Sound", { "gaussian", "sinc", "linear" }, ALPHAVILLE_SETTING_FRAME, apply_resample,
      "gaussian: PSX original." },
    { "trace", "Debug", { "off", "on" }, ALPHAVILLE_SETTING_FRAME, apply_trace,
      "on: the last frames drawn kept for F9 to write to a file." },
    { "touch", "Controls", { "auto", "always", "off" }, ALPHAVILLE_SETTING_FRAME, apply_touch,
      "On-screen controller. auto: hide when controller detected." },
    { "touchlayout", "Controls", { "right", "left" }, ALPHAVILLE_SETTING_FRAME, apply_touch,
      "Touch control face button position." },
    { "touchsize", "Controls", { "medium", "small", "large" }, ALPHAVILLE_SETTING_FRAME, apply_touch,
      "Touch control size." },
    { "touchopacity", "Controls", { "50", "25", "75", "100" }, ALPHAVILLE_SETTING_FRAME, apply_touch,
      "Touch control opacity." },
};

#define PLATFORM_ROWS ((int)(sizeof(platform_rows) / sizeof(platform_rows[0])))

/* The table: the game's rows and the platform's, in the menu's order. */
#define SETTINGS_ROWS 64

static const AlphavilleSettingInfo *settings_table[SETTINGS_ROWS];
static int settings_rows;
static int settings_built;

/* The values in effect, one of each setting's listed values. */
static const char *settings_applied[SETTINGS_ROWS];

static const AlphavilleSettingInfo *platform_row(const char *key)
{
    int i;

    for (i = 0; i < PLATFORM_ROWS; i++)
        if (strcmp(platform_rows[i].key, key) == 0)
            return &platform_rows[i];
    return NULL;
}

static void settings_add(const AlphavilleSettingInfo *s)
{
    int i;

    for (i = 0; i < settings_rows; i++)
        if (strcmp(settings_table[i]->key, s->key) == 0)
            return;
    /* every row has its description, which the menu shows under the cursor */
    if (!s->help)
        alphaville_error("setting %s has no description", s->key);
    if (settings_rows < SETTINGS_ROWS)
        settings_table[settings_rows++] = s;
}

void alphaville_settings_register(const AlphavilleSettingInfo *rows, int count)
{
    int i;

    settings_rows = 0;
    for (i = 0; rows && i < count; i++)
    {
        const AlphavilleSettingInfo *s = rows[i].kind ? &rows[i] : platform_row(rows[i].key);

        if (s)
            settings_add(s);
    }
    for (i = 0; i < PLATFORM_ROWS; i++)
        settings_add(&platform_rows[i]);
    for (i = 0; i < SETTINGS_ROWS; i++)
        settings_applied[i] = NULL;
    settings_built = 1;
}

/* The platform's rows alone, when no game registered its own. */
static void settings_build(void)
{
    if (!settings_built)
        alphaville_settings_register(NULL, 0);
}

int alphaville_settings_count(void)
{
    settings_build();
    return settings_rows;
}

const AlphavilleSettingInfo *alphaville_settings_info(int i)
{
    settings_build();
    return i >= 0 && i < settings_rows ? settings_table[i] : NULL;
}

static int settings_index(const char *key)
{
    int i;

    settings_build();
    for (i = 0; i < settings_rows; i++)
        if (strcmp(settings_table[i]->key, key) == 0)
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

/* --- The presets ----------------------------------------------------------

   The preset's row has no value of its own: it shows the preset whose
   values the settings have, saved or in effect, and choosing one sets
   them (alphaville_setting_change). */

static const AlphavilleSettingPreset *settings_preset_list;
static int settings_preset_count;
static void (*settings_controls_choose)(const char *controls);

void alphaville_settings_presets(const AlphavilleSettingPreset *presets, int count)
{
    settings_preset_list = presets;
    settings_preset_count = presets ? count : 0;
}

void alphaville_settings_controls(void (*choose)(const char *controls))
{
    settings_controls_choose = choose;
}

static int settings_is_preset(const AlphavilleSettingInfo *s)
{
    return strcmp(s->key, ALPHAVILLE_SETTING_PRESET) == 0;
}

/* A preset's line "key=value": its setting (NULL for a key the table does
   not have, or a value it does not list) and value. */
static const AlphavilleSettingInfo *settings_preset_line(const char *line, const char **value)
{
    const AlphavilleSettingInfo *s;
    char key[32];

    snprintf(key, sizeof key, "%.*s", (int)strcspn(line, "="), line);
    *value = line + strcspn(line, "=");
    if (**value)
        (*value)++;
    s = alphaville_settings_find(key);
    return s && strcmp(settings_listed(s, *value), *value) == 0 ? s : NULL;
}

/* The preset row's value: the preset whose values the settings have, saved
   or in effect, or ALPHAVILLE_SETTING_CUSTOM. */
static const char *settings_preset_value(const AlphavilleSettingInfo *row, int applied)
{
    int p, i;

    for (p = 0; p < settings_preset_count; p++)
    {
        const char *const *line = settings_preset_list[p].values;

        for (; *line; line++)
        {
            const char *value;
            const AlphavilleSettingInfo *s = settings_preset_line(*line, &value);

            if (s && strcmp(applied ? alphaville_setting_applied(s) : alphaville_setting_saved(s), value) != 0)
                break;
        }
        if (*line)
            continue;
        /* the row's own string: a menu tells the value chosen by it */
        for (i = 0; i < ALPHAVILLE_SETTING_VALUES && row->values[i]; i++)
            if (strcmp(row->values[i], settings_preset_list[p].name) == 0)
                return row->values[i];
    }
    return ALPHAVILLE_SETTING_CUSTOM;
}

/* The preset's line of the file as the settings have it, without writing
   it: when the game has presets and the row. */
static void settings_put_preset(void)
{
    const AlphavilleSettingInfo *row;
    const char *now, *line;

    if (!settings_preset_count || !(row = alphaville_settings_find(ALPHAVILLE_SETTING_PRESET)))
        return;
    now = settings_preset_value(row, 0);
    line = alphaville_setting(ALPHAVILLE_SETTING_PRESET);
    if (!line || strcmp(line, now) != 0)
        settings_put(ALPHAVILLE_SETTING_PRESET, now);
}

/* A preset chosen: its settings saved, once, and its controls chosen. */
static int settings_preset_choose(const AlphavilleSettingInfo *row, const char *name)
{
    const AlphavilleSettingPreset *preset = NULL;
    const char *const *line;
    int p;

    for (p = 0; p < settings_preset_count && !preset; p++)
        if (strcmp(settings_preset_list[p].name, name) == 0)
            preset = &settings_preset_list[p];
    if (!preset)
        return 0;
    if (strcmp(settings_preset_value(row, 0), name) != 0)
    {
        printf("alphaville: setting: %s=%s\n", row->key, name);
        for (line = preset->values; *line; line++)
        {
            const char *value;
            const AlphavilleSettingInfo *s = settings_preset_line(*line, &value);

            if (!s || strcmp(alphaville_setting_saved(s), value) == 0)
                continue;
            printf("alphaville: setting: %s=%s%s\n", s->key, value,
                   s->when == ALPHAVILLE_SETTING_RESTART ? " (after a restart)" : "");
            settings_put(s->key, value);
        }
        if (!settings_write())
            return 0;
    }
    /* chosen again, the controls too: they may have been changed since */
    if (preset->controls && settings_controls_choose)
        settings_controls_choose(preset->controls);
    return 1;
}

const char *alphaville_setting_saved(const AlphavilleSettingInfo *s)
{
    if (settings_is_preset(s))
        return settings_preset_value(s, 0);
    return settings_listed(s, alphaville_setting(s->key));
}

const char *alphaville_setting_applied(const AlphavilleSettingInfo *s)
{
    int i;

    if (settings_is_preset(s))
        return settings_preset_value(s, 1);
    i = settings_index(s->key);
    return i >= 0 && settings_applied[i] ? settings_applied[i] : alphaville_setting_saved(s);
}

int alphaville_setting_waits(const AlphavilleSettingInfo *s)
{
    /* the preset's row is the others' values: nothing of its own waits */
    return !settings_is_preset(s) && strcmp(alphaville_setting_saved(s), alphaville_setting_applied(s)) != 0;
}

int alphaville_setting_is(const char *key, const char *value)
{
    const AlphavilleSettingInfo *s = alphaville_settings_find(key);

    return s && strcmp(alphaville_setting_applied(s), value) == 0;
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
    if (settings_is_preset(s))
        return settings_preset_choose(s, value);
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
    /* the value after now's; after one not listed (the preset's custom),
       the first */
    for (i = 0; i < ALPHAVILLE_SETTING_VALUES && s->values[i] && s->values[i] != now; i++)
        ;
    i = i < ALPHAVILLE_SETTING_VALUES && s->values[i] ? i + 1 : 0;
    if (i == ALPHAVILLE_SETTING_VALUES || !s->values[i])
        i = 0;
    alphaville_setting_change(key, s->values[i]);
    return s->values[i];
}

/* The settings of one kind of change that wait, put in effect: their
   values first, then each apply function once. */
static void settings_apply_when(int when)
{
    void (*apply[SETTINGS_ROWS])(void);
    int n = 0;
    int i, j;

    settings_build();
    for (i = 0; i < settings_rows; i++)
    {
        const AlphavilleSettingInfo *s = settings_table[i];

        if (s->when != when || !alphaville_setting_waits(s))
            continue;
        settings_applied[i] = alphaville_setting_saved(s);
        printf("alphaville: setting: %s=%s in effect\n", s->key, settings_applied[i]);
        for (j = 0; j < n && apply[j] != s->apply; j++)
            ;
        if (j == n && s->apply)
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

    settings_build();
    for (i = 0; i < settings_rows; i++)
        if (settings_table[i]->when == ALPHAVILLE_SETTING_STEP && alphaville_setting_waits(settings_table[i]))
            return 1;
    return 0;
}

static void apply_edges(void)
{
    /* msaa=off: one sample a pixel of the screen's render target;
       anything else (smooth, the default), four. The target is made again
       at the next frame. */
    PsyX_SetScreenSamples(alphaville_setting_is("msaa", "off") ? 1 : 4);
}

static void apply_resolution(void)
{
    /* resolution=100 (the default): the screen drawn at the window's
       pixels; 75, 50 or 25: that share of them each way, never fewer rows
       than the console's 240; console: the console's own. upscale: how it
       is shown in the window (PsyX_SetScreenUpscale). The target is made
       again at the next frame. */
    const char *const shares[] = { "100", "75", "50", "25" };
    int i, percent = 0;

    for (i = 0; i < 4; i++)
        if (alphaville_setting_is("resolution", shares[i]))
            percent = atoi(shares[i]);
    PsyX_SetScreenResolution(alphaville_setting_is("resolution", "console") ? 0 : percent ? percent : 100);
    PsyX_SetScreenUpscale(alphaville_setting_is("upscale", "nearest")    ? PSYX_UPSCALE_NEAREST
                          : alphaville_setting_is("upscale", "bilinear") ? PSYX_UPSCALE_BILINEAR
                                                                         : PSYX_UPSCALE_SHARP);
}

static void apply_dither(void)
{
    /* dithering=on: the console's pattern on shaded polygons; off (the
       default), plain. */
    PsyX_SetDither(alphaville_setting_is("dithering", "on"));
}

static void apply_sprites(void)
{
    /* sharpbilinear=off: the 2D's textures the nearest texel; anything else,
       sharp at every scale (PsyX_SetSharp2D), which at a whole scale is the
       nearest. */
    PsyX_SetSharp2D(alphaville_setting_is("sharpbilinear", "on"));
}

static void apply_resample(void)
{
    /* resample=sinc or linear: PsyCross's windowed sinc or linear; anything
       else, the console's Gaussian interpolation and the CD's zigzag. */
    PsyX_SPU_SetResample(alphaville_setting_is("resample", "sinc")     ? PSYX_SPU_RESAMPLE_SINC
                         : alphaville_setting_is("resample", "linear") ? PSYX_SPU_RESAMPLE_LINEAR
                                                                       : PSYX_SPU_RESAMPLE_CONSOLE);
}

static void apply_trace(void)
{
    /* trace=on: the last frames drawn kept for F9 (trace.c). */
    alphaville_trace_apply(alphaville_setting_is("trace", "on"));
}

static void apply_touch(void)
{
    /* the touch controls (touch.h): their four settings at once */
    alphaville_touch_settings(alphaville_setting_is("touch", "off")      ? ALPHAVILLE_TOUCH_OFF
                              : alphaville_setting_is("touch", "always") ? ALPHAVILLE_TOUCH_ALWAYS
                                                                         : ALPHAVILLE_TOUCH_AUTO,
                              alphaville_setting_is("touchlayout", "left"),
                              alphaville_setting_is("touchsize", "small")   ? 0.8f
                              : alphaville_setting_is("touchsize", "large") ? 1.2f
                                                                            : 1.0f,
                              alphaville_setting_is("touchopacity", "25")    ? 0.25f
                              : alphaville_setting_is("touchopacity", "75")  ? 0.75f
                              : alphaville_setting_is("touchopacity", "100") ? 1.0f
                                                                             : 0.5f);
}

void alphaville_settings_apply(void)
{
    void (*apply[SETTINGS_ROWS])(void);
    int n = 0;
    int i, j;

    settings_build();
    for (i = 0; i < settings_rows; i++)
    {
        if (settings_is_preset(settings_table[i]))
            continue;
        settings_applied[i] = alphaville_setting_saved(settings_table[i]);
        for (j = 0; j < n && apply[j] != settings_table[i]->apply; j++)
            ;
        if (j == n && settings_table[i]->apply)
            apply[n++] = settings_table[i]->apply;
    }
    for (j = 0; j < n; j++)
        apply[j]();

    /* the preset's line as the settings have it: a new file's, or an older
       release's written back with its own values and the preset they make
       (custom unless they are one's) */
    if (settings_preset_count && alphaville_settings_find(ALPHAVILLE_SETTING_PRESET))
    {
        const char *line = alphaville_setting(ALPHAVILLE_SETTING_PRESET);

        if (!line || strcmp(line, alphaville_setting_saved(alphaville_settings_find(ALPHAVILLE_SETTING_PRESET))) != 0)
            settings_write();
    }
}
