/* The controls (input.h). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "input.h"
#include "prefs.h"
#include "log.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

#define INPUT_CONFIG "controls.cfg"

/* Keys or controller inputs that press one of the controller's buttons. */
#define INPUT_BINDS 4

/* A controller's input: a button, or an axis past half way, in one
   direction (sign 1 or -1). */
typedef struct
{
    int axis; /* 1 for an axis, 0 for a button */
    int index;
    int sign;
} InputPadBind;

typedef struct
{
    const char *name;
    unsigned int bit;   /* in the record's two bytes; above them the port's */
    const char *keys;  /* the defaults: SDL's key names */
    const char *pad;   /* SDL's game controller names */
    const char *about; /* what the game's default controls do with it */
    SDL_Scancode key[INPUT_BINDS];
    int key_count;
    InputPadBind padbind[INPUT_BINDS];
    int pad_count;
} InputButton;

/* The port's buttons, above the console's sixteen. */
#define INPUT_LOOK_BACK 0x10000u
#define INPUT_LOOK_LEFT 0x20000u
#define INPUT_LOOK_RIGHT 0x40000u
#define INPUT_LOOK_UP 0x80000u
#define INPUT_LOOK_DOWN 0x100000u
#define INPUT_MENU 0x200000u

/* The controller's buttons, by their bits in the record (the console's
   order), then the port's, with the original preset's bindings. */
static InputButton input_buttons[] = {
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
    /* The port's, not the console's (the look, input.h). */
    { "lookback", INPUT_LOOK_BACK, "", "", "the port's: look behind while held" },
    { "lookleft", INPUT_LOOK_LEFT, "", "", "the port's: look left while held" },
    { "lookright", INPUT_LOOK_RIGHT, "", "", "the port's: look right while held" },
    { "lookup", INPUT_LOOK_UP, "", "", "the port's: look up while held" },
    { "lookdown", INPUT_LOOK_DOWN, "", "", "the port's: look down while held" },
    /* The port's settings menu (src/platform/overlay.cpp): opened and closed by a
       press, never the game's. */
    { "menu", INPUT_MENU, "F1", "guide, misc1", "the port's: the settings menu, opened and closed" },
};

#define INPUT_BUTTONS ((int)(sizeof(input_buttons) / sizeof(input_buttons[0])))

/* Which kind of controller the game is shown. */
enum
{
    INPUT_AUTO,    /* analog while a game controller is connected */
    INPUT_DIGITAL, /* digital; a game controller's left stick moves the pad */
    INPUT_ANALOG
};

static int input_mode = INPUT_AUTO;
static SDL_GameController *input_pad;

/* In auto: the game controller was used last (a button, or a stick or
   trigger past half way), not the keyboard; so the game sees the kind of
   controller that is played with when both are there. */
static int input_pad_used;
static unsigned int input_keys_prev;
static unsigned int input_pad_prev;

/* An analog input made of the controller's axes, added: each one's value
   times its sign (1 or -1). */
#define INPUT_AXES 4

typedef struct
{
    const char *name;
    const char *pad; /* the default: SDL's axis names, signed */
    int axis[INPUT_AXES];
    int sign[INPUT_AXES];
    int count;
} InputAxis;

/* The throttle and the rudder the game reads from an analog joystick,
   which the port adds to any controller: more thrust and the nose to the
   right are positive. */
static InputAxis input_throttle = { "throttle", "-righty" };
static InputAxis input_yaw = { "yaw", "rightx" };

/* The look (input.h): right and down are positive. */
static InputAxis input_lookx = { "lookx", "none" };
static InputAxis input_looky = { "looky", "none" };

static InputAxis *const input_axes[] = { &input_throttle, &input_yaw, &input_lookx, &input_looky };

#define INPUT_AXIS_SETTINGS ((int)(sizeof(input_axes) / sizeof(input_axes[0])))

/* The settings' keys (key.SETTING): each press cycles the setting's
   values (src/platform/settings.h). */
typedef struct
{
    const char *setting;
    const char *keys; /* the defaults: SDL's key names */
    SDL_Scancode key[INPUT_BINDS];
    int key_count;
} InputHotkey;

