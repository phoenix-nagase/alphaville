/* The BIOS calls of bios.h. The memory card's file calls are not used: the
   game's card code is replaced, and its saves are files (src/platform/card.h). */
#define ALPHAVILLE_BIOS_C

/* PsyCross's headers first: its types.h defines NBBY as the C library's
   do, which then redefine it without a warning (theirs are system headers). */
#include <kernel.h>
#include <libapi.h>

#include <string.h>

#include "bios.h"

/* The card's file calls: the game's card code that made them is replaced
   (src/platform/card.h), and its saves are files; these are left to the units' own
   copies of that code, which no longer run, and fail as the BIOS did with
   no card. */
int bios_open(char *name, unsigned int mode)
{
    (void)name;
    (void)mode;
    return -1;
}

int bios_close(int fd)
{
    (void)fd;
    return -1;
}

int bios_read(int fd, void *buf, int n)
{
    (void)fd;
    (void)buf;
    (void)n;
    return -1;
}

int bios_write(int fd, void *buf, int n)
{
    (void)fd;
    (void)buf;
    (void)n;
    return -1;
}

struct DIRENTRY *bios_firstfile(char *name, struct DIRENTRY *dir)
{
    (void)name;
    (void)dir;
    return NULL;
}

struct DIRENTRY *bios_nextfile(struct DIRENTRY *dir)
{
    (void)dir;
    return NULL;
}

int bios_erase(char *name)
{
    (void)name;
    return 0;
}

int bios_format(char *name)
{
    (void)name;
    return 0;
}

static int bios_critical;

int bios_EnterCriticalSection(void)
{
    int was_on = !bios_critical;

    bios_critical = 1;
    return was_on;
}

void bios_ExitCriticalSection(void)
{
    bios_critical = 0;
}
