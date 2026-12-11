/* The motion trace's groups of what the game projects (PsyX_Trace_Object),
   and the display lists, by their display slot (PsyX_Trace_List); named for
   the trace's file by game.c (src/platform/trace.h). */
#ifndef ALPHAVILLE_TRACE_GROUPS_H
#define ALPHAVILLE_TRACE_GROUPS_H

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

#endif