static InputHotkey input_hotkeys[] = {
    { "framerate", "1" },
    { "logic", "2" },
    { "vertices", "3" },
    { "textures", "4" },
    { "filtering", "5" },
    { "far", "6" },
    { "edges", "7" },
    { "dither", "8" },
    { "lines", "9" },
    { "widescreen", "0" },
    { "hud", "-" },
    { "model", "=" },
    { "depth", "" },
    { "shading", "" },
    { "sprites", "" },
    { "distance", "" },
    { "resample", "" },
    { "trace", "" },
};

#define INPUT_HOTKEYS ((int)(sizeof(input_hotkeys) / sizeof(input_hotkeys[0])))

/* Whether the game is given nothing (alphaville_input_block), and the
   buttons held when it was, kept from it until let go. */
static int input_blocked;
static unsigned int input_masked;

/* targethold: how long the game's next (or previous) target button is
   held for the target view, in seconds; 0, never (the button as the game
   has it). */
static double input_target_hold;

/* lookside, lookupdown: how far the look turns the view with its axes or
   keys all the way, in degrees, to each side and up and down. */
#define INPUT_LOOK_SIDE 180
#define INPUT_LOOK_UPDOWN 90
static double input_look_side = INPUT_LOOK_SIDE;
static double input_look_updown = INPUT_LOOK_UPDOWN;

/* A setting's degrees, from 0 to max. */
static double input_degrees(const char *value, double max)
{
    double v = SDL_atof(value);

    return v < 0 ? 0 : v > max ? max : v;
}

/* The buttons held as the record was last made, the port's too. */
static unsigned int input_held;

/* The presets: the controls a file starts from (preset = NAME), each a
   list of settings over the original's (the table's). A file without a
   preset line has the original, as files did before there were presets. */
typedef struct
{
    const char *name;
    const char *about;
    const char *settings;
} InputPreset;

#define INPUT_PRESET_CAMERA                                    \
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

static const InputPreset input_presets[] = {
    { "modern",
      "the right stick looks around, the triggers are the throttle and the\n"
      "#   shoulder buttons the rudder",
      INPUT_PRESET_CAMERA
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
      INPUT_PRESET_CAMERA
      "throttle = none\n"
      "yaw = none\n" },
};

#define INPUT_PRESETS ((int)(sizeof(input_presets) / sizeof(input_presets[0])))

/* The preset of a new file. */
#define INPUT_PRESET_NEW "modern"

/* Rumble: the game's motor, on or off each frame, played at the share of
   the last eight frames it was on. */
static int input_rumble_on = 1;
static int input_motor;
static unsigned char input_motor_frames;
static int input_motor_sent;
static Uint32 input_motor_time;

static char *input_trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s))
        s++;
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1]))
        *--end = 0;
    return s;
}

/* One key or controller input of a list, into the button's bindings. */
static void input_bind(InputButton *b, int pad, const char *name)
{
    if (!name[0] || SDL_strcasecmp(name, "none") == 0)
        return;

    if (!pad)
    {
        SDL_Scancode key = SDL_GetScancodeFromName(name);

        if (key == SDL_SCANCODE_UNKNOWN)
            alphaville_error(INPUT_CONFIG ": no key is called \"%s\"", name);
        else if (b->key_count < INPUT_BINDS)
            b->key[b->key_count++] = key;
    }
    else
    {
        InputPadBind bind;
        int sign = 1;

        if (name[0] == '+' || name[0] == '-')
        {
            sign = name[0] == '-' ? -1 : 1;
            name++;
        }
        bind.sign = sign;
        bind.axis = 0;
        bind.index = SDL_GameControllerGetButtonFromString(name);
        if (bind.index == SDL_CONTROLLER_BUTTON_INVALID)
        {
            bind.axis = 1;
            bind.index = SDL_GameControllerGetAxisFromString(name);
        }
        if (bind.axis && bind.index == SDL_CONTROLLER_AXIS_INVALID)
            alphaville_error(INPUT_CONFIG ": no controller input is called \"%s\"",
                    name);
        else if (b->pad_count < INPUT_BINDS)
            b->padbind[b->pad_count++] = bind;
    }
}

