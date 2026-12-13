/* Android's part of the platform (docs/android.md): the disc image the
   player chose through the system's document picker, which the activity
   (android/, GameActivity) gives as file descriptors, and what the game
   tells the activity. Built only for Android. */
#ifndef ALPHAVILLE_ANDROID_H
#define ALPHAVILLE_ANDROID_H

#ifdef __cplusplus
extern "C" {
#endif

/* Takes the activity's arguments, before the disc is opened: each
   "--disc-fd NAME=FD" is a file of the image under the name --disc and the
   cue sheet give it, which PsyCross then opens from its descriptor. */
void alphaville_android_init(int argc, char **argv);

/* Tells the activity why the image was refused, which its first screen
   then shows, asking for another. */
void alphaville_android_refused(const char *why);

/* The GL context, current on the game's thread, kept when it is made (1;
   0 when it is lost): with the system property debug.alphaville.losecontext
   set to 1 (adb shell setprop) as the application goes to the background,
   it is deleted while there, as a device that does not keep it does, so
   that SDL makes another as it comes back (SDL_RENDER_DEVICE_RESET) and
   PsyCross makes every object again: a test of that on any device or
   emulator. */
void alphaville_android_context(int made);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_ANDROID_H */
