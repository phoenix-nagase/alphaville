/* Android's part of the platform (android.h, docs/android.md). */
#ifdef __ANDROID__

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_system.h>

#include <android/log.h>
#include <jni.h>
#include <libcd.h>
#include <sys/system_properties.h>

#include "PsyX/PsyX_public.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "android.h"
#include "log.h"

/* The image's files, by the names the activity gave them: their file
   descriptors, open in this process for as long as it runs. */
#define ANDROID_DISC_FILES 8

static struct
{
    char *name;
    int fd;
} android_files[ANDROID_DISC_FILES];
static int android_file_count;

/* PsyCross's opener (PsyX_CDFS_SetOpener): a file the activity gave, as a
   stream of its own (a duplicate of its descriptor, which the stream's
   fclose closes), from its start; any other name as fopen opens it. The
   duplicate shares its place in the file with the descriptor, which only
   one stream at a time reads, each seeking before it reads. */
static void *android_open(const char *name)
{
    int i;

    for (i = 0; i < android_file_count; i++)
    {
        if (strcmp(android_files[i].name, name) == 0)
        {
            int fd = dup(android_files[i].fd);
            FILE *f = fd >= 0 ? fdopen(fd, "rb") : NULL;

            if (!f)
            {
                if (fd >= 0)
                    close(fd);
                alphaville_error("cannot read %s (descriptor %d)", name, android_files[i].fd);
                return NULL;
            }
            fseek(f, 0, SEEK_SET);
            return f;
        }
    }
    return fopen(name, "rb");
}

void alphaville_android_init(int argc, char **argv)
{
    int i;

    /* The back button and gesture open the settings menu (input.c),
       rather than ending the activity, and so the game; GameActivity
       gives a handheld's back button as the system's Back, not as its
       controller's Select. */
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    /* Landscape, either way up: SDL otherwise asks for any orientation for a
       resizable window, over the manifest's sensorLandscape. */
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");

    /* --disc-fd NAME=FD, one for each file of the image the player chose. */
    for (i = 1; i < argc - 1; i++)
    {
        const char *arg = argv[i + 1];
        const char *eq = strrchr(arg, '=');

        if (strcmp(argv[i], "--disc-fd") != 0 || !eq || eq == arg || android_file_count == ANDROID_DISC_FILES)
            continue;
        android_files[android_file_count].name = (char *)malloc((size_t)(eq - arg) + 1);
        if (!android_files[android_file_count].name)
            continue;
        memcpy(android_files[android_file_count].name, arg, (size_t)(eq - arg));
        android_files[android_file_count].name[eq - arg] = 0;
        android_files[android_file_count].fd = atoi(eq + 1);
        android_file_count++;
    }
    if (android_file_count)
        PsyX_CDFS_SetOpener(android_open);
}

void alphaville_android_refused(const char *why)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    jclass cls;
    jmethodID method;
    jbyteArray text;
    jsize n = (jsize)strlen(why);

    if (!env || !activity)
        return;
    cls = (*env)->GetObjectClass(env, activity);
    /* As bytes, which the activity reads as UTF-8: JNI's own strings are
       a modified UTF-8 that a file's name may not be in. */
    method = (*env)->GetMethodID(env, cls, "discRefused", "([B)V");
    if (method)
    {
        text = (*env)->NewByteArray(env, n);
        if (text)
        {
            (*env)->SetByteArrayRegion(env, text, 0, n, (const jbyte *)why);
            (*env)->CallVoidMethod(env, activity, method, text);
            (*env)->DeleteLocalRef(env, text);
        }
    }
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
}

/* The test's loss of the context (android.h). */
static SDL_GLContext android_context;
static int android_watching;
static int android_lose;

/* On the game's thread, as SDL's events are pumped: going to the
   background, SDL then lets the context go (current on no thread) and
   keeps it to make current again on the way back. With the property set,
   it is deleted as the game comes back, before SDL makes it current: SDL
   cannot, and makes another (SDL_RENDER_DEVICE_RESET), as when the device
   lost it. */
static int SDLCALL android_background(void *userdata, SDL_Event *event)
{
    char value[PROP_VALUE_MAX] = "";

    (void)userdata;
    if (event->type == SDL_APP_DIDENTERBACKGROUND && android_context)
    {
        __system_property_get("debug.alphaville.losecontext", value);
        android_lose = strcmp(value, "1") == 0;
    }
    else if (event->type == SDL_APP_DIDENTERFOREGROUND && android_lose && android_context)
    {
        __android_log_print(ANDROID_LOG_INFO, "alphaville",
                            "android: the GL context deleted in the background (debug.alphaville.losecontext)");
        SDL_GL_DeleteContext(android_context);
        android_context = NULL;
        android_lose = 0;
    }
    return 1;
}

void alphaville_android_context(int made)
{
    android_context = made ? SDL_GL_GetCurrentContext() : NULL;
    /* in Android's own log, where the standard output is not */
    if (made && PsyX_ContextsMade())
        __android_log_print(ANDROID_LOG_INFO, "alphaville", "the GL context made again (%u), every object with it",
                            PsyX_ContextsMade());
    if (!android_watching)
    {
        SDL_AddEventWatch(android_background, NULL);
        android_watching = 1;
    }
}

#endif /* __ANDROID__ */