/* A list of keys or controller inputs, comma-separated, for a button: in
   place of what it had. */
static void input_bind_list(InputButton *b, int pad, const char *list)
{
    char copy[256];
    char *name;

    if (pad)
        b->pad_count = 0;
    else
        b->key_count = 0;

    SDL_strlcpy(copy, list, sizeof(copy));
    for (name = strtok(copy, ","); name; name = strtok(NULL, ","))
        input_bind(b, pad, input_trim(name));
}

/* A list of keys, comma-separated, for a setting's key: in place of what
   it had. */
static void input_hotkey_list(InputHotkey *h, const char *list)
{
    InputButton b;
    char copy[256];
    char *name;
    int i;

    memset(&b, 0, sizeof b);
    SDL_strlcpy(copy, list, sizeof(copy));
    for (name = strtok(copy, ","); name; name = strtok(NULL, ","))
        input_bind(&b, 0, input_trim(name));
    for (i = 0; i < b.key_count; i++)
        h->key[i] = b.key[i];
    h->key_count = b.key_count;
}

static InputHotkey *input_hotkey(const char *name)
{
    int i;

    for (i = 0; i < INPUT_HOTKEYS; i++)
        if (SDL_strcasecmp(input_hotkeys[i].setting, name) == 0)
            return &input_hotkeys[i];
    return NULL;
}

/* A list of a controller's axes, comma-separated and signed, for an
   analog input: in place of what it had. */
static void input_axis_list(InputAxis *a, const char *list)
{
    char copy[256];
    char *name;

    a->count = 0;
    SDL_strlcpy(copy, list, sizeof(copy));
    for (name = strtok(copy, ","); name; name = strtok(NULL, ","))
    {
        int sign = 1;
        SDL_GameControllerAxis axis;

        name = input_trim(name);
        if (!name[0] || SDL_strcasecmp(name, "none") == 0)
            continue;
        if (name[0] == '+' || name[0] == '-')
        {
            sign = name[0] == '-' ? -1 : 1;
            name++;
        }
        axis = SDL_GameControllerGetAxisFromString(name);
        if (axis == SDL_CONTROLLER_AXIS_INVALID)
            alphaville_error(INPUT_CONFIG ": no controller axis is called \"%s\"",
                    name);
        else if (a->count < INPUT_AXES)
        {
            a->axis[a->count] = axis;
            a->sign[a->count] = sign;
            a->count++;
        }
    }
}

static InputButton *input_button(const char *name)
{
    int i;

    for (i = 0; i < INPUT_BUTTONS; i++)
        if (SDL_strcasecmp(input_buttons[i].name, name) == 0)
            return &input_buttons[i];
    return NULL;
}

static InputAxis *input_axis_setting(const char *name)
{
    int i;

    for (i = 0; i < INPUT_AXIS_SETTINGS; i++)
        if (SDL_strcasecmp(input_axes[i]->name, name) == 0)
            return input_axes[i];
    return NULL;
}

static const InputPreset *input_preset(const char *name)
{
    int i;

    for (i = 0; i < INPUT_PRESETS; i++)
        if (SDL_strcasecmp(input_presets[i].name, name) == 0)
            return &input_presets[i];
    return NULL;
}

unsigned int alphaville_input_bit(const char *name)
{
    const InputButton *b = input_button(name);

    return b ? b->bit : 0;
}

/* A line of controls.cfg: "mode = auto", "key.cross = K, Space",
   "pad.cross = a", "throttle = -righty", "rumble = on"; # starts a
   comment. */
