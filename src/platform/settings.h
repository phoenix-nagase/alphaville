/* The player's settings: alphaville.cfg in the player's folder (prefs.h), a
   line "key=value" each (docs/settings.md). Lines the port does not know
   are kept as they are.

   The table of the settings a player chooses is the game's rows
   (alphaville_settings_register) and the platform's own: edges, dither,
   sprites, resample, trace and the touch controls' (touch, touchlayout,
   touchsize, touchopacity), which change only what the platform and
   PsyCross do. The platform reads, saves and changes them, and the menu
   (overlay.h) and the keys (input.h) list them. */
#ifndef ALPHAVILLE_SETTINGS_H
#define ALPHAVILLE_SETTINGS_H

#ifdef __cplusplus
extern "C" {
#endif

/* The value of `key`, or NULL when the file does not set it. The string
   stays valid until the key is set again. */
const char *alphaville_setting(const char *key);

/* Sets `key` to `value` and writes the file; 1 when it was written. */
int alphaville_setting_set(const char *key, const char *value);

/* Puts every setting in effect: at the start. alphaville.cfg is written
   then if its preset line is not the preset its settings match. */
void alphaville_settings_apply(void);

/* The settings a player chooses (docs/settings.md): all but `disc`. */
#define ALPHAVILLE_SETTING_VALUES 5

/* When a change takes effect. */
enum
{
    ALPHAVILLE_SETTING_RESTART, /* at the next start */
    ALPHAVILLE_SETTING_FRAME,   /* between two frames (alphaville_settings_frame) */
    ALPHAVILLE_SETTING_STEP     /* at a step of the game's (alphaville_settings_step) */
};

typedef struct
{
    const char *key;
    const char *kind;                              /* the menu's kind: "Graphics", ...; NULL: the platform's row */
    const char *values[ALPHAVILLE_SETTING_VALUES]; /* the first the default; NULL after the last */
    int when;                                      /* ALPHAVILLE_SETTING_* */
    void (*apply)(void);                           /* puts the values in effect into the port, or NULL */
    const char *help;                              /* what it does, for a menu; every row has one */
} AlphavilleSettingInfo;

/* The game's rows, in the order the menu lists them: kept, not copied. A
   row made by ALPHAVILLE_SETTING_PLATFORM places the platform's row of
   that key there; the platform's rows not placed so follow the game's. A
   game's row of a key the platform has takes the platform's place. Before
   alphaville_settings_apply; without it, the table is the platform's rows
   alone. */
#define ALPHAVILLE_SETTING_PLATFORM(key) { key, NULL }
void alphaville_settings_register(const AlphavilleSettingInfo *rows, int count);

/* The presets: each a value for some of the settings, chosen at once by the
   row of the key ALPHAVILLE_SETTING_PRESET (a game's row, its values the
   presets' names). That row is not saved as the others are: its value is
   the preset whose values the settings have, or ALPHAVILLE_SETTING_CUSTOM
   when they have none's (shown and written to alphaville.cfg, never
   chosen). Choosing a preset sets its settings, saves them once, and gives
   `controls` (controls.cfg's preset, or NULL) to the function
   alphaville_settings_controls registered. Kept, not copied. */
#define ALPHAVILLE_SETTING_PRESET "preset"
#define ALPHAVILLE_SETTING_CUSTOM "custom"

typedef struct
{
    const char *name;
    const char *const *values; /* "key=value" lines, NULL after the last */
    const char *controls;      /* controls.cfg's preset to choose with it, or NULL */
} AlphavilleSettingPreset;

void alphaville_settings_presets(const AlphavilleSettingPreset *presets, int count);

/* What a preset chosen does with its `controls` (input.c switches
   controls.cfg's preset). */
void alphaville_settings_controls(void (*choose)(const char *controls));

/* Whether the setting's value in effect is `value`: what an apply function
   reads. 0 for a key the table does not have. */
int alphaville_setting_is(const char *key, const char *value);

int alphaville_settings_count(void);
const AlphavilleSettingInfo *alphaville_settings_info(int i);
const AlphavilleSettingInfo *alphaville_settings_find(const char *key);

/* The value alphaville.cfg has (what a menu shows), and the one in effect:
   one of the setting's values each, the default for one it does not list;
   for the preset's row, the preset the settings match or
   ALPHAVILLE_SETTING_CUSTOM. */
const char *alphaville_setting_saved(const AlphavilleSettingInfo *s);
const char *alphaville_setting_applied(const AlphavilleSettingInfo *s);

/* Whether a change saved is not in effect yet: until the next frame or
   step, or the next start. */
int alphaville_setting_waits(const AlphavilleSettingInfo *s);

/* Whether a change of a STEP setting waits: the game's logic then ends
   its next step at a whole step of the game's (the flight's logic_run,
   src/game/replace/dat00/flt_main.c). */
int alphaville_settings_step_waits(void);

/* A change during play: saved to alphaville.cfg, and in effect when the
   setting's kind of change comes (when). 0 for a key or value the table
   does not have. */
int alphaville_setting_change(const char *key, const char *value);

/* The setting changed to its next value (after the last, the first);
   returns it, or NULL for a key the table does not have. */
const char *alphaville_setting_cycle(const char *key);

/* The changes that wait put in effect: between two frames and at a step of
   the game's; the game calls them (src/game/frame.c,
   src/game/replace/dat00/flt_main.c). */
void alphaville_settings_frame(void);
void alphaville_settings_step(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_SETTINGS_H */
