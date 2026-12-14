#include <libgte.h>
#include <libgpu.h>
#include <PsyX/PsyX_public.h>

#include <math.h>
#include <stdio.h>

#include "config.h"
#include "frame.h"
#include "programs.h"
#include "view.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

#include "release.h"

/* The game program's mode (Bellissima's sys.h), the release's: 2 the title
   and its menus, 3 the briefings, the hangar and the debriefing, 4 the
   flight, 5 the demo after the title, which flies a mission too. */
#define sys_mode (*alphaville_release->dat00_part->sys_mode)

#define VIEW_TITLE 2
#define VIEW_MENU 3
#define VIEW_FLIGHT 4
#define VIEW_DEMO 5
#define VIEW_WIDTH 320
#define VIEW_HEIGHT 240

int alphaville_view_left = 0;
int alphaville_view_right = VIEW_WIDTH;
int alphaville_view_top = 0;
int alphaville_view_bottom = VIEW_HEIGHT;

/* The console's: the view's corner at (160, 120) of 384, and the ground's
   outline 0x138 and 0x180 to the sides, low and high, which is the
   corner's yaw and these slacks (in the game's 4096ths of a turn). */
#define VIEW_SCREEN 384.0
#define VIEW_HALF_H 120.0
#define VIEW_CORNER_Z 0x75E5
#define VIEW_YAW_SLACK 0x37
#define VIEW_YAW_SLACK_HIGH 0x7F
/* The widest the outline may reach: the game marks the ground it draws in
   a grid of 23 rows and 32 columns of cells, which an outline wider than
   0x1B8 runs past with the heading along x, low over the sea; this keeps a
   row to spare (the map-grid test). */
#define VIEW_YAW_MOST 0x1A8
/* 2π: M_PI is not standard C, and MSVC leaves it out. */
#define VIEW_TWO_PI 6.283185307179586

int alphaville_map_view_x = 0x311F;
int alphaville_map_view_y = 0x24D7;
int alphaville_map_view_z = VIEW_CORNER_Z;
int alphaville_map_view_yaw = 0x138;
int alphaville_map_view_yaw_high = 0x180;
int alphaville_sky_band_quads = 4;
static int sky_fog_margin;
int alphaville_sky_band_start = -0x138;

/* The cloud band's quad is 0x9C wide. */
#define SKY_QUAD_W 0x9C

/* The world chosen for a view margin columns wider at each side and rows
   rows taller above and below. */
static void view_world(int margin, int rows)
{
    const double half_w = VIEW_WIDTH / 2 + margin;
    const double half_h = VIEW_HALF_H + rows;
    const double half_most = half_w > half_h ? half_w : half_h;
    const double fit = 0x7FFF / half_most;
    double scale = VIEW_CORNER_Z / VIEW_SCREEN;
    int yaw;
    int quads;

    /* The corner, its components kept in 16 bits. */
    if (scale > fit)
        scale = fit;
    alphaville_map_view_x = (int)(half_w * scale);
    alphaville_map_view_y = (int)(half_h * scale);
    alphaville_map_view_z = (int)(VIEW_SCREEN * scale);
    if (margin == 0 && rows == 0)
    {
        alphaville_map_view_x = 0x311F;
        alphaville_map_view_y = 0x24D7;
        alphaville_map_view_z = VIEW_CORNER_Z;
    }

    /* The outline's reach to the sides, for the view's longer half: rolled,
       a tall view's height is across the ground. */
    yaw = (int)ceil(atan(half_most / VIEW_SCREEN) * 4096.0 / VIEW_TWO_PI);
    alphaville_map_view_yaw = yaw + VIEW_YAW_SLACK;
    alphaville_map_view_yaw_high = yaw + VIEW_YAW_SLACK_HIGH;
    if (margin == 0 && rows == 0)
    {
        alphaville_map_view_yaw = 0x138;
        alphaville_map_view_yaw_high = 0x180;
    }
    if (alphaville_map_view_yaw > VIEW_YAW_MOST)
        alphaville_map_view_yaw = VIEW_YAW_MOST;
    if (alphaville_map_view_yaw_high > VIEW_YAW_MOST)
        alphaville_map_view_yaw_high = VIEW_YAW_MOST;

    /* Clouds over the screen's diagonal, whatever the roll, and the band's
       scroll of up to half a quad: an even count, four on the console. */
    quads = 2 * (int)ceil((sqrt(half_w * half_w + half_h * half_h) + SKY_QUAD_W / 2) / SKY_QUAD_W);
    if (quads < 4)
        quads = 4;
    if (quads > ALPHAVILLE_SKY_BAND_PRIMS)
        quads = ALPHAVILLE_SKY_BAND_PRIMS;
    alphaville_sky_band_quads = quads;
    alphaville_sky_band_start = -(quads / 2) * SKY_QUAD_W;
    sky_fog_margin = margin;
}