static void input_config_line(char *line, int number)
{
    char *eq;
    char *name;
    char *value;
    InputButton *b;
    InputAxis *a;
    InputHotkey *h;

    line[strcspn(line, "#\r\n")] = 0;
    name = input_trim(line);
    if (!name[0])
        return;
    eq = strchr(name, '=');
    if (!eq)
    {
        alphaville_error(INPUT_CONFIG " line %d: no '='", number);
        return;
    }
    *eq = 0;
    name = input_trim(name);
    value = input_trim(eq + 1);

    if (SDL_strcasecmp(name, "mode") == 0)
    {
        if (SDL_strcasecmp(value, "digital") == 0)
            input_mode = INPUT_DIGITAL;
        else if (SDL_strcasecmp(value, "analog") == 0)
            input_mode = INPUT_ANALOG;
        else
            input_mode = INPUT_AUTO;
    }
    else if ((a = input_axis_setting(name)) != NULL)
        input_axis_list(a, value);
    else if (SDL_strcasecmp(name, "lookside") == 0)
        input_look_side = input_degrees(value, 180);
    else if (SDL_strcasecmp(name, "lookupdown") == 0)
        input_look_updown = input_degrees(value, 90);
    else if (SDL_strcasecmp(name, "targethold") == 0)
        input_target_hold = SDL_strcasecmp(value, "off") == 0 ? 0 : SDL_atof(value);
    else if (SDL_strcasecmp(name, "preset") == 0)
        ; /* read first (input_config_read) */
    else if (SDL_strcasecmp(name, "rumble") == 0)
        input_rumble_on = SDL_strcasecmp(value, "off") != 0 && SDL_strcasecmp(value, "0") != 0;
    else if (SDL_strncasecmp(name, "key.", 4) == 0 && (b = input_button(name + 4)) != NULL)
        input_bind_list(b, 0, value);
    else if (SDL_strncasecmp(name, "key.", 4) == 0 && (h = input_hotkey(name + 4)) != NULL)
        input_hotkey_list(h, value);
    else if (SDL_strncasecmp(name, "pad.", 4) == 0 && (b = input_button(name + 4)) != NULL)
        input_bind_list(b, 1, value);
    else
        alphaville_error(INPUT_CONFIG " line %d: \"%s\" is not a setting",
                number, name);
}

/* A button's keys or controller inputs, or an analog input's axes, as a
   line of controls.cfg gives them. */
static void input_print_keys(FILE *f, const InputButton *b)
{
    int i;

    for (i = 0; i < b->key_count; i++)
        fprintf(f, "%s%s", i ? ", " : "", SDL_GetScancodeName(b->key[i]));
    if (!b->key_count)
        fputs("none", f);
}

static void input_print_pad(FILE *f, const InputButton *b)
{
    int i;

    for (i = 0; i < b->pad_count; i++)
    {
        const InputPadBind *p = &b->padbind[i];

        fprintf(f, "%s%s%s", i ? ", " : "", p->axis && p->sign < 0 ? "-" : "",
                p->axis ? SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)p->index)
                        : SDL_GameControllerGetStringForButton((SDL_GameControllerButton)p->index));
    }
    if (!b->pad_count)
        fputs("none", f);
}

static void input_print_axes(FILE *f, const InputAxis *a)
{
    int i;

    for (i = 0; i < a->count; i++)
        fprintf(f, "%s%s%s", i ? ", " : "", a->sign[i] < 0 ? "-" : "",
                SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)a->axis[i]));
    if (!a->count)
        fputs("none", f);
}

/* controls.cfg for the player to change: the preset's settings, as they
   are now, commented out (#key.cross = K, Space), so that another preset
   takes the place of all of them and a line put back changes one. */
