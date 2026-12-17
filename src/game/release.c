/* The release the disc is, and the port's calls into its programs
   (release.h). */
#include <stdio.h>
#include <string.h>

#include "clock.h"
#include "extras.h"
#include "release.h"

const AlphavilleRelease *alphaville_release = &alphaville_releases[0];

void alphaville_release_choose(int index)
{
    if (index >= 0 && index < alphaville_release_count)
        alphaville_release = &alphaville_releases[index];
    alphaville_clock_set_steps(alphaville_release_steps());
}

int alphaville_release_vblanks(void)
{
    return alphaville_release->pal ? 50 : 60;
}

int alphaville_release_steps(void)
{
    return alphaville_release_vblanks() / 2;
}

const char *alphaville_release_boot_file(void)
{
    static char file[32];

    snprintf(file, sizeof file, "\\%s;1", alphaville_release->boot);
    return file;
}

const char *alphaville_release_code(void)
{
    /* SLUS_004.04: SLUS-00404 */
    static char code[16];
    const char *p = alphaville_release->boot;
    size_t n = 0;

    for (; *p && n + 1 < sizeof code; p++)
    {
        if (*p == '_')
            code[n++] = '-';
        else if (*p != '.')
            code[n++] = *p;
    }
    code[n] = 0;
    return code;
}

/* What the port's code calls by name in the game program (extras.h,
   develop.c), the release's. */
const char *alphaville_extras_mission_name(int mission)
{
    return alphaville_release->dat00_part->extras_mission_name(mission);
}

const char *alphaville_extras_aircraft_name(int aircraft)
{
    return alphaville_release->dat00_part->extras_aircraft_name(aircraft);
}

int alphaville_extras_mission_reached(int mission)
{
    return alphaville_release->dat00_part->extras_mission_reached(mission);
}

int alphaville_extras_aircraft_offered(int aircraft)
{
    return alphaville_release->dat00_part->extras_aircraft_offered(aircraft);
}

int alphaville_hud_locked(void)
{
    return alphaville_release->dat00_part->hud_locked();
}

const char *alphaville_save_edit(AlphavilleSaveEdit *edit, int write)
{
    return alphaville_release->dat00_part->save_edit(edit, write);
}

#ifdef ALPHAVILLE_DEVELOPMENT
int alphaville_develop_steer(double stick[2], double at[3], int *target)
{
    return alphaville_release->dat00_part->develop_steer(stick, at, target);
}
#endif
