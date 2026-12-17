/* What Ace Combat 2 gives the platform (src/platform/game.h): what is the
   game's registered with the platform, its options, what it loads from the
   disc and its run. */
#include <stddef.h>
#include <stdio.h>

#include "../platform/disc.h"
#include "../platform/game.h"
#include "../platform/input.h"
#include "../platform/overlay.h"
#include "../platform/trace.h"

#include "assets.h"
#include "cheats.h"
#include "config.h"
#include "controls.h"
#include "extras.h"
#include "frame_report.h"
#include "memory.h"
#include "programs.h"
#include "release.h"
#include "trace_groups.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

/* The releases the port plays (release.h), as the platform knows a disc:
   Ace Combat 2's volume (every release's), the release's program, which
   SYSTEM.CNF names, and the volume's date for the two Japanese releases. */
static AlphavilleDiscInfo game_discs[ALPHAVILLE_DISC_RELEASES];

/* The settings menu's groups, in its order (docs/settings.md), then the
   Extras (extras_menu.cpp). */
static const char *const game_kinds[] = { "Graphics", "Sound", "Controls", "Debug", "Extras" };

/* The motion trace's groups and display lists (trace_groups.h), by the
   names tools/motion.py reads. */
static const AlphavilleTraceName game_trace_names[] = {
    { ALPHAVILLE_TRACE_SKY, "sky" },
    { ALPHAVILLE_TRACE_GROUND, "ground" },
    { ALPHAVILLE_TRACE_BUILDINGS, "buildings" },
    { ALPHAVILLE_TRACE_OBJECTS, "objects" },
    { ALPHAVILLE_TRACE_PLAYER, "player" },
    { ALPHAVILLE_TRACE_HUD, "hud" },
    { ALPHAVILLE_TRACE_EFFECTS, "effects" },
    { ALPHAVILLE_TRACE_LIST + 1, "sky" },
    { ALPHAVILLE_TRACE_LIST + 2, "text" },
    { ALPHAVILLE_TRACE_LIST + 3, "world" },
};

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

void alphaville_game_register(void)
{
    int i;

    for (i = 0; i < alphaville_release_count && i < ALPHAVILLE_DISC_RELEASES; i++)
    {
        const AlphavilleRelease *release = &alphaville_releases[i];
        AlphavilleDiscInfo disc = { "Ace Combat 2", release->name, "ACECOMBAT2", release->boot, release->date };
        game_discs[i] = disc;
    }
    alphaville_disc_expect(game_discs, i);
    alphaville_config_register();
    alphaville_controls_register();
    alphaville_overlay_kinds(game_kinds, COUNT(game_kinds));
    alphaville_extras_menu_register();
    alphaville_overlay_tab("Cheats", alphaville_cheats_menu);
    alphaville_trace_names(game_trace_names, COUNT(game_trace_names));
#ifdef ALPHAVILLE_DEVELOPMENT
    /* --press and --script (develop.c) */
    alphaville_input_scripted(alphaville_develop_pad, alphaville_develop_pressed);
#endif
}

const char *alphaville_game_options(void)
{
#ifdef ALPHAVILLE_DEVELOPMENT
    return "  --mission N    (development build) start mission N, 1 to 33 in the\n"
           "                 order of the game's FREE MISSION list\n"
           "  --fly          (development build) with --mission: straight into\n"
           "                 the flight, without the briefing and the menus\n"
           "  --finish won|lost[:S]  (development build) end every flight so once\n"
           "                 flown S seconds (5); F7 and F8 end one now\n"
           "  --press BUTTON:S[,...]  (development build) press the controller's\n"
           "                 button (as controls.cfg names it) every S seconds\n"
           "  --script FILE  (development build) press buttons at the times FILE\n"
           "                 gives (docs/release.md)\n"
           "  --shots DIR[:S]  (development build) write the frame shown to DIR\n"
           "                 every S seconds (1)\n"
           "  --window WxH   (development build) the window's size at the start\n"
           "  --gpudump FILE[:S]  (development build) write what the game sends\n"
           "                 the GPU to FILE, as a GPU dump, at S seconds (0)\n"
           "  --models-polygons  (development build) with vertices=native, the\n"
           "                 models still the game's polygons, the ground meshes\n"
           "  --effects-polygons  (development build) with vertices=native, the\n"
           "                 effects still the game's polygons, lines and tiles\n"
           "  --fast         (development build) run as fast as the computer can,\n"
           "                 hidden and silent, on the game's own time\n"
           "  --quit S       (development build) quit once the game has run S\n"
           "                 seconds\n"
           "  --frame-report S  every S seconds a line of what the frames cost\n"
           "                 (times, draw calls) in Alphaville.log\n";
#else
    return "  --frame-report S  every S seconds a line of what the frames cost\n"
           "                 (times, draw calls) in Alphaville.log\n";
#endif
}

int alphaville_game_args(int argc, char **argv)
{
    if (!alphaville_frame_report_args(argc, argv))
        return 0;
#ifdef ALPHAVILLE_DEVELOPMENT
    return alphaville_develop_args(argc, argv);
#else
    return 1;
#endif
}

void alphaville_game_window(int *width, int *height)
{
#ifdef ALPHAVILLE_DEVELOPMENT
    if (alphaville_develop_window_w)
    {
        *width = alphaville_develop_window_w;
        *height = alphaville_develop_window_h;
    }
#else
    (void)width;
    (void)height;
#endif
}

int alphaville_game_load(void)
{
    alphaville_release_choose(alphaville_disc_release());
    printf("alphaville: release %s (%s), %s, %d frames a second\n", alphaville_release->tag,
           alphaville_release->name, alphaville_release->boot, alphaville_release_vblanks());
    return alphaville_load_assets();
}

void alphaville_game_key(int key, char down)
{
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_keys(key, down);
#else
    (void)key;
    (void)down;
#endif
}

void alphaville_game_run(void)
{
    alphaville_memory_init();
    alphaville_run_programs();
}
