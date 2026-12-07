/* The controls (input.h). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input.h"
#include "prefs.h"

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
    unsigned short bit;
    const char *keys;  /* the defaults: SDL's key names */
    const char *pad;   /* SDL's game controller names */
    const char *about; /* what the game's default controls do with it */
    SDL_Scancode key[INPUT_BINDS];
    int key_count;
    InputPadBind padbind[INPUT_BINDS];
    int pad_count;
} InputButton;

/* The controller's buttons, by their bits in the record (the console's
   order), with the defaults. */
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
            fprintf(stderr, "alphaville: " INPUT_CONFIG ": no key is called \"%s\"\n", name);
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
            fprintf(stderr, "alphaville: " INPUT_CONFIG ": no controller input is called \"%s\"\n",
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

static InputButton *input_button(const char *name)
{
    int i;

    for (i = 0; i < INPUT_BUTTONS; i++)
        if (SDL_strcasecmp(input_buttons[i].name, name) == 0)
            return &input_buttons[i];
    return NULL;
}

/* A line of controls.cfg: "mode = auto", "key.cross = K, Space",
   "pad.cross = a"; # starts a comment. */
static void input_config_line(char *line, int number)
{
    char *eq;
    char *name;
    char *value;
    InputButton *b;

    line[strcspn(line, "#\r\n")] = 0;
    name = input_trim(line);
    if (!name[0])
        return;
    eq = strchr(name, '=');
    if (!eq)
    {
        fprintf(stderr, "alphaville: " INPUT_CONFIG " line %d: no '='\n", number);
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
    else if (SDL_strncasecmp(name, "key.", 4) == 0 && (b = input_button(name + 4)) != NULL)
        input_bind_list(b, 0, value);
    else if (SDL_strncasecmp(name, "pad.", 4) == 0 && (b = input_button(name + 4)) != NULL)
        input_bind_list(b, 1, value);
    else
        fprintf(stderr, "alphaville: " INPUT_CONFIG " line %d: \"%s\" is not a setting\n",
                number, name);
}

/* controls.cfg with the defaults, for the player to change. */
static void input_config_write(const char *path)
{
    FILE *f = fopen(path, "w");
    int i;

    if (!f)
        return;

    fprintf(f,
            "# Alphaville's controls: which keys and which game controller inputs\n"
            "# press the buttons of the console's controller. Delete this file to\n"
            "# have the defaults back.\n"
            "#\n"
            "# key.BUTTON = keys, by SDL's names (Up, Return, Space, Left Shift, A),\n"
            "#   up to four, comma-separated, or none.\n"
            "# pad.BUTTON = a game controller's buttons or axes, by SDL's names (a, b,\n"
            "#   x, y, back, start, leftshoulder, dpup, leftstick; lefttrigger,\n"
            "#   righttrigger, leftx, lefty, rightx, righty). An axis presses the\n"
            "#   button past half way; -lefty is the left stick up.\n"
            "# mode = auto, digital or analog: the controller the game sees. auto is\n"
            "#   analog while a game controller is connected, its sticks the\n"
            "#   controller's, and digital without one. In digital the left stick\n"
            "#   moves the direction pad too.\n"
            "#\n"
            "# The game's own controls menu (OPTION, KEY CONFIG) chooses what each\n"
            "# button does; the comments give its defaults.\n"
            "\n"
            "mode = auto\n"
            "\n");
    for (i = 0; i < INPUT_BUTTONS; i++)
    {
        const InputButton *b = &input_buttons[i];

        if (b->about[0])
            fprintf(f, "# %s: %s\n", b->name, b->about);
        fprintf(f, "key.%s = %s\n", b->name, b->keys[0] ? b->keys : "none");
        fprintf(f, "pad.%s = %s\n", b->name, b->pad[0] ? b->pad : "none");
    }
    fclose(f);
    alphaville_prefs_sync();
}

void alphaville_input_init(void)
{
    char *path;
    FILE *f;
    int i;

    for (i = 0; i < INPUT_BUTTONS; i++)
    {
        input_bind_list(&input_buttons[i], 0, input_buttons[i].keys);
        input_bind_list(&input_buttons[i], 1, input_buttons[i].pad);
    }

    path = alphaville_prefs_path(INPUT_CONFIG);
    if (path)
    {
        f = fopen(path, "r");
        if (f)
        {
            char line[512];
            int number = 0;

            while (fgets(line, sizeof(line), f))
                input_config_line(line, ++number);
            fclose(f);
        }
        else
        {
            input_config_write(path);
        }
        free(path);
    }

    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER) && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) < 0)
        fprintf(stderr, "alphaville: no game controllers: %s\n", SDL_GetError());
}

/* The first game controller connected, opened; NULL if there is none. */
static SDL_GameController *input_controller(void)
{
    int i;

    if (input_pad && !SDL_GameControllerGetAttached(input_pad))
    {
        SDL_GameControllerClose(input_pad);
        input_pad = NULL;
    }
    if (!input_pad && SDL_WasInit(SDL_INIT_GAMECONTROLLER))
    {
        for (i = 0; i < SDL_NumJoysticks() && !input_pad; i++)
        {
            if (SDL_IsGameController(i))
                input_pad = SDL_GameControllerOpen(i);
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
    int analog = input_mode == INPUT_ANALOG || (input_mode == INPUT_AUTO && pad);
    unsigned char lx = 128, ly = 128, rx = 128, ry = 128;
    int i, j;

    for (i = 0; i < INPUT_BUTTONS; i++)
    {
        const InputButton *b = &input_buttons[i];

        for (j = 0; j < b->key_count; j++)
            if (keys[b->key[j]])
                held |= b->bit;
        for (j = 0; pad && j < b->pad_count; j++)
            if (input_pad_pressed(pad, &b->padbind[j]))
                held |= b->bit;
    }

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

    record[0] = 0;
    record[1] = analog ? 0x73 : 0x41;
    record[2] = (unsigned char)~held;
    record[3] = (unsigned char)(~held >> 8);
    record[4] = rx;
    record[5] = ry;
    record[6] = lx;
    record[7] = ly;
}