static void input_config_write(const char *path)
{
    FILE *f = fopen(path, "w");
    int i;

    if (!f)
        return;

    fprintf(f,
            "# Alphaville's controls: which keys and which game controller inputs\n"
            "# press the buttons of the console's controller, and the port's own.\n"
            "# Delete this file to have the defaults back.\n"
            "#\n"
            "# preset = the controls to start from:\n");
    for (i = 0; i < INPUT_PRESETS; i++)
        fprintf(f, "#   %s: %s.\n", input_presets[i].name, input_presets[i].about);
    fprintf(f,
            "#   A line below changes one of its settings: the preset's are written\n"
            "#   out commented (#key.cross = K, Space); take away the # and change it.\n"
            "#   Without a preset line, the original.\n"
            "# key.BUTTON = keys, by SDL's names (Up, Return, Space, Left Shift, A,\n"
            "#   Keypad 5), up to four, comma-separated, or none.\n"
            "# pad.BUTTON = a game controller's buttons or axes, by SDL's names (a, b,\n"
            "#   x, y, back, start, leftshoulder, dpup, leftstick; lefttrigger,\n"
            "#   righttrigger, leftx, lefty, rightx, righty). An axis presses the\n"
            "#   button past half way; -lefty is the left stick up.\n"
            "# mode = auto, digital or analog: the controller the game sees. auto is\n"
            "#   analog while the game controller is the one played with (it was\n"
            "#   used last, or just connected), its sticks the controller's, and\n"
            "#   digital while the keyboard is. In digital the left stick moves the\n"
            "#   direction pad too.\n"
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
            "#   on the game controller.\n"
            "# key.SETTING = keys, as key.BUTTON: each press changes one of\n"
            "#   alphaville.cfg's settings (vertices, edges, ...) to its next value.\n"
            "#   key.menu and pad.menu open and close the settings menu.\n"
            "#\n"
            "# The game's own controls menu (OPTION, KEY CONFIG) chooses what each\n"
            "# of the console's buttons does; the comments give its defaults.\n"
            "\n"
            "preset = " INPUT_PRESET_NEW "\n"
            "mode = auto\n"
            "rumble = on\n"
            "\n");
    for (i = 0; i < INPUT_AXIS_SETTINGS; i++)
    {
        fprintf(f, "#%s = ", input_axes[i]->name);
        input_print_axes(f, input_axes[i]);
        fputc('\n', f);
    }
    fprintf(f, "#lookside = %g\n", input_look_side);
    fprintf(f, "#lookupdown = %g\n", input_look_updown);
    fprintf(f, "#targethold = %g\n", input_target_hold);
    fprintf(f, "\n# The settings' keys: each press changes the setting to its next value\n"
               "# (alphaville.cfg's, docs/settings.md); key.menu opens the settings menu.\n");
    for (i = 0; i < INPUT_HOTKEYS; i++)
    {
        const InputHotkey *h = &input_hotkeys[i];
        int k;

        fprintf(f, "#key.%s = ", h->setting);
        for (k = 0; k < h->key_count; k++)
            fprintf(f, "%s%s", k ? ", " : "", SDL_GetScancodeName(h->key[k]));
        if (!h->key_count)
            fputs("none", f);
        fputc('\n', f);
    }
    for (i = 0; i < INPUT_BUTTONS; i++)
    {
        const InputButton *b = &input_buttons[i];

        fputc('\n', f);
        if (b->about[0])
            fprintf(f, "# %s: %s\n", b->name, b->about);
        fprintf(f, "#key.%s = ", b->name);
        input_print_keys(f, b);
        fprintf(f, "\n#pad.%s = ", b->name);
        input_print_pad(f, b);
        fputc('\n', f);
    }
    fclose(f);
    alphaville_prefs_sync();
}

/* A preset's settings, over what there is. */
static void input_preset_apply(const InputPreset *p)
{
    char copy[2048];
    char *line, *next;
    int number = 0;

    SDL_strlcpy(copy, p->settings, sizeof copy);
    for (line = copy; *line; line = next)
    {
        next = line + strcspn(line, "\n");
        if (*next)
            *next++ = 0;
        input_config_line(line, ++number);
    }
}

