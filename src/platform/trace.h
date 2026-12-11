/* The motion trace (PsyCross's PsyX_Trace_*, tools/motion.py): the names
   of the game's groups, the note of each frame, and trace=on, which keeps
   the last frames drawn for F9 to write to the player's folder
   (docs/settings.md). */
#ifndef ALPHAVILLE_TRACE_H
#define ALPHAVILLE_TRACE_H

#ifdef __cplusplus
extern "C" {
#endif

/* A group of what the game projects (PsyX_Trace_Object) or a display
   list (PsyX_Trace_List), by the number the game gives PsyCross, and its
   name in the trace's file. */
typedef struct
{
    int group;
    const char *name;
} AlphavilleTraceName;

/* The game's groups and lists, named when the trace is first applied: the
   table is kept, not copied. */
void alphaville_trace_names(const AlphavilleTraceName *names, int count);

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
