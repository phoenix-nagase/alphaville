/* The player's settings: alphaville.cfg in the player's folder (prefs.h), a
   line "key=value" each (docs/settings.md). Lines the port does not know
   are kept as they are. */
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

/* Puts every setting in effect: at the start. */
void alphaville_settings_apply(void);

/* The settings a player chooses (docs/settings.md): all but `disc`. */
#define ALPHAVILLE_SETTING_VALUES 4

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
    const char *kind;                              /* the enhancement kind: "Graphics", ... */
    const char *values[ALPHAVILLE_SETTING_VALUES]; /* the first the default; NULL after the last */
    int when;                                      /* ALPHAVILLE_SETTING_* */
    void (*apply)(void);                           /* puts the values in effect into the port */
    const char *help;                              /* what it does, for a menu */
} AlphavilleSettingInfo;

int alphaville_settings_count(void);
const AlphavilleSettingInfo *alphaville_settings_info(int i);
const AlphavilleSettingInfo *alphaville_settings_find(const char *key);

/* The value alphaville.cfg has (what a menu shows), and the one in effect:
   one of the setting's values each, the default for one it does not list. */
const char *alphaville_setting_saved(const AlphavilleSettingInfo *s);
const char *alphaville_setting_applied(const AlphavilleSettingInfo *s);

/* Whether a change saved is not in effect yet: until the next frame or
   step, or the next start. */
int alphaville_setting_waits(const AlphavilleSettingInfo *s);

/* Whether a change of a STEP setting waits: the flight's logic then ends
   its next step at a whole step of the game's (flt_main.c, logic_run). */
int alphaville_settings_step_waits(void);

/* A change during play: saved to alphaville.cfg, and in effect when the
   setting's kind of change comes (when). 0 for a key or value the table
   does not have. */
int alphaville_setting_change(const char *key, const char *value);

/* The setting changed to its next value (after the last, the first);
   returns it, or NULL for a key the table does not have. */
const char *alphaville_setting_cycle(const char *key);

/* The changes that wait put in effect: between two frames (src/game/frame.c)
   and at a step of the game's (src/game/replace/dat00/flt_main.c). */
void alphaville_settings_frame(void);
void alphaville_settings_step(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_SETTINGS_H */