void alphaville_input_init(void)
{
    char *path;
    FILE *f;
    int i;

    /* The original's, which the presets change. */
    for (i = 0; i < INPUT_BUTTONS; i++)
    {
        input_bind_list(&input_buttons[i], 0, input_buttons[i].keys);
        input_bind_list(&input_buttons[i], 1, input_buttons[i].pad);
    }
    for (i = 0; i < INPUT_AXIS_SETTINGS; i++)
        input_axis_list(input_axes[i], input_axes[i]->pad);
    for (i = 0; i < INPUT_HOTKEYS; i++)
        input_hotkey_list(&input_hotkeys[i], input_hotkeys[i].keys);
    input_target_hold = 0;
    input_look_side = INPUT_LOOK_SIDE;
    input_look_updown = INPUT_LOOK_UPDOWN;

    path = alphaville_prefs_path(INPUT_CONFIG);
    if (path)
    {
        f = fopen(path, "r");
        if (f)
        {
            char line[512];
            int number = 0;
            const InputPreset *preset = NULL;

            /* The preset first, wherever its line is; then the rest over
               it. */
            while (fgets(line, sizeof(line), f))
            {
                char *name = line;
                char *eq;

                number++;
                line[strcspn(line, "#\r\n")] = 0;
                eq = strchr(line, '=');
                if (!eq)
                    continue;
                *eq = 0;
                name = input_trim(name);
                if (SDL_strcasecmp(name, "preset") != 0)
                    continue;
                preset = input_preset(input_trim(eq + 1));
                if (!preset)
                    alphaville_error(INPUT_CONFIG " line %d: no preset is called \"%s\"",
                            number, input_trim(eq + 1));
            }
            if (preset)
                input_preset_apply(preset);
            rewind(f);
            number = 0;
            while (fgets(line, sizeof(line), f))
                input_config_line(line, ++number);
            fclose(f);
        }
        else
        {
            input_preset_apply(input_preset(INPUT_PRESET_NEW));
            input_config_write(path);
        }
        free(path);
    }

    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER) && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) < 0)
        alphaville_error("no game controllers: %s", SDL_GetError());
}

/* The first game controller connected, opened; NULL if there is none. One
   connected while running (SDL sees it with the events PsyCross reads each
   frame) is opened then, and is the one played with. */
static SDL_GameController *input_controller(void)
{
    int i;

#ifdef ALPHAVILLE_DEVELOPMENT
    /* --script's own controller, in the place of any other. */
    {
        int id = alphaville_develop_pad();

        if (id >= 0 && (!input_pad || SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(input_pad)) != id))
        {
            for (i = 0; i < SDL_NumJoysticks(); i++)
            {
                if (SDL_JoystickGetDeviceInstanceID(i) == id)
                {
                    if (input_pad)
                        SDL_GameControllerClose(input_pad);
                    input_pad = SDL_GameControllerOpen(i);
                    input_pad_used = 1;
                    input_pad_prev = ~0u;
                    input_motor_sent = 0;
                    printf("alphaville: game controller: %s\n", SDL_GameControllerName(input_pad));
                    break;
                }
            }
        }
    }
#endif

    if (input_pad && !SDL_GameControllerGetAttached(input_pad))
    {
        SDL_GameControllerClose(input_pad);
        input_pad = NULL;
        input_pad_used = 0;
        input_motor_sent = 0;
        printf("alphaville: game controller disconnected\n");
    }
    if (!input_pad && SDL_WasInit(SDL_INIT_GAMECONTROLLER))
    {
        for (i = 0; i < SDL_NumJoysticks() && !input_pad; i++)
        {
            if (SDL_IsGameController(i))
                input_pad = SDL_GameControllerOpen(i);
        }
        if (input_pad)
        {
            input_pad_used = 1;
            input_pad_prev = ~0u; /* what is held now is not a new press */
            printf("alphaville: game controller: %s\n", SDL_GameControllerName(input_pad));
        }
    }
    return input_pad;
}

static int input_pad_pressed(SDL_GameController *pad, const InputPadBind *bind)
{
    if (!bind->axis)
        return SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)bind->index);

    return SDL_GameControllerGetAxis(pad, (SDL_GameControllerAxis)bind->index) * bind->sign >
           16384;
}

/* An analog input of the controller's axes: -32767 to 32767. */
static int input_axis_value(SDL_GameController *pad, const InputAxis *a)
{
    int v = 0;
    int i;

    for (i = 0; i < a->count; i++)
        v += SDL_GameControllerGetAxis(pad, (SDL_GameControllerAxis)a->axis[i]) * a->sign[i];
    return v > 32767 ? 32767 : v < -32767 ? -32767 : v;
}

/* The game's scale, -4096 to 4096, with a dead zone of an eighth around
   rest, where it is 0. */
static int input_axis_game(SDL_GameController *pad, const InputAxis *a)
{
    int v = input_axis_value(pad, a);
    int dead = 4096;

    if (v > dead)
        return (v - dead) * 4096 / (32767 - dead);
    if (v < -dead)
        return (v + dead) * 4096 / (32767 - dead);
    return 0;
}

