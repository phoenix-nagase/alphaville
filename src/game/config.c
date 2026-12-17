/* The game's settings (config.h): its rows of alphaville.cfg's table, and
   what they set. */
#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>

#include "../platform/settings.h"
#include "config.h"
#include "view.h"

/* model=replay: the player's aircraft behind it from its whole model
   (src/game/replace/dat00/flt_main.c); anything else, the game's own. */
int alphaville_model_replay;

/* framerate=interpolation: the flight drawn at the display's rate, frames between
   the game's (src/game/replace/dat00/flt_main.c); anything else, one frame
   for each of the game's, 30 a second, as on the console. */
int alphaville_framerate_display;

/* framerate=deltatime: the flight's logic stepped once a frame the display shows,
   by the clock (src/game/clock.h, src/game/replace/dat00/flt_main.c);
   anything else, the game's 30 steps a second. */
int alphaville_logic_display;
/* vertices=native (the default): the ground given to PsyCross as meshes, in
   3D (src/game/replace/dat00/flt_main_ground.inc); precise or console, as
   the game's polygons. Meshes are drawn in perspective, so perspective=off
   keeps the polygons too. */
int alphaville_vertices_native;
/* vertices=native or precise: what is drawn is placed between the
   console's pixels (the HUD's target boxes with it, hud_targets.c). */
int alphaville_vertices_between;
/* mipmapping (with vertices=native; docs/settings.md): on (the default), the
   ground's far faces keep the whole picture of their texture and PsyCross
   mipmaps a mesh's texture where it is drawn smaller than it is
   (PsyX_Mesh_SetAverage); off, the whole picture and the nearest texel at
   every distance; console, the game's half-size copies far and the nearest
   texel (src/game/replace/dat00/flt_main_ground.inc). alphaville_far_whole:
   the whole picture. */
int alphaville_far_whole;
/* depthbuffer=on (the default): with vertices=native, the meshes are drawn by
   their depths (PsyX_Mesh_Depth; flt_main_ground.inc's ground_depth_mode);
   off: in the game's order alone. */
int alphaville_depth_on;
/* pixellighting=on (the default): with vertices=native, what the game shades
   at a polygon's corners is worked out at each pixel: the sun's light on
   the player's aircraft seen from behind (flt_main_models.inc) and the
   ground's fade into the fog (flt_main_ground.inc), where PsyCross can
   (PsyX_Mesh_ShadingAvailable, asked when a frame is drawn); console: at
   the corners and by the palettes, as the game's. Read anew for every
   cell and model given, so it changes between two frames. */
int alphaville_shading_pixel;
/* drawdistance=far (the default) or farther: with vertices=native, the
   ground, the map's objects, the aircraft and the effects drawn 2 or 4
   times as far out as the console draws them, the fog with them
   (src/game/replace/dat00/flt_main_distance.inc); console: 1, the
   console's distances. Read once a scene drawn; 1 until the settings are
   applied at the start. */
int alphaville_distance_scale = 1;
/* retarget=manual (the default): the game never takes a live target from
   the player; it drops one only when it is destroyed or the HUD can no
   longer show it (src/game/replace/dat00/hud_targets.c,
   hud_update_targets); original and auto: the game's own rule, which also
   drops a target off the screen for a second while an enemy is on it. The screen, in a
   wide view: original, the console's share of the view (145/160 of its
   half-width, 105/120 of its half-height); auto and manual, the whole
   view but 15 pixels at each side. Read each time the HUD picks; the
   game's rule until the settings are applied at the start. */
int alphaville_retarget_manual;
int alphaville_retarget_original = 1;

/* The game's rows of the settings' table (src/platform/settings.h), in the
   menu's order, the platform's placed among them. */

static void apply_geometry(void);
static void apply_view(void);
static void apply_lines(void);
static void apply_text(void);
static void apply_pictures(void);
static void apply_movies(void);
static void apply_model(void);
static void apply_framerate(void);
static void apply_filtering(void);
static void apply_retarget(void);

