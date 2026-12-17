/* One program's part of a release's table (release.h), compiled with that
   program's units for each build of it (cmake/Game.cmake): with its renames,
   so that main and the others here are that build's (usa_dat00__main). The
   build names the part (ALPHAVILLE_PART, alphaville_usa_dat00) and the
   program (ALPHAVILLE_PROGRAM_BOOT, _DAT00, _DAT01). */
#include "release.h"

#if defined(ALPHAVILLE_PROGRAM_BOOT)

/* boot.c's */
void main(void);
extern unsigned char *boot_images[2];

const AlphavilleBootPart ALPHAVILLE_PART = { main, boot_images };

#elif defined(ALPHAVILLE_PROGRAM_DAT00)

#include "extras.h"

/* pad_read.c's main and the screen the game is on */
int main(void);
extern int sys_mode;
/* replace/dat00/hud_targets.c and develop/dat00/flt_main.c */
int alphaville_hud_locked(void);
#ifdef ALPHAVILLE_DEVELOPMENT
int alphaville_develop_steer(double stick[2], double at[3], int *target);
#endif

const AlphavilleDat00Part ALPHAVILLE_PART = {
    main,
    &sys_mode,
    alphaville_extras_mission_name,
    alphaville_extras_aircraft_name,
    alphaville_extras_mission_reached,
    alphaville_extras_aircraft_offered,
    alphaville_hud_locked,
    alphaville_save_edit,
#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_steer,
#else
    0,
#endif
};

#elif defined(ALPHAVILLE_PROGRAM_DAT01)

/* movie.c's */
void main(void);

const AlphavilleDat01Part ALPHAVILLE_PART = { main };

#endif
