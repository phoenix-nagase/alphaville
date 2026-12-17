/* The game's controls (controls.h). */
#include "../platform/input.h"
#include "controls.h"

/* The controller's buttons, by their bits in the record (the console's
   order), then the port's, with the original preset's bindings and what
   the game's default controls do with them. */
static const AlphavilleButton controls_buttons[] = {
    { "up", 0x0010, "Up", "dpup", "pitch down (the nose goes down); menus" },
    { "down", 0x0040, "Down", "dpdown", "pitch up; menus" },
    { "left", 0x0080, "Left", "dpleft", "roll left; menus" },
    { "right", 0x0020, "Right", "dpright", "roll right; menus" },
    { "r1", 0x0800, "W", "rightshoulder", "throttle up" },
    { "l1", 0x0400, "S", "leftshoulder", "throttle down" },
    { "l2", 0x0100, "A", "lefttrigger", "yaw left (expert controls)" },
    { "r2", 0x0200, "D", "righttrigger", "yaw right (expert controls)" },
    { "cross", 0x4000, "K, Space", "a", "machine gun; choose in menus" },
    { "circle", 0x2000, "L", "b", "missile" },
    { "triangle", 0x1000, "I", "y", "next target; back in menus" },
    { "square", 0x8000, "J", "x", "map" },
    { "select", 0x0001, "V", "back", "view" },
    { "start", 0x0008, "Return, Escape", "start", "pause; start" },
    { "l3", 0x0002, "", "leftstick", "" },
    { "r3", 0x0004, "", "rightstick", "" },
    /* The port's, not the console's (the look, controls.h). */
    { "lookback", ALPHAVILLE_LOOK_BACK, "", "", "the port's: look behind while held" },
    { "lookleft", ALPHAVILLE_LOOK_LEFT, "", "", "the port's: look left while held" },
    { "lookright", ALPHAVILLE_LOOK_RIGHT, "", "", "the port's: look right while held" },
    { "lookup", ALPHAVILLE_LOOK_UP, "", "", "the port's: look up while held" },
    { "lookdown", ALPHAVILLE_LOOK_DOWN, "", "", "the port's: look down while held" },
};

/* The throttle and the rudder the game reads from an analog joystick,
   which the port adds to any controller: more thrust and the nose to the
   right are positive. The look: right and down are positive. */
static const AlphavilleAxis controls_axes[] = {
    { "throttle", "-righty" },
    { "yaw", "rightx" },
    { "lookx", "none" },
    { "looky", "none" },
};

/* lookside, lookupdown: how far the look turns the view with its axes or
   keys all the way, in degrees, to each side and up and down. targethold:
   how long the game's next (or previous) target button is held for the
   target view, in seconds; 0, never (the button as the game has it). */
static const AlphavilleNumber controls_numbers[] = {
    { "lookside", 180, 180 },
    { "lookupdown", 90, 90 },
    { "targethold", 0, 0 },
};

#define CONTROLS_PRESET_CAMERA                                 \
    "lookx = rightx\n"                                         \
    "looky = righty\n"                                         \
    "pad.lookback = rightstick\n"                              \
    "pad.r3 = none\n"                                          \
    "pad.select = back, leftstick\n"                           \
    "pad.l3 = none\n"                                          \
    "key.lookback = Keypad 5, B\n"                             \
    "key.lookleft = Keypad 4\n"                                \
    "key.lookright = Keypad 6\n"                               \
    "key.lookup = Keypad 8\n"                                  \
    "key.lookdown = Keypad 2\n"                                \
    "targethold = 0.25\n"

/* The presets: each a list of settings over the original's (the tables'). */
static const AlphavillePreset controls_presets[] = {
    { "modern",
      "the right stick looks around, the triggers are the throttle and the\n"
      "#   shoulder buttons the rudder",
      CONTROLS_PRESET_CAMERA
      "throttle = righttrigger, -lefttrigger\n"
      "yaw = none\n"
      "pad.l1 = none\n"
      "pad.r1 = none\n"
      "pad.l2 = leftshoulder\n"
      "pad.r2 = rightshoulder\n" },
    { "original", "the console's controller as the game has it, with the\n"
      "#   right stick the throttle and the rudder",
      "" },
    { "original+camera", "the original's buttons, and the right stick looks around",
      CONTROLS_PRESET_CAMERA
      "throttle = none\n"
      "yaw = none\n" },
};

