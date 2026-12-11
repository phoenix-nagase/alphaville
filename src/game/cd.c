/* The disc for the game: a file read at once (cd.h). */
#include <libcd.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "cd.h"
#include "memory.h"
#include "../platform/log.h"

int alphaville_cd_load(CdlLOC *pos, int sectors, unsigned int dest)
{
    int sector = CdPosToInt(pos);
    int done = PsyX_CD_ReadSectors(sector, sectors, alphaville_ptr32(dest));

    if (done != sectors)
        alphaville_error("the disc image ends in a file (sector %d, %d of %d read)",
                sector, done, sectors);

    return done == sectors;
}
