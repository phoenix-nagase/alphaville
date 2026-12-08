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

/* Applies the settings that change how the game is drawn. */
void alphaville_settings_apply(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_SETTINGS_H */