static const AlphavilleSettingInfo config_rows[] = {
    { ALPHAVILLE_SETTING_PRESET, "Graphics", { "modern", "console" }, ALPHAVILLE_SETTING_FRAME, NULL,
      "modern: recommended settings for best modern experience. console: original PSX style" },
    { "vertices", "Graphics", { "native", "precise", "console" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "native: accurate 3D vertices. precise: adjusted console logic. console: PSX accurate "
      "vertex wobble." },
    { "perspective", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "Perspective-correct textures." },
    { "bilinear", "Graphics", { "off", "on" }, ALPHAVILLE_SETTING_FRAME, apply_filtering,
      "Bilinear texture filtering." },
    { "mipmapping", "Graphics", { "on", "off", "console" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "enable mipmapping" },
    { "depthbuffer", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "on: proper 3D draw order. off: original game behavior" },
    { "pixellighting", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "Per-pixel lighting. on: smooth lighting. off: per-poly lighting." },
    ALPHAVILLE_SETTING_PLATFORM("resolution"),
    ALPHAVILLE_SETTING_PLATFORM("upscale"),
    ALPHAVILLE_SETTING_PLATFORM("msaa"),
    ALPHAVILLE_SETTING_PLATFORM("dithering"),
    { "thinlines", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_lines,
      "Makes the HUD sharper, good for high resolutions." },
    ALPHAVILLE_SETTING_PLATFORM("sharpbilinear"),
    { "pictures", "Graphics", { "scale2x", "nearest", "bilinear" }, ALPHAVILLE_SETTING_FRAME, apply_pictures,
      "Scaling filter for pictures in the menu." },
    { "text", "Graphics", { "scale2x", "nearest", "bilinear" }, ALPHAVILLE_SETTING_FRAME, apply_text,
      "Scaling filter for text in HUD and menu." },
    { "movies", "Graphics", { "bicubic", "nearest", "bilinear" }, ALPHAVILLE_SETTING_FRAME, apply_movies,
      "Scaling filter for FMVs." },
    { "widescreen", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_view,
      "Dynamically fills the window dimensions. Should work at ultrawide ratios." },
    { "hud", "Graphics", { "edges", "center" }, ALPHAVILLE_SETTING_FRAME, apply_view,
      "Adjust HUD element anchor points. center: original 4:3 look." },
    { "model", "Graphics", { "original", "replay" }, ALPHAVILLE_SETTING_FRAME, apply_model,
      "Change the in-flight player models. Original models have missing textures in the front "
      "and underside. Replay models have missing animations and lower detail." },
    { "framerate", "Graphics", { "deltatime", "console", "interpolation" }, ALPHAVILLE_SETTING_STEP, apply_framerate,
      "Original game logic runs at 30hz. Deltatime adjusts game logic to run at screen refresh "
      "rate while maintaining old behavior. Tested up to 240hz." },
    { "drawdistance", "Graphics", { "far", "farther", "console" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "far: 2x, farther: 4x" },
    { "retarget", "Graphics", { "manual", "original", "auto" }, ALPHAVILLE_SETTING_FRAME, apply_retarget,
      "auto: targets are selected automatically. original is like auto, but has a smaller "
      "bounding box, accurate to the PSX original. manual: like modern AC games." },
    ALPHAVILLE_SETTING_PLATFORM("resample"),
    ALPHAVILLE_SETTING_PLATFORM("touch"),
    ALPHAVILLE_SETTING_PLATFORM("touchlayout"),
    ALPHAVILLE_SETTING_PLATFORM("touchsize"),
    ALPHAVILLE_SETTING_PLATFORM("touchopacity"),
    ALPHAVILLE_SETTING_PLATFORM("trace"),
};

/* The presets (docs/settings.md): modern, each setting's default, and the
   console's picture and behaviour; each with controls.cfg's preset of its
   kind (src/game/controls.c). */
static const char *const preset_modern[] = {
    "vertices=native", "perspective=on", "bilinear=off", "mipmapping=on", "depthbuffer=on",
    "pixellighting=on", "msaa=on", "dithering=off", "thinlines=on", "sharpbilinear=on",
    "pictures=scale2x", "text=scale2x", "movies=bicubic", "widescreen=on", "hud=edges",
    "model=original", "framerate=deltatime", "drawdistance=far", "retarget=manual", "resample=gaussian",
    NULL,
};

static const char *const preset_console[] = {
    "vertices=console", "perspective=off", "bilinear=off", "mipmapping=console", "depthbuffer=off",
    "pixellighting=off", "msaa=off", "dithering=on", "thinlines=off", "sharpbilinear=off",
    "pictures=nearest", "text=nearest", "movies=nearest", "widescreen=off", "hud=center",
    "model=original", "framerate=console", "drawdistance=console", "retarget=original", "resample=gaussian",
    NULL,
};

static const AlphavilleSettingPreset config_presets[] = {
    { "modern", preset_modern, "modern" },
    { "console", preset_console, "original" },
};

void alphaville_config_register(void)
{
    alphaville_settings_register(config_rows, (int)(sizeof(config_rows) / sizeof(config_rows[0])));
    alphaville_settings_presets(config_presets, (int)(sizeof(config_presets) / sizeof(config_presets[0])));
}

static void apply_geometry(void)
{
    /* vertices=console: polygons at the whole pixels the game gives, as the
       console draws them; anything else, where they were projected. */
    PsyX_Subpixel_Enable(!alphaville_setting_is("vertices", "console"));
    alphaville_vertices_between = !alphaville_setting_is("vertices", "console");
    alphaville_vertices_native =
        alphaville_setting_is("vertices", "native") && !alphaville_setting_is("perspective", "off");
    alphaville_far_whole = alphaville_vertices_native && !alphaville_setting_is("mipmapping", "console");
    PsyX_Mesh_SetAverage(alphaville_vertices_native && alphaville_setting_is("mipmapping", "on"));
    alphaville_depth_on = alphaville_vertices_native && alphaville_setting_is("depthbuffer", "on");
    alphaville_shading_pixel = alphaville_vertices_native && alphaville_setting_is("pixellighting", "on");
    alphaville_distance_scale = !alphaville_vertices_native                     ? 1
                                : alphaville_setting_is("drawdistance", "farther") ? 4
                                : alphaville_setting_is("drawdistance", "far")     ? 2
                                                                               : 1;
    /* perspective=off: textures drawn across the screen, as the console
       draws them; anything else, in perspective (with precise vertices). */
    PsyX_Subpixel_Perspective(!alphaville_setting_is("perspective", "off"));
}

static void apply_view(void)
{
    /* widescreen=off: the flight at the console's 4:3 too. hud=edges: the
       HUD's corners at the wide view's sides; anything else, the whole HUD
       in the middle, as on the console. Read each frame (view.c). */
    alphaville_view_init(alphaville_setting_is("widescreen", "on"), alphaville_setting_is("hud", "edges"));
}

static void apply_lines(void)
{
    /* thinlines=off: the HUD's lines a console's pixel wide; anything
       else, thin. */
    alphaville_view_lines(alphaville_setting_is("thinlines", "on"));
}

static void apply_pictures(void)
{
    /* pictures=bilinear or scale2x: the menus' pictures filtered (view.c
       gives PsyCross the filter in the menus' screens); anything else, as
       sprites draws them. */
    alphaville_view_pictures(alphaville_setting_is("pictures", "bilinear")    ? PSYX_PICTURE_SMOOTH
                             : alphaville_setting_is("pictures", "scale2x") ? PSYX_PICTURE_SCALE2X
                                                                            : 0);
}

static void apply_text(void)
{
    /* text=bilinear or scale2x: the HUD's and the menus' text, the 2D
       primitives narrower than a picture, filtered as the pictures are
       (view.c gives PsyCross the filter in the flight and the menus);
       anything else, as sprites draws them. */
    alphaville_view_text(alphaville_setting_is("text", "bilinear")    ? PSYX_PICTURE_SMOOTH
                         : alphaville_setting_is("text", "scale2x") ? PSYX_PICTURE_SCALE2X
                                                                    : 0);
}

/* PsyCross's own textures' filter, one for them all (read as they are
   drawn): with movie the movies' (movies=bilinear or cubic filtered,
   anything else the nearest pixel), set when the setting changes and
   before each movie frame; else the player's model's texture's
   (bilinear=on blended), set before each draw of it. The two are
   never drawn in one frame. */
void alphaville_custom_filter(int movie)
{
    if (movie)
        PsyX_SetRGBAFilter(alphaville_setting_is("movies", "bilinear")  ? 1
                           : alphaville_setting_is("movies", "bicubic") ? 2
                                                                      : 0);
    else
        PsyX_SetRGBAFilter(alphaville_setting_is("bilinear", "on") ? 1 : 0);
}

static void apply_movies(void)
{
    alphaville_custom_filter(1);
}

static void apply_model(void)
{
    alphaville_model_replay = alphaville_setting_is("model", "replay");
}

/* framerate: frames drawn between the game's (interpolation, and the
   menus with deltatime), and the flight's logic at the display's rate
   (deltatime). */
static void apply_framerate(void)
{
    alphaville_framerate_display = !alphaville_setting_is("framerate", "console");
    alphaville_logic_display = alphaville_setting_is("framerate", "deltatime");
}

static void apply_filtering(void)
{
    /* bilinear=on: the meshes' textures filtered, each within its own
       polygon's part of the texture; anything else, the console's nearest
       texel. */
    PsyX_Mesh_SetFilter(alphaville_setting_is("bilinear", "on"));
}

static void apply_retarget(void)
{
    alphaville_retarget_manual = alphaville_setting_is("retarget", "manual");
    alphaville_retarget_original = alphaville_setting_is("retarget", "original");
}
