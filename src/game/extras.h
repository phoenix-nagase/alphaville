/* The Extras (docs/extras.md): the level select, which starts any mission
   in any of the player's aircraft from the title, and the game's own model
   viewer (its MODEL DISPLAY), both from the settings menu's Extras, a
   group of the menu's (src/platform/overlay.h) that extras_menu.cpp draws.
   extras.c is the host's side: the request the menu makes, what the game
   says of it, the viewer's turns by the mouse and the look. The game's side, which starts them from the title's
   menu and tells the menu the missions, the aircraft and what the save
   has reached, is src/game/replace/dat00/title_screens.c. */
#ifndef ALPHAVILLE_EXTRAS_H
#define ALPHAVILLE_EXTRAS_H

#ifdef __cplusplus
extern "C" {
#endif

/* The missions, by their FREE MISSION number (1 to 33; 14, 18 and 20 are
   not missions), and the aircraft the player can fly, by the game's type
   (0 to 23: the NORMAL line-up's 16, then the EXTRA line-up's 8 more). */
enum
{
    ALPHAVILLE_EXTRAS_MISSIONS = 33,
    ALPHAVILLE_EXTRAS_AIRCRAFT = 24
};

/* What the menu asks of the title, taken at its next frame at the top
   menu: a mission (mission 1 to 33) at a level (0 EASY, 1 NORMAL, 2 HARD)
   in an aircraft (its type, or -1 for the one the game's aircraft
   selection would start on), flown at once (fly 1) or through the
   mission's briefing and aircraft selection (0); or the model viewer
   (viewer 1). Cleared when taken. */
typedef struct
{
    int mission;
    int level;
    int aircraft;
    int fly;
    int viewer;
} AlphavilleExtrasRequest;
extern AlphavilleExtrasRequest alphaville_extras_request;

/* Asks for a mission, or for the viewer (as above); 0 when the game is not
   at the title's top menu, where they start. */
int alphaville_extras_start(int mission, int level, int aircraft, int fly);
int alphaville_extras_viewer(void);

/* Whether the game is at the title's top menu now (the game says so at
   each of its frames there, alphaville_extras_at_title; frame.c clears it
   once the frame is shown). */
int alphaville_extras_title(void);
void alphaville_extras_at_title(void);
void alphaville_extras_frame(void);

/* The game's side (title_screens.c): a mission's name, or NULL for a
   number that is not a mission; an aircraft's; whether the save has
   reached the mission and offers the aircraft, as the FREE MISSION list
   and its aircraft selection do (with FREE MISSION itself, which the game
   offers after the campaign is won in both line-ups): a start of one the
   save has not reached leaves the save's progress as it was. */
const char *alphaville_extras_mission_name(int mission);
const char *alphaville_extras_aircraft_name(int aircraft);
int alphaville_extras_mission_reached(int mission);
int alphaville_extras_aircraft_offered(int aircraft);
int alphaville_extras_free_mission(void);

/* What the game's side says, in the log: a mission started from the level
   select (trial 1: the save's progress is put back when the title comes
   again); the progress put back, and how many of its bytes the flight had
   changed, and its digest; the viewer's states (what: "opened", "model",
   "turned", "closed"), its list's entry and its name, the model shown of
   how many, its turns (in the game's angles, 4096 a turn), its distance,
   and the faces its last frame drew as meshes (vertices=native: brief_main.c,
   mmdl_draw_gt). */
void alphaville_extras_started(int mission, const char *name, int level, int aircraft, const char *aircraft_name,
                               int fly, int trial);
void alphaville_extras_restored(int changed, unsigned int digest);
void alphaville_extras_viewer_said(const char *what, int entry, const char *name, int model, int count, int yaw,
                                   int pitch, int distance, int meshes);

/* The viewer's turns since the last call, from the mouse dragged over the
   window (the menu closed) and the look (controls.cfg's lookx and looky),
   in the game's angles; and
   the wheel's steps toward the model. Once a frame of the viewer. */
void alphaville_extras_viewer_turns(int *yaw, int *pitch, int *closer);

/* Whether the game's viewer shows a model now (the game's side says so at
   each of its frames: the overlay's mouse events turn it then). */
extern int alphaville_extras_viewing;

/* An SDL event (an SDL_Event*) the overlay does not take: the mouse's,
   while the viewer shows a model. 1 when taken. */
int alphaville_extras_event(const void *event);

/* The Extras' rows in the settings menu, and the event hook above,
   registered with the overlay (extras_menu.cpp). */
void alphaville_extras_menu_register(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_EXTRAS_H */