/* The settings' keys (key.SETTING): the number row's, then those with
   none until one is given them. */
static const AlphavilleHotkey controls_hotkeys[] = {
    { "framerate", "1" },
    { "vertices", "3" },
    { "perspective", "4" },
    { "bilinear", "5" },
    { "mipmapping", "6" },
    { "msaa", "7" },
    { "dithering", "8" },
    { "thinlines", "9" },
    { "widescreen", "0" },
    { "hud", "-" },
    { "model", "=" },
    { "depthbuffer", "" },
    { "pixellighting", "" },
    { "sharpbilinear", "" },
    { "drawdistance", "" },
    { "resolution", "" },
    { "upscale", "" },
    { "retarget", "" },
    { "resample", "" },
    { "trace", "" },
};

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static const AlphavilleControls controls = {
    controls_buttons,
    COUNT(controls_buttons),
    controls_axes,
    COUNT(controls_axes),
    controls_numbers,
    COUNT(controls_numbers),
    controls_presets,
    COUNT(controls_presets),
    "modern",
    controls_hotkeys,
    COUNT(controls_hotkeys),
    /* after the presets' list */
    "#   Without a preset line, the original.\n",
    /* the game's own lines, and the rumble */
    "# throttle, yaw = a game controller's axes, by SDL's names, signed and\n"
    "#   comma-separated, added; or none. Analog throttle (more is more\n"
    "#   thrust, at rest the cruising speed) and rudder (right is the nose\n"
    "#   right; the game's expert controls), as the game reads them from an\n"
    "#   analog joystick.\n"
    "# lookx, looky = the same, for the look: the view turns with them while\n"
    "#   they are moved, and back when they are let go; right and down are\n"
    "#   positive.\n"
    "# lookside, lookupdown = degrees: how far the look turns the view with\n"
    "#   its axes or keys all the way, to each side (up to 180, behind) and\n"
    "#   up and down (up to 90).\n"
    "# targethold = seconds: the game's next target button (triangle in\n"
    "#   its KEY CONFIG's defaults) held this long turns the view to the\n"
    "#   target, until it is let go; a shorter press picks the next target,\n"
    "#   as it does in the game, when it is let go. 0 for the button as the\n"
    "#   game has it.\n"
    "# rumble = on or off: the game's vibration (its KEY CONFIG has it too)\n"
    "#   on the game controller.\n",
    /* the last lines */
    "# The game's own controls menu (OPTION, KEY CONFIG) chooses what each\n"
    "# of the console's buttons does; the comments give its defaults.\n",
};

void alphaville_controls_register(void)
{
    alphaville_input_register(&controls);
}

void alphaville_input_flight(int *throttle, int *yaw)
{
    *throttle = alphaville_input_axis("throttle");
    *yaw = alphaville_input_axis("yaw");
}

void alphaville_input_look(int *x, int *y, int *back)
{
    unsigned int held = alphaville_input_held();

    *x = alphaville_input_axis("lookx");
    *y = alphaville_input_axis("looky");
    if (held & ALPHAVILLE_LOOK_LEFT)
        *x = -4096;
    if (held & ALPHAVILLE_LOOK_RIGHT)
        *x = 4096;
    if (held & ALPHAVILLE_LOOK_UP)
        *y = -4096;
    if (held & ALPHAVILLE_LOOK_DOWN)
        *y = 4096;
    *back = (held & ALPHAVILLE_LOOK_BACK) != 0;
}

void alphaville_input_look_range(int *side, int *updown)
{
    *side = (int)(alphaville_input_number("lookside") * 4096 / 360 + 0.5);
    *updown = (int)(alphaville_input_number("lookupdown") * 4096 / 360 + 0.5);
}

int alphaville_input_target_hold(void)
{
    return (int)(alphaville_input_number("targethold") * 1000 + 0.5);
}
