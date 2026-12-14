/* The flight's wide view (docs/architecture.md, "Widescreen"): with the
   widescreen setting, the flight and the demo fill a window of any shape:
   wider than 4:3, with columns past the console's sides; taller, with rows
   above and below at the console's width. The game culls what it projects
   past the wider edges; the other screens keep the console's 4:3, with
   black bars. */
#ifndef ALPHAVILLE_VIEW_H
#define ALPHAVILLE_VIEW_H

#ifdef __cplusplus
extern "C" {
#endif

/* The screen's edges for the flight's clip masks (Bellissima's
   DISP_CLIP_LEFT, DISP_CLIP_RIGHT, DISP_CLIP_TOP and DISP_CLIP_BOTTOM,
   which the prelude maps here): 0, 320, 0 and 240, or past them by the
   wide view's margins. */
extern int alphaville_view_left;
extern int alphaville_view_right;
extern int alphaville_view_top;
extern int alphaville_view_bottom;

/* The view the flight's world is chosen for (Bellissima's MAP_VIEW_X, Y, Z,
   MAP_VIEW_YAW and MAP_VIEW_YAW_HIGH), and its band of clouds
   (SKY_BAND_QUADS and SKY_BAND_START): the console's, or as wide as the
   wide view. */
extern int alphaville_map_view_x;
extern int alphaville_map_view_y;
extern int alphaville_map_view_z;
extern int alphaville_map_view_yaw;
extern int alphaville_map_view_yaw_high;
extern int alphaville_sky_band_quads;
extern int alphaville_sky_band_start;

/* The sky's haze below the horizon, from the console's depth
   (SKY_FOG_DEPTH): deeper with the wide view, as far as the ground's far
   edge falls at its sides. */
int alphaville_sky_fog_depth(int depth);

/* The quads allocated for the band of clouds (SKY_BAND_PRIMS). */
#define ALPHAVILLE_SKY_BAND_PRIMS 16

/* The settings: wide, 1 for a wide view in the flight; hud_edges, 1 for
   the HUD's side elements at the sides of the wide view, 0 for the whole
   HUD in the middle, as on the console. */
void alphaville_view_init(int wide, int hud_edges);

/* thinlines=on (the default): in the flight and the demo the HUD's lines are
   drawn thin, at the window's resolution, rather than a console's pixel
   wide (PsyX_SetLineWidth); 0 for the console's. */
void alphaville_view_lines(int thin);

/* pictures=bilinear, scale2x: the filter (PsyX_SetPictureFilter's) the
   pictures of the title's and the briefings' screens are drawn with; 0
   for none. The flight's HUD is never filtered so. */
void alphaville_view_pictures(int filter);

/* text=bilinear, scale2x: the same filters (PsyX_SetTextFilter's) for the
   2D primitives narrower than a picture, the HUD's and the menus' text,
   numbers and marks, in the flight and in the menus; 0 for none. */
void alphaville_view_text(int filter);

/* A range of the HUD's packets kept to the edges of the wide view its side
   names (Bellissima's HUD_ANCHOR, which the prelude maps here). */
void alphaville_hud_anchor(int slot, const void *start, const void *end, int side);

/* The hangar's stat bars' panel (acsel_draw_gauges): begun once in a frame
   it is drawn, then each of its packets added; placed by the hud setting,
   at the console's length (view.c). */
void alphaville_view_panel_begin(void);
void alphaville_view_panel_add(const void *packet);

/* At each frame's end: whether the next is drawn wide, and its sides. */
void alphaville_view_frame(void);

/* Whether the menus are drawn at the display's rate now: framerate=interpolation,
   in the title's and the briefings' screens (frame.h, alphaville_frame_menus). */
int alphaville_view_menus_now(void);
/* Whether the game is in the title's and the briefings' screens. */
int alphaville_view_in_menus(void);
/* The screen the game is in: its program and, in the game's, its mode
   (Bellissima's sys_mode); a change of screen is a cut (frame.c). */
int alphaville_view_screen(void);

/* The menus in a wide view (widescreen=on, docs/architecture.md,
   "Widescreen"): the edges of what is shown of a display w by h, the
   console's 0, w, 0 and h, or past them by the wide view's margins; and a
   range of the game's packets, one of four slots, that it draws into the
   margins on purpose (a pattern that goes on there), which the 2D's cut at
   the display's edges leaves (PsyX_SetMarginPackets). */
void alphaville_view_shown(int w, int h, int *left, int *right, int *top, int *bottom);
void alphaville_view_margin_packets(int slot, const void *start, const void *end);

/* A test's counts: the frames of the menus drawn in a wide view, and the
   lines past the console's screen the margins showed (alphaville_view_margin_line
   counts one). */
extern unsigned int alphaville_view_menu_frames;
extern unsigned int alphaville_view_margin_lines;
void alphaville_view_margin_line(void);
/* The title's frames whose clouds the margins showed to the shown area's
   edges, and those where they fell short (alphaville_view_margin_clouds
   counts one of either, title_main.c). */
extern unsigned int alphaville_view_margin_clouds_reached;
extern unsigned int alphaville_view_margin_clouds_short;
void alphaville_view_margin_clouds(int reached);

/* What the frame being drawn is drawn with: the view's width and height in
   the console's pixels (320x240 at 4:3), whether the HUD's corners are at
   the window's (hud=edges), and the HUD's lines' width in them. */
void alphaville_view_drawn(int *width, int *height, int *anchored, float *line);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_VIEW_H */
