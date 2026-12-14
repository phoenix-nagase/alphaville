#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>
#include <PsyX/PsyX_audio.h>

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
   mipmapping: far=console is mipmapping=off, else farbits=8 is 8. */
static const struct
{
    const char *old;
    const char *now;
} settings_renamed[] = {
    { "textures=perspective", "perspective=on" },
    { "textures=console", "perspective=off" },
    { "filtering=smooth", "bilinear=on" },
    { "filtering=console", "bilinear=off" },
    { "far=smooth", "mipmapping=16" },
    { "far=console", "mipmapping=off" },
    { "farbits=16", "mipmapping=16" },
    { "farbits=8", "mipmapping=8" },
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
               far and farbits lines: far=console (off) wins, then 8 */
            if (strcmp(now, "framerate=deltatime") == 0 || strcmp(now, "mipmapping=off") == 0 ||
                (strcmp(now, "mipmapping=8") == 0 && strcmp(settings_lines[at], "mipmapping=off") != 0))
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
static void apply_dither(void);
static void apply_sprites(void);
static void apply_resample(void);
static void apply_trace(void);
static void apply_touch(void);

static const AlphavilleSettingInfo platform_rows[] = {
    { "msaa", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_edges,
      "4x multisample anti-aliasing." },
    { "dithering", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_dither,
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

const char *alphaville_setting_saved(const AlphavilleSettingInfo *s)
{
    return settings_listed(s, alphaville_setting(s->key));
}

const char *alphaville_setting_applied(const AlphavilleSettingInfo *s)
{
    int i = settings_index(s->key);

    return i >= 0 && settings_applied[i] ? settings_applied[i] : alphaville_setting_saved(s);
}

int alphaville_setting_waits(const AlphavilleSettingInfo *s)
{
    return strcmp(alphaville_setting_saved(s), alphaville_setting_applied(s)) != 0;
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

static void apply_dither(void)
{
    /* dithering=off: shaded polygons plain; anything else, the console's
       pattern on them. */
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
        settings_applied[i] = alphaville_setting_saved(settings_table[i]);
        for (j = 0; j < n && apply[j] != settings_table[i]->apply; j++)
            ;
        if (j == n)
            apply[n++] = settings_table[i]->apply;
    }
    for (j = 0; j < n; j++)
        apply[j]();
}
