/* The disc for the game: a file read at once (cd.h). */
#include <libcd.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "cd.h"
#include "memory.h"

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

int alphaville_cd_load(CdlLOC *pos, int sectors, void *dest)
{
    int sector = CdPosToInt(pos);
    int done = PsyX_CD_ReadSectors(sector, sectors, cd_host_address(dest));

    if (done != sectors)
        fprintf(stderr, "alphaville: the disc image ends in a file (sector %d, %d of %d read)\n",
                sector, done, sectors);

    return done == sectors;
}