int alphaville_sky_fog_depth(int depth)
{
    return depth * (VIEW_WIDTH / 2 + sky_fog_margin) / (VIEW_WIDTH / 2);
}

static int view_wide;
static int view_menus; /* the menus in a wide view */
static int view_hud_edges;
static int view_thin_lines;
/* What the frame is drawn with (alphaville_view_drawn). */
static float view_line = 1.0f;
static int view_anchored;
static int view_flight; /* the frame before was the flight's or the demo's */
/* PsyCross's anchors' slots (PsyX_Anchor_Set: 0 to 31) */
#define VIEW_ANCHOR_SLOTS 32

void alphaville_view_drawn(int *width, int *height, int *anchored, float *line)
{
    *width = alphaville_view_right - alphaville_view_left;
    *height = alphaville_view_bottom - alphaville_view_top;
    *anchored = view_anchored;
    *line = view_line;
}

static int view_pictures;
static int view_text;

void alphaville_view_pictures(int filter)
{
    view_pictures = filter;
}

void alphaville_view_text(int filter)
{
    view_text = filter;
}

void alphaville_view_lines(int thin)
{
    view_thin_lines = thin;
}

void alphaville_view_init(int wide, int hud_edges)
{
    view_wide = wide;
    view_hud_edges = hud_edges;
    /* Every screen at its shape, the console's 4:3 or the flight's wider
       one, rather than stretched to the window. */
    PsyX_SetKeepAspect(1);
}

void alphaville_view_frame(void)
{
    int margin = 0;
    int rows = 0;
    const int game = alphaville_program_running() == ALPHAVILLE_DAT00;
    const int flight = game && (sys_mode == VIEW_FLIGHT || sys_mode == VIEW_DEMO);
    const int menus = game && (sys_mode == VIEW_TITLE || sys_mode == VIEW_MENU);

    /* The flight's and the demo's world for the window's shape; the menus'
       2D at the console's proportions in the middle, what extends filling
       the margins about it, and their 3D as wide as the flight's
       (docs/architecture.md, "Widescreen"). The boot program's screens and
       the movies keep 4:3. */
    if (view_wide && (flight || menus))
    {
        PsyX_SetWideView(1);
        margin = PsyX_GetWideMargin();
        rows = PsyX_GetTallMargin();
    }
    else
    {
        PsyX_SetWideView(0);
    }
    PsyX_SetWideKeep2D(view_wide && menus);
    if (view_menus && !(view_wide && menus))
    {
        int slot;

        /* Out of the menus: the game's packets there hold other things. */
        for (slot = 0; slot < 4; slot++)
            PsyX_SetMarginPackets(slot, 0, 0);
    }
    view_menus = view_wide && menus;
    if (view_menus)
        alphaville_view_menu_frames++;
    /* framerate=interpolation: the menus' next frame kept, and drawn between
       (frame.h, alphaville_frame_menus). */
    alphaville_frame_menus(alphaville_view_menus_now());
    /* thinlines=on: the HUD's lines half a console's pixel wide, at the
       window's resolution (PsyX_SetLineWidth); the menus' as the console's. */
    view_line = view_thin_lines && flight ? 0.5f : 1.0f;
    PsyX_SetLineWidth(view_line);
    /* pictures=bilinear, scale2x: the menus' pictures filtered; text=bilinear,
       scale2x: the flight's and the menus' text. */
    PsyX_SetPictureFilter(menus ? view_pictures : 0);
    PsyX_SetTextFilter(flight || menus ? view_text : 0);
    /* The HUD's ranges are the flight's: in other screens the memory holds
       other things. Off, an anchor's range still keeps its packets out of
       a moved set (the flight's HUD middle with the look, hud_init.c, whose
       corners stay), so the ranges are cleared once the flight ends: the
       hangar's stat bars (alphaville_view_panel_begin), given the heap the
       flight's HUD had, were kept out of their set where a range was left
       and drawn at the console's place: with hud=edges, the bars of one of
       the game's two buffers in a range and the other's not, they
       flickered between the two places from frame to frame. */
    view_anchored = view_hud_edges && flight && (margin > 0 || rows > 0);
    PsyX_Anchor_Enable(view_anchored);
    if (view_flight && !flight)
    {
        int slot;

        for (slot = 0; slot < VIEW_ANCHOR_SLOTS; slot++)
            PsyX_Anchor_Set(slot, 0, 0, 0);
    }
    view_flight = flight;

#ifdef ALPHAVILLE_DEVELOPMENT
    /* --log filters: the frame's pictures, text and movie quads drawn
       filtered (pictures, text, movies; PsyCross's counts), when there are
       any. */
    if (alphaville_develop_log & ALPHAVILLE_LOG_FILTERS)
    {
        static unsigned int pictures_before, text_before, movie_before;
        const unsigned int pictures = PsyX_PictureFilterCount(), text = PsyX_TextFilterCount();
        const unsigned int movie = PsyX_RGBAFilterCount();

        if (pictures != pictures_before || text != text_before || movie != movie_before)
            printf("alphaville: filters: frame: pictures %u text %u movie %u\n", pictures - pictures_before,
                   text - text_before, movie - movie_before);
        pictures_before = pictures;
        text_before = text;
        movie_before = movie;
    }
    /* What each screen is shown with, said when it changes: the program,
       the game's mode, the display's size, the wide view's margins and
       rows, and whether its 2D keeps to the display (the menus). */
    {
        static int said = -1, said_mode, said_w, said_h, said_margin, said_rows, said_menus;
        DISPENV disp;
        int program = alphaville_program_running();

        GetDispEnv(&disp);
        if (program != said || (game && sys_mode != said_mode) || disp.disp.w != said_w || disp.disp.h != said_h ||
            margin != said_margin || rows != said_rows || view_menus != said_menus)
        {
            printf("alphaville: view: program %d mode %d display %dx%d margins %d rows %d menus %d\n", program,
                   game ? sys_mode : -1, disp.disp.w, disp.disp.h, margin, rows, view_menus);
            said = program;
            said_mode = sys_mode;
            said_w = disp.disp.w;
            said_h = disp.disp.h;
            said_margin = margin;
            said_rows = rows;
            said_menus = view_menus;
        }
    }
#endif
    alphaville_view_left = -margin;
    alphaville_view_right = VIEW_WIDTH + margin;
    alphaville_view_top = -rows;
    alphaville_view_bottom = VIEW_HEIGHT + rows;
    view_world(margin, rows);
}

