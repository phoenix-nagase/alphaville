/* The controls (docs/architecture.md, "Input"): the host's keyboard and
   game controllers, through SDL, as the controller in the console's first
   port. The game's pad reading is replaced by a call of
   alphaville_input_read, which gives it what that controller would have
   sent. Which key or controller button presses which of the controller's
   is read from controls.cfg in the player's folder (prefs.h), written with
   a preset's when it is not there.

   The game registers its controls (alphaville_input_register): the
   console's buttons, with their defaults and what it does with them, its
   own buttons above those, its analog inputs and numbers, its presets, and
   the settings' keys. The platform reads and writes controls.cfg, makes the
   record, plays the rumble, and has the settings menu's button. */
#ifndef ALPHAVILLE_INPUT_H
#define ALPHAVILLE_INPUT_H

#ifdef __cplusplus
extern "C" {
#endif

/* What a controller sends the console: a status byte (0, a controller
   answered), its kind (0x41 digital, 0x73 analog), its sixteen buttons in
   two bytes, a bit clear for each one held, then for an analog controller
   its sticks, the right one's X and Y and the left one's, 0 to 255 with
   128 at rest (up and left are 0). */
#define ALPHAVILLE_PAD_RECORD 8

/* A button of the controller, or one of the game's own: controls.cfg's
   key.NAME and pad.NAME. */
typedef struct
{
    const char *name;
    unsigned int bit;  /* in the record's two bytes (the console's sixteen); above them the game's own */
    const char *keys;  /* the defaults: SDL's key names, comma-separated */
    const char *pad;   /* SDL's game controller names */
    const char *about; /* what the game does with it, for controls.cfg's comment */
} AlphavilleButton;

/* The settings menu's button (overlay.h), the platform's own: never in the
   record. A game's buttons have other bits. */
#define ALPHAVILLE_INPUT_MENU 0x80000000u

/* An analog input of the game's (alphaville_input_axis): controls.cfg's
   NAME = a game controller's axes, signed and comma-separated, added. */
typedef struct
{
    const char *name;
    const char *pad; /* the default: SDL's axis names, or "none" */
} AlphavilleAxis;

/* A number of the game's (alphaville_input_number): controls.cfg's
   NAME = value. */
typedef struct
{
    const char *name;
    double value; /* the default */
    double max;   /* from 0 to max; with max 0, any value, and off for 0 */
} AlphavilleNumber;

/* A preset: controls.cfg's preset = NAME, which the lines of `settings`
   (controls.cfg's own) give over the defaults. */
typedef struct
{
    const char *name;
    const char *about;
    const char *settings;
} AlphavillePreset;

/* A setting's key (key.SETTING): each press changes the setting to its
   next value (settings.h). */
typedef struct
{
    const char *setting;
    const char *keys; /* the defaults: SDL's key names, or "" */
} AlphavilleHotkey;

/* The game's controls. Its tables are kept, not copied. */
typedef struct
{
    const AlphavilleButton *buttons;
    int button_count;
    const AlphavilleAxis *axes;
    int axis_count;
    const AlphavilleNumber *numbers;
    int number_count;
    const AlphavillePreset *presets;
    int preset_count;
    const char *preset_new; /* a new file's preset */
    /* The settings' keys, in controls.cfg's order; every other setting
       follows, with none. */
    const AlphavilleHotkey *hotkeys;
    int hotkey_count;
    /* controls.cfg's comment, lines of "# ...\n": after the presets' list
       (what a file without a preset line has), on the game's own lines
       (its axes and numbers, and the rumble), and its last lines. */
    const char *about_presets;
    const char *about;
    const char *about_end;
} AlphavilleControls;

/* Registers the game's controls, before alphaville_input_init. */
void alphaville_input_register(const AlphavilleControls *controls);

/* A development build's buttons pressed by the clock (--press, --script)
   and --script's own controller: asked at each read; `pad` gives an SDL
   joystick's instance id, or -1. */
void alphaville_input_scripted(int (*pad)(void), unsigned int (*pressed)(void));

/* Reads controls.cfg (writing it first if it is not there) and starts SDL's
   game controllers. */
void alphaville_input_init(void);

/* The controller's record as it is now; once a frame, and once more for
   each logic step between two of the game's (src/game/replace/dat00/
   flt_main.c). */
void alphaville_input_read(unsigned char record[ALPHAVILLE_PAD_RECORD]);

/* The reads that follow are of logic steps between two of the game's (1),
   or the game's own again (0): the rumble counts the game's frames, which
   the others are not. */
void alphaville_input_between(int on);

/* An analog input of the game's, -4096 to 4096 with a dead zone of an
   eighth about rest, where it is 0; 0 too with no game controller, while
   the game is given nothing (alphaville_input_block), or for a name not
   registered. */
int alphaville_input_axis(const char *name);

/* The buttons held as the record was last made, the game's own too. */
unsigned int alphaville_input_held(void);

/* A number of the game's: controls.cfg's, or its default; 0 for a name not
   registered. */
double alphaville_input_number(const char *name);

/* Whether a game controller is connected (at the last read): the touch
   controls are hidden while one is (touch.h). */
int alphaville_input_connected(void);

/* The controller's vibration motor on (1) or off (0), as the game sets it;
   the game controller rumbles with it. */
void alphaville_input_rumble(int on);

/* The bit of the controller's button named so in controls.cfg ("cross",
   "start"; case aside) in the record's two bytes, or 0; the game's own
   buttons have bits above those. */
unsigned int alphaville_input_bit(const char *name);

/* The settings' keys and the menu's (docs/controls.md, "Settings during
   play"): the setting whose value a key of controls.cfg's key.SETTING
   cycles, or NULL. */
const char *alphaville_input_hotkey(int scancode);

/* Whether an SDL event (an SDL_Event*) opens or closes the settings menu:
   its key or game controller button (controls.cfg's key.menu and
   pad.menu), the system's Back (SDL_SCANCODE_AC_BACK: Android's back
   button and gesture), or the event a chord of pad.menu (back+start) sends
   when it has been held half a second. A controller's own back button
   (Select) is the game's. */
int alphaville_input_menu_event(const void *event);

/* The game controller played with (an SDL_GameController*), or NULL: the
   settings menu is moved about with it (overlay.cpp). */
void *alphaville_input_controller(void);

/* Whether nothing is held on that controller: no button, no stick past
   half way, no trigger past half. The menu takes the controller only once
   it is, so what opened it does nothing in it. */
int alphaville_input_pad_idle(void);

/* While on, the game is given nothing held and the sticks at rest: a menu
   of the port's has the keys and the controller. What is held when it goes
   off stays from the game until it is let go. */
void alphaville_input_block(int on);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_INPUT_H */
