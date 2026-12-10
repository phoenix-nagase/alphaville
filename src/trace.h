/* The motion trace (PsyCross's PsyX_Trace_*, tools/motion.py): what the
   game tells it, and trace=on, which keeps the last frames drawn for F9 to
   write to the player's folder (docs/settings.md). */
#ifndef ALPHAVILLE_TRACE_H
#define ALPHAVILLE_TRACE_H

#ifdef __cplusplus
extern "C" {
#endif

/* The groups of what the game projects (PsyX_Trace_Object), and the
   display lists, by their display slot (PsyX_Trace_List). */
enum
{
    ALPHAVILLE_TRACE_SKY = 1,
    ALPHAVILLE_TRACE_GROUND,
    ALPHAVILLE_TRACE_BUILDINGS,
    ALPHAVILLE_TRACE_OBJECTS, /* the other aircraft, the missiles, the rounds */
    ALPHAVILLE_TRACE_PLAYER,  /* the player's aircraft behind the camera */
    ALPHAVILLE_TRACE_HUD,
    ALPHAVILLE_TRACE_EFFECTS, /* as meshes: the rounds, the smoke, the exhausts, the rain, the stars, the debris */
    ALPHAVILLE_TRACE_LIST = 0x100 /* plus the slot */
};

/* Names the groups and the lists, and keeps the last frames drawn with
   trace=on (anything else, none). */
void alphaville_trace_apply(int on);

/* The frames trace=on keeps: 0 with it off. */
int alphaville_trace_kept(void);

/* F9 with trace=on: the frames kept written to the player's folder, as
   trace-DATE-TIME.txt, and the log says so. */
void alphaville_trace_key(int key, char down);

/* The note for the frame being built in the flight: the frame drawn
   (counted from 0), whether between two of the game's updates, and how far
   (of 4096). */
void alphaville_trace_scene(int frame, int between, int share);

#ifdef __cplusplus
}
#endif

#endif
