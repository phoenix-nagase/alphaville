/* What the frames cost, for a player to send back: --frame-report SECONDS,
   in every build (docs/release.md). Every SECONDS of the window's frames a
   line in the log (Alphaville.log) and on the standard error: the window's
   size in pixels, the settings that change what a frame costs, the frames
   and frames a second, and the medians and 90th percentiles in
   milliseconds of a frame's time (from the last frame to it), of the main
   thread's CPU time and of the GPU's (a timer query about the frame's GL
   commands), the GL's draw calls and vertices a frame, and the far
   ground's averaged copies made (PsyX_Mesh_FarCounts). */
#ifndef ALPHAVILLE_FRAME_REPORT_H
#define ALPHAVILLE_FRAME_REPORT_H

/* --frame-report SECONDS, 1 to 60; 0 for a wrong one, said in the log */
int alphaville_frame_report_args(int argc, char **argv);

/* Whether it was given */
int alphaville_frame_report_on(void);

/* Each frame, after it is shown */
void alphaville_frame_report_frame(void);

#endif