void alphaville_input_look(int *x, int *y, int *back)
{
    SDL_GameController *pad = input_pad;

    *x = 0;
    *y = 0;
    if (pad && !input_blocked)
    {
        *x = input_axis_game(pad, &input_lookx);
        *y = input_axis_game(pad, &input_looky);
    }
    if (input_held & INPUT_LOOK_LEFT)
        *x = -4096;
    if (input_held & INPUT_LOOK_RIGHT)
        *x = 4096;
    if (input_held & INPUT_LOOK_UP)
        *y = -4096;
    if (input_held & INPUT_LOOK_DOWN)
        *y = 4096;
    *back = (input_held & INPUT_LOOK_BACK) != 0;
}

void alphaville_input_look_range(int *side, int *updown)
{
    *side = (int)(input_look_side * 4096 / 360 + 0.5);
    *updown = (int)(input_look_updown * 4096 / 360 + 0.5);
}

int alphaville_input_target_hold(void)
{
    return (int)(input_target_hold * 1000 + 0.5);
}

void alphaville_input_flight(int *throttle, int *yaw)
{
    SDL_GameController *pad = input_pad;

    *throttle = 0;
    *yaw = 0;
    if (!pad || input_blocked)
        return;
    *throttle = input_axis_game(pad, &input_throttle);
    *yaw = input_axis_game(pad, &input_yaw);
}

#ifdef __EMSCRIPTEN__
/* SDL has no rumble on the web: the browser's gamepad of the same name,
   else the first, plays it (the Gamepad API's vibrationActuator, where the
   browser has it). */
EM_JS(void, input_web_rumble, (const char *name, int strong, int weak, int ms), {
    var pads = navigator.getGamepads ? navigator.getGamepads() : [];
    var id = UTF8ToString(name);
    var pad = null;
    for (var i = 0; i < pads.length; i++)
        if (pads[i] && pads[i].connected && (pads[i].id === id || !pad))
            pad = pads[i];
    if (!pad || !pad.vibrationActuator)
        return;
    if (ms > 0)
        pad.vibrationActuator.playEffect("dual-rumble", { duration: ms, strongMagnitude: strong / 65535,
                                                          weakMagnitude: weak / 65535 }).catch(function() {});
    else if (pad.vibrationActuator.reset)
        pad.vibrationActuator.reset().catch(function() {});
});
#endif

static void input_controller_rumble(SDL_GameController *pad, int strength, int ms)
{
    if (SDL_GameControllerRumble(pad, (Uint16)strength, (Uint16)strength, (Uint32)ms) == 0)
        return;
#ifdef __EMSCRIPTEN__
    input_web_rumble(SDL_JoystickName(SDL_GameControllerGetJoystick(pad)), strength, strength, ms);
#endif
}

void alphaville_input_rumble(int on)
{
    input_motor = on != 0;
}

static int input_between; /* a read between two of the game's frames */

void alphaville_input_between(int on)
{
    input_between = on;
}

/* Once a frame of the game's: the motor's last eight frames as a strength,
   sent when it changes and again before the last one sent runs out. */
static void input_rumble_update(SDL_GameController *pad)
{
    int frames = 0;
    int strength;
    int i;
    Uint32 now = SDL_GetTicks();

    if (!input_between)
        input_motor_frames = (unsigned char)(input_motor_frames << 1 | input_motor);
    for (i = 0; i < 8; i++)
        frames += input_motor_frames >> i & 1;
    strength = input_rumble_on ? frames * 0xFFFF / 8 : 0;

    if (!pad)
        return;
    if (strength && (strength != input_motor_sent || now - input_motor_time >= 100))
    {
        input_controller_rumble(pad, strength, 200);
        input_motor_time = now;
    }
    else if (!strength && input_motor_sent)
    {
        input_controller_rumble(pad, 0, 0);
    }
    input_motor_sent = strength;
}

/* A stick's axis as the console's controller gives it: 0 to 255. */
static unsigned char input_axis(SDL_GameController *pad, SDL_GameControllerAxis axis)
{
    return (unsigned char)((SDL_GameControllerGetAxis(pad, axis) + 32768) >> 8);
}

