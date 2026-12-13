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

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_ANDROID_H */
