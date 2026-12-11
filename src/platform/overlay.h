/* The port's overlay (src/platform/overlay.cpp): what it draws over the game's
   picture, at the window's resolution, with Dear ImGui. A note of a setting
   changed by its key, for two seconds, and the settings menu, which the
   menu's key (controls.cfg's key.menu and pad.menu) opens and closes
   (docs/settings.md, "Changed during play"). Nothing is drawn, and ImGui
   not started, until one of them is shown. */
#ifndef ALPHAVILLE_OVERLAY_H
#define ALPHAVILLE_OVERLAY_H

#ifdef __cplusplus
extern "C" {
#endif

/* Hooks the overlay into PsyCross's events and its frames. */
void alphaville_overlay_init(void);

/* The note shown over the picture for two seconds, in place of the last. */
void alphaville_overlay_note(const char *text);

/* The settings menu opened (1) or closed (0); whether it is open. While it
   is, it has the keys and the controller, and the game is given nothing. */
void alphaville_overlay_menu(int open);
int alphaville_overlay_menu_open(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_OVERLAY_H */