void alphaville_input_read(unsigned char record[ALPHAVILLE_PAD_RECORD])
{
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
    SDL_GameController *pad = input_controller();
    unsigned int held = 0;
    unsigned int key_held = 0;
    unsigned int pad_held = 0;
    int analog;
    unsigned char lx = 128, ly = 128, rx = 128, ry = 128;
    int i, j;

    for (i = 0; i < INPUT_BUTTONS; i++)
    {
        const InputButton *b = &input_buttons[i];

        for (j = 0; j < b->key_count; j++)
            if (keys[b->key[j]])
                key_held |= b->bit;
        for (j = 0; pad && j < b->pad_count; j++)
            if (input_pad_pressed(pad, &b->padbind[j]))
                pad_held |= b->bit;
    }
    held = key_held | pad_held;
#ifdef ALPHAVILLE_DEVELOPMENT
    /* --press: a development build's buttons pressed by the clock. */
    held |= alphaville_develop_pressed();
#endif

    /* Which one is played with: the one a button was pressed on last (on
       the controller, a stick or trigger moved past half way counts). */
    if (pad)
    {
        unsigned int moved = pad_held;

        for (i = 0; i < SDL_CONTROLLER_AXIS_MAX; i++)
        {
            int v = SDL_GameControllerGetAxis(pad, (SDL_GameControllerAxis)i);

            if (v > 16384)
                moved |= 0x10000u << (2 * i);
            if (v < -16384)
                moved |= 0x20000u << (2 * i);
        }
        if (moved & ~input_pad_prev)
            input_pad_used = 1;
        input_pad_prev = moved;
    }
    if (key_held & ~input_keys_prev)
        input_pad_used = 0;
    input_keys_prev = key_held;

    analog = input_mode == INPUT_ANALOG || (input_mode == INPUT_AUTO && pad && input_pad_used);
    input_rumble_update(pad);

    if (pad)
    {
        lx = input_axis(pad, SDL_CONTROLLER_AXIS_LEFTX);
        ly = input_axis(pad, SDL_CONTROLLER_AXIS_LEFTY);
        rx = input_axis(pad, SDL_CONTROLLER_AXIS_RIGHTX);
        ry = input_axis(pad, SDL_CONTROLLER_AXIS_RIGHTY);

        if (!analog)
        {
            if (ly < 64)
                held |= 0x0010;
            if (ly > 192)
                held |= 0x0040;
            if (lx < 64)
                held |= 0x0080;
            if (lx > 192)
                held |= 0x0020;
        }
    }

    /* A menu of the port's has the controls: the game is given nothing,
       and what is held as it closes stays from it until let go. */
    if (input_blocked)
    {
        input_masked = held;
        held = 0;
        lx = ly = rx = ry = 128;
    }
    else
    {
        input_masked &= held;
        held &= ~input_masked;
    }
    held &= ~INPUT_MENU;

    input_held = held;
    record[0] = 0;
    record[1] = analog ? 0x73 : 0x41;
    record[2] = (unsigned char)~held;
    record[3] = (unsigned char)(~held >> 8);
    record[4] = rx;
    record[5] = ry;
    record[6] = lx;
    record[7] = ly;
}

const char *alphaville_input_hotkey(int scancode)
{
    int i, k;

    for (i = 0; i < INPUT_HOTKEYS; i++)
        for (k = 0; k < input_hotkeys[i].key_count; k++)
            if ((int)input_hotkeys[i].key[k] == scancode)
                return input_hotkeys[i].setting;
    return NULL;
}

int alphaville_input_menu_event(const void *event)
{
    const SDL_Event *e = (const SDL_Event *)event;
    const InputButton *b = input_button("menu");
    int i;

    if (e->type == SDL_KEYDOWN && !e->key.repeat)
    {
        for (i = 0; i < b->key_count; i++)
            if (b->key[i] == e->key.keysym.scancode)
                return 1;
    }
    else if (e->type == SDL_CONTROLLERBUTTONDOWN)
    {
        for (i = 0; i < b->pad_count; i++)
            if (!b->padbind[i].axis && b->padbind[i].index == e->cbutton.button)
                return 1;
    }
    return 0;
}

void alphaville_input_block(int on)
{
    input_blocked = on;
}