int alphaville_view_in_menus(void)
{
    return alphaville_program_running() == ALPHAVILLE_DAT00 && (sys_mode == VIEW_TITLE || sys_mode == VIEW_MENU);
}

int alphaville_view_screen(void)
{
    const int program = alphaville_program_running();

    return program == ALPHAVILLE_DAT00 ? program * 256 + (sys_mode & 0xFF) : program * 256 + 0xFF;
}

int alphaville_view_menus_now(void)
{
    return alphaville_framerate_display && alphaville_view_in_menus();
}

void alphaville_view_shown(int w, int h, int *left, int *right, int *top, int *bottom)
{
    int margin = 0;
    int rows = 0;

    if (view_menus)
    {
        margin = PsyX_GetWideMargin();
        rows = PsyX_GetTallMargin();
    }
    *left = -margin;
    *right = w + margin;
    *top = -rows;
    *bottom = h + rows;
}

void alphaville_view_margin_packets(int slot, const void *start, const void *end)
{
    PsyX_SetMarginPackets(slot, start, end);
}

unsigned int alphaville_view_menu_frames;
unsigned int alphaville_view_margin_lines;

void alphaville_view_margin_line(void)
{
    alphaville_view_margin_lines++;
}

unsigned int alphaville_view_margin_clouds_reached;
unsigned int alphaville_view_margin_clouds_short;

void alphaville_view_margin_clouds(int reached)
{
    if (reached)
        alphaville_view_margin_clouds_reached++;
    else
        alphaville_view_margin_clouds_short++;
}

/* The hangar's stat bars, their frame and their labels, which the game
   draws from the console's left edge (brief_main.c, acsel_draw_gauges): placed
   as the HUD's corners are, by the hud setting, at the window's lower left
   with hud=edges and the console's with hud=center, and in either drawn as
   the console drew them, the bars neither widened to the margins nor cut
   at the display's edge (PsyX_Moved_Begin). */
void alphaville_view_panel_begin(void)
{
    const int edges = view_menus && view_hud_edges;

    PsyX_Moved_Begin(edges ? -PsyX_GetWideMargin() : 0, edges ? PsyX_GetTallMargin() : 0, 0);
}

void alphaville_view_panel_add(const void *packet)
{
    PsyX_Moved_Add(packet);
}

/* Bellissima's HUD_ANCHOR sides (its dat00/hud.h) as PsyCross's. */
#define HUD_ANCHOR_LEFT 1
#define HUD_ANCHOR_RIGHT 2
#define HUD_ANCHOR_TOP 4
#define HUD_ANCHOR_BOTTOM 8

void alphaville_hud_anchor(int slot, const void *start, const void *end, int side)
{
    int sides = 0;

    if (side & HUD_ANCHOR_LEFT)
        sides |= PSYX_ANCHOR_LEFT;
    if (side & HUD_ANCHOR_RIGHT)
        sides |= PSYX_ANCHOR_RIGHT;
    if (side & HUD_ANCHOR_TOP)
        sides |= PSYX_ANCHOR_TOP;
    if (side & HUD_ANCHOR_BOTTOM)
        sides |= PSYX_ANCHOR_BOTTOM;
    PsyX_Anchor_Set(slot, start, end, sides);
}
