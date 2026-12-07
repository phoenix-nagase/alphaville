/* A development build's options (develop.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "develop.h"

int alphaville_develop_mission;

/* The game's missions, by their FREE MISSION number: 14, 18 and 20 are not
   missions (the list skips them; their stage is none). */
static int develop_is_mission(long n)
{
    return n >= 1 && n <= 33 && n != 14 && n != 18 && n != 20;
}

#ifdef __EMSCRIPTEN__
/* ?mission=N in the page's address, or 0. */
EM_JS(int, develop_web_mission, (void), {
    const value = new URLSearchParams(window.location.search).get("mission");
    return value ? (parseInt(value, 10) || -1) : 0;
});
#endif

void alphaville_develop_started(int n, const char *name)
{
    printf("alphaville: develop: mission %d (%s)\n", n, name ? name : "?");
}

int alphaville_develop_args(int argc, char **argv)
{
    long mission = 0;
    int i;

    for (i = 1; i < argc - 1; i++)
    {
        if (strcmp(argv[i], "--mission") == 0)
            mission = strtol(argv[i + 1], NULL, 10);
    }
#ifdef __EMSCRIPTEN__
    if (!mission)
        mission = develop_web_mission();
#endif

    if (mission && !develop_is_mission(mission))
    {
        fprintf(stderr, "alphaville: --mission takes 1 to 33, not 14, 18 or 20\n");
        return 0;
    }
    alphaville_develop_mission = (int)mission;
    return 1;
}
