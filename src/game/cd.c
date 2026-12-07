/* The disc for the game: a file read at once, and the game's calls to the CD
   library that the port adapts (cd.h). */
#define ALPHAVILLE_CD_C

#include <libcd.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "cd.h"
#include "memory.h"

/* The game's callbacks, which the ones given to PsyCross call. Set by the
   game's thread, called from the drive's interrupts. */
static volatile AlphavilleCdCallback cd_ready_callback;
static volatile AlphavilleCdCallback cd_sync_callback;

static void cd_ready(u_char intr, u_char *result)
{
    AlphavilleCdCallback func = cd_ready_callback;

    (void)result;
    if (func)
        func(intr);
}

static void cd_sync(u_char intr, u_char *result)
{
    AlphavilleCdCallback func = cd_sync_callback;

    (void)result;
    if (func)
        func(intr);
}

CdlCB alphaville_CdReadyCallback(AlphavilleCdCallback func)
{
    AlphavilleCdCallback old = cd_ready_callback;

    cd_ready_callback = func;
    CdReadyCallback(func ? cd_ready : NULL);
    /* Only for the game to give back: never called as a CdlCB. */
    return (CdlCB)old;
}

CdlCB alphaville_CdSyncCallback(AlphavilleCdCallback func)
{
    AlphavilleCdCallback old = cd_sync_callback;

    cd_sync_callback = func;
    CdSyncCallback(func ? cd_sync : NULL);
    return (CdlCB)old;
}

/* The console's main memory starts at 0x80000000. The host's memory has
   nothing there in the 32-bit builds the game runs in (on Windows and the
   web it ends below 2 GB, and Linux maps nothing there until it has given
   out most of its space), so such an address is the console's. */
#define CONSOLE_RAM 0x80000000u

static void *cd_host_address(void *madr)
{
    uintptr_t address = (uintptr_t)madr;

    if (address >= CONSOLE_RAM && address - CONSOLE_RAM < ALPHAVILLE_RAM_SIZE)
        return alphaville_ram + (address - CONSOLE_RAM);

    return madr;
}

int alphaville_CdGetSector(void *madr, int size)
{
    return CdGetSector(cd_host_address(madr), size);
}

int alphaville_cd_load(CdlLOC *pos, int sectors, void *dest)
{
    int sector = CdPosToInt(pos);
    int done = PsyX_CD_ReadSectors(sector, sectors, cd_host_address(dest));

    if (done != sectors)
        fprintf(stderr, "alphaville: the disc image ends in a file (sector %d, %d of %d read)\n",
                sector, done, sectors);

    return done == sectors;
}
