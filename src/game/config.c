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
/* retarget=manual: the game never takes a live target from the player; it
   drops one only when it is destroyed or the HUD can no longer show it
   (src/game/replace/dat00/hud_targets.c, hud_update_targets); original
   (the default) and auto: the game's own rule, which also drops a target
   off the screen for a second while an enemy is on it. The screen, in a
   wide view: original, the console's share of the view (145/160 of its
   half-width, 105/120 of its half-height); auto and manual, the whole
   view but 15 pixels at each side. Read each time the HUD picks. */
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
static void apply_logic(void);
static void apply_filtering(void);
static void apply_retarget(void);

static const AlphavilleSettingInfo config_rows[] = {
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
    ALPHAVILLE_SETTING_PLATFORM("farbits"),
    { "depth", "Graphics", { "on", "off" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "With vertices=native, what is drawn in 3D is drawn by its depth: the nearer of two things "
      "shows. off: the game's order alone, as on the console." },
    { "shading", "Graphics", { "pixel", "console" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "What the game shades at a polygon's corners, with vertices=native. pixel: the sun's light "
      "on your aircraft seen from behind and the ground's fade into the haze worked out at every "
      "pixel. console: at the corners and a face at a time, as the console does." },
    ALPHAVILLE_SETTING_PLATFORM("edges"),
    ALPHAVILLE_SETTING_PLATFORM("dither"),
    { "lines", "Graphics", { "thin", "console" }, ALPHAVILLE_SETTING_FRAME, apply_lines,
      "The HUD's lines in the flight. thin: half a console's pixel wide, at the window's "
      "resolution. console: a console's pixel wide." },
    ALPHAVILLE_SETTING_PLATFORM("sprites"),
    { "pictures", "Graphics", { "console", "smooth", "scale2x" }, ALPHAVILLE_SETTING_FRAME, apply_pictures,
      "The menus' pictures (the title, the briefings, the hangar). console: their texels as squares "
      "(as sprites draws them). smooth: the texels about each pixel blended. scale2x: each texel as "
      "four quarters that fill the steps of diagonal edges, a pixel-art filter." },
    { "text", "Graphics", { "console", "smooth", "scale2x" }, ALPHAVILLE_SETTING_FRAME, apply_text,
      "The HUD's and the menus' text and numbers, and the other small 2D pieces drawn from the "
      "game's textures (marks, labels, icons), in the flight and in the menus. console: their "
      "texels as squares (as sprites draws them). smooth: the texels about each pixel blended. "
      "scale2x: each texel as four quarters that fill the steps of diagonal edges, a pixel-art "
      "filter." },
    { "movies", "Graphics", { "console", "smooth", "cubic" }, ALPHAVILLE_SETTING_FRAME, apply_movies,
      "The movies' pictures, 320x160 on the disc. console: each pixel a square. smooth: the four "
      "pixels about each of the window's blended (bilinear). cubic: the sixteen about it "
      "(Catmull-Rom), crisper than smooth." },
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
      "The flight's frames. console: one for each of the game's, 30 a second (25 in Europe). "
      "display: as many as the display shows, drawn between the game's, whose logic keeps its own." },
    { "logic", "Graphics", { "console", "display" }, ALPHAVILLE_SETTING_STEP, apply_logic,
      "In the works: the flight's logic stepped once for each frame the display shows, not 30 "
      "times a second, the controls read for every frame." },
    { "distance", "Gameplay", { "console", "far", "farther" }, ALPHAVILLE_SETTING_FRAME, apply_geometry,
      "How far out the world is drawn, with vertices=native. console: as the console draws it, the "
      "ground to 17 cells and aircraft to half that. far: twice as far, the haze moved back with "
      "it. farther: four times. You see targets sooner, so it changes the game's balance; farther "
      "takes a faster computer." },
    { "retarget", "Gameplay", { "original", "auto", "manual" }, ALPHAVILLE_SETTING_FRAME, apply_retarget,
      "How the target changes without a press of the target button. The game takes a target "
      "that is off the screen for a second while an enemy is on it, and picks that enemy. "
      "original: the screen is the console's share of the view, so a target is dropped as far "
      "from the edge, in proportion, as on the console. auto: the screen is the whole view. "
      "manual: as later Ace Combat games, the target is yours until it is destroyed; then the "
      "nearest enemy ahead is picked." },
    ALPHAVILLE_SETTING_PLATFORM("resample"),
    ALPHAVILLE_SETTING_PLATFORM("touch"),
    ALPHAVILLE_SETTING_PLATFORM("touchlayout"),
    ALPHAVILLE_SETTING_PLATFORM("touchsize"),
    ALPHAVILLE_SETTING_PLATFORM("touchopacity"),
    ALPHAVILLE_SETTING_PLATFORM("trace"),
};

void alphaville_config_register(void)
{
    alphaville_settings_register(config_rows, (int)(sizeof(config_rows) / sizeof(config_rows[0])));
}

static void apply_geometry(void)
{
    /* vertices=console: polygons at the whole pixels the game gives, as the
       console draws them; anything else, where they were projected. */
    PsyX_Subpixel_Enable(!alphaville_setting_is("vertices", "console"));
    alphaville_vertices_between = !alphaville_setting_is("vertices", "console");
    alphaville_vertices_native =
        alphaville_setting_is("vertices", "native") && !alphaville_setting_is("textures", "console");
    alphaville_far_smooth = alphaville_vertices_native && alphaville_setting_is("far", "smooth");
    PsyX_Mesh_SetAverage(alphaville_far_smooth);
    alphaville_depth_on = alphaville_vertices_native && alphaville_setting_is("depth", "on");
    alphaville_shading_pixel = alphaville_vertices_native && alphaville_setting_is("shading", "pixel");
    alphaville_distance_scale = !alphaville_vertices_native                     ? 1
                                : alphaville_setting_is("distance", "farther") ? 4
                                : alphaville_setting_is("distance", "far")     ? 2
                                                                               : 1;
    /* textures=console: textures drawn across the screen, as the console
       draws them; anything else, in perspective (with precise vertices). */
    PsyX_Subpixel_Perspective(!alphaville_setting_is("textures", "console"));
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
    /* lines=console: the HUD's lines a console's pixel wide; anything
       else, thin. */
    alphaville_view_lines(alphaville_setting_is("lines", "thin"));
}

static void apply_pictures(void)
{
    /* pictures=smooth or scale2x: the menus' pictures filtered (view.c
       gives PsyCross the filter in the menus' screens); anything else, as
       sprites draws them. */
    alphaville_view_pictures(alphaville_setting_is("pictures", "smooth")    ? PSYX_PICTURE_SMOOTH
                             : alphaville_setting_is("pictures", "scale2x") ? PSYX_PICTURE_SCALE2X
                                                                            : 0);
}

static void apply_text(void)
{
    /* text=smooth or scale2x: the HUD's and the menus' text, the 2D
       primitives narrower than a picture, filtered as the pictures are
       (view.c gives PsyCross the filter in the flight and the menus);
       anything else, as sprites draws them. */
    alphaville_view_text(alphaville_setting_is("text", "smooth")    ? PSYX_PICTURE_SMOOTH
                         : alphaville_setting_is("text", "scale2x") ? PSYX_PICTURE_SCALE2X
                                                                    : 0);
}

/* PsyCross's own textures' filter, one for them all (read as they are
   drawn): with movie the movies' (movies=smooth or cubic filtered,
   anything else the nearest pixel), set when the setting changes and
   before each movie frame; else the player's model's texture's
   (filtering=smooth blended), set before each draw of it. The two are
   never drawn in one frame. */
void alphaville_custom_filter(int movie)
{
    if (movie)
        PsyX_SetRGBAFilter(alphaville_setting_is("movies", "smooth")  ? 1
                           : alphaville_setting_is("movies", "cubic") ? 2
                                                                      : 0);
    else
        PsyX_SetRGBAFilter(alphaville_setting_is("filtering", "smooth") ? 1 : 0);
}

static void apply_movies(void)
{
    alphaville_custom_filter(1);
}

static void apply_model(void)
{
    alphaville_model_replay = alphaville_setting_is("model", "replay");
}

static void apply_framerate(void)
{
    alphaville_framerate_display = alphaville_setting_is("framerate", "display");
}

static void apply_logic(void)
{
    alphaville_logic_display = alphaville_setting_is("logic", "display");
}

static void apply_filtering(void)
{
    /* filtering=smooth: the meshes' textures filtered, each within its own
       polygon's part of the texture; anything else, the console's nearest
       texel. */
    PsyX_Mesh_SetFilter(alphaville_setting_is("filtering", "smooth"));
}

static void apply_retarget(void)
{
    alphaville_retarget_manual = alphaville_setting_is("retarget", "manual");
    alphaville_retarget_original = alphaville_setting_is("retarget", "original");
}
