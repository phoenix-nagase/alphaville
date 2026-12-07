/* The player's folder: SDL's folder for the user's settings (SDL_GetPrefPath),
   where alphaville.cfg, controls.cfg and the saves are, or the folder the
   environment variable ALPHAVILLE_PREFS names (a test's own). On the web it
   is kept in the browser's IndexedDB through Emscripten's IDBFS. */
#ifndef ALPHAVILLE_PREFS_H
#define ALPHAVILLE_PREFS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Finds the folder; on the web, mounts it on IndexedDB and reads what was
   kept there. 1 when there is a folder. */
int alphaville_prefs_init(void);

/* The folder and `name` after it, which the caller frees; NULL when there
   is no folder. */
char *alphaville_prefs_path(const char *name);

/* Makes the folder `path` if it is not there; 1 when it is. */
int alphaville_prefs_mkdir(const char *path);

/* After a file of the folder changed: on the web, keeps the folder in
   IndexedDB (it finishes later); elsewhere nothing. */
void alphaville_prefs_sync(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_PREFS_H */
