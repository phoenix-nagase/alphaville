/* The port's overlay (overlay.cpp): what it draws over the game's picture,
   at the window's resolution, with Dear ImGui. A note of a setting changed
   by its key, for two seconds, and the settings menu, which the menu's key
   (controls.cfg's key.menu and pad.menu) opens and closes (docs/settings.md,
   "Changed during play"), and the touch controls while they are shown
   (touch.h), whose fingers it hands them from SDL's events. Nothing is
   drawn, and ImGui not started, until one of them is shown.

   The menu lists the settings (settings.h) by their kinds, in the order
   the game gives the kinds, and after a kind's settings the game's groups
   of that kind: rows of its own, which it draws with Dear ImGui. */
#ifndef ALPHAVILLE_OVERLAY_H
#define ALPHAVILLE_OVERLAY_H

#ifdef __cplusplus
extern "C" {
#endif

/* Hooks the overlay into PsyCross's events and its frames. */
void alphaville_overlay_init(void);

/* The note shown over the picture for two seconds, in place of the last. */
void alphaville_overlay_note(const char *text);

/* For a test's script: the menu's pointer at (x, y), the window's
   coordinates, from the next frame on, whatever the system's pointer does
   (ImGui's SDL backend otherwise takes the system's while the window has
   the keyboard and not the pointer). */
void alphaville_overlay_pointer(float x, float y);

/* The settings menu opened (1) or closed (0); whether it is open. While it
   is, it has the keys and the controller, and the game is given nothing. */
void alphaville_overlay_menu(int open);
int alphaville_overlay_menu_open(void);

/* The menu's kinds, in its order: the settings' kinds and the groups'. The
   list is kept, not copied. Without it, the kinds in the order the
   settings' table first has them, then the groups'. */
void alphaville_overlay_kinds(const char *const *kinds, int count);

/* A group of the game's: `draw` draws its rows with Dear ImGui, after the
   settings of its kind, under the kind's heading even when it has none. */
void alphaville_overlay_group(const char *kind, void (*draw)(void));

/* An optional game tab beside Settings, with its own scrolling content. */
void alphaville_overlay_tab(const char *name, void (*draw)(void));

/* For a group's item just drawn (ImGui's last): under the keys' or the
   controller's focus, or the pointer, `help` is shown below the list; when
   the focus comes to it, the log says "menu: at NAME" (for a test). */
void alphaville_overlay_item(const char *name, const char *help);

/* The GL context lost (made 0) and made again (1) (PsyX_SetContextHook):
   ImGui's objects forgotten, then made again. */
void alphaville_overlay_context(int made);

/* The game's hook for SDL's events (an SDL_Event*) while the menu is
   closed, before the settings' keys: it returns 1 for an event it took. */
void alphaville_overlay_events(int (*hook)(const void *event));

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_OVERLAY_H */
