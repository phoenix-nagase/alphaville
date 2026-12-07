/* The disc for the game: a file read at once (cd.h). */
#include <libcd.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "cd.h"
#include "memory.h"

int alphaville_cd_load(CdlLOC *pos, int sectors, unsigned int dest)
{
    int sector = CdPosToInt(pos);
    int done = PsyX_CD_ReadSectors(sector, sectors, alphaville_ptr32(dest));

    if (done != sectors)
        fprintf(stderr, "alphaville: the disc image ends in a file (sector %d, %d of %d read)\n",
                sector, done, sectors);

    return done == sectors;
}
