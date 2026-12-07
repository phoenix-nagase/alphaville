/* A development build's options (ALPHAVILLE_DEVELOPMENT; docs/release.md,
   "Development builds"), read by develop.c and acted on by the port's
   development versions of game code (develop/<program>/). */
#ifndef ALPHAVILLE_DEVELOP_H
#define ALPHAVILLE_DEVELOP_H

#ifdef __cplusplus
extern "C" {
#endif

/* --mission N: the mission the title starts, 1 to 33 in the order of the
   game's FREE MISSION list (develop/dat00/title_screens.c); 0 for none.
   Cleared once started. */
extern int alphaville_develop_mission;

/* Says that mission n (named so) starts: game code cannot print through
   the host's stdio, whose declarations clash with the game's. */
void alphaville_develop_started(int n, const char *name);

/* Reads the options from the command line (on the web, from the page's
   address: ?mission=N). Returns 0, having said why, for one it cannot
   take. */
int alphaville_develop_args(int argc, char **argv);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_DEVELOP_H */
