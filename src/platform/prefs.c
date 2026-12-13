/* The player's folder (prefs.h). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef __ANDROID__
#include <SDL_system.h>
#endif

#include "prefs.h"

static char *prefs_dir;

#ifdef __EMSCRIPTEN__

/* SDL's folder is in Emscripten's memory file system, which a page loses
   when it closes: IDBFS mounted on it keeps its files in IndexedDB, read
   back here when the page starts. */
EM_ASYNC_JS(int, prefs_web_load, (const char *dir), {
    let path = UTF8ToString(dir);
    while (path.length > 1 && path.endsWith("/"))
        path = path.slice(0, -1);
    try {
        FS.mount(IDBFS, {}, path);
    } catch (e) {
        console.log("alphaville: the settings folder cannot be kept: " + e);
        return 0;
    }
    await new Promise(resolve => FS.syncfs(true, err => {
        if (err)
            console.log("alphaville: reading the settings folder: " + err);
        resolve();
    }));
    return 1;
});

EM_JS(void, prefs_web_sync, (void), {
    FS.syncfs(false, err => {
        if (err)
            console.log("alphaville: keeping the settings folder: " + err);
    });
});

#endif

int alphaville_prefs_init(void)
{
    const char *other = getenv("ALPHAVILLE_PREFS");

    if (prefs_dir)
        return 1;

#ifndef __EMSCRIPTEN__
    /* Another folder, as a test's own: made if it is not there. */
    if (other && *other)
    {
        size_t n = strlen(other);
        int sep = other[n - 1] == '/' || other[n - 1] == '\\';

        prefs_dir = (char *)SDL_malloc(n + 2);
        if (!prefs_dir)
            return 0;
        strcpy(prefs_dir, other);
        if (!sep)
            strcat(prefs_dir, "/");
        /* Each folder of the path, from the first. */
        for (n = 1; prefs_dir[n]; n++)
        {
            if (prefs_dir[n] == '/' || prefs_dir[n] == '\\')
            {
                char c = prefs_dir[n];

                prefs_dir[n] = 0;
                alphaville_prefs_mkdir(prefs_dir);
                prefs_dir[n] = c;
            }
        }
        return 1;
    }
#else
    (void)other;
#endif

#ifdef __ANDROID__
    /* Android: the app's own folder in the shared storage
       (Android/data/<app>/files), which a computer reaches over USB, so
       that the log and the save can be copied; else its private one, which
       is what SDL's is there. */
    {
        const char *external = SDL_AndroidGetExternalStoragePath();

        if (external && *external)
        {
            prefs_dir = (char *)SDL_malloc(strlen(external) + 2);
            if (prefs_dir)
            {
                strcpy(prefs_dir, external);
                strcat(prefs_dir, "/");
                return 1;
            }
        }
    }
#endif

    prefs_dir = SDL_GetPrefPath("", "Alphaville");
    if (!prefs_dir)
        return 0;

#ifdef __EMSCRIPTEN__
    prefs_web_load(prefs_dir);
#endif
    return 1;
}

char *alphaville_prefs_path(const char *name)
{
    char *path;

    if (!prefs_dir && !alphaville_prefs_init())
        return NULL;

    path = (char *)malloc(strlen(prefs_dir) + strlen(name) + 1);
    if (path)
    {
        strcpy(path, prefs_dir);
        strcat(path, name);
    }
    return path;
}

int alphaville_prefs_mkdir(const char *path)
{
#ifdef _WIN32
    if (_mkdir(path) == 0)
        return 1;
#else
    if (mkdir(path, 0777) == 0)
        return 1;
#endif
    return errno == EEXIST;
}

void alphaville_prefs_sync(void)
{
#ifdef __EMSCRIPTEN__
    prefs_web_sync();
#endif
}
