/* The CD queue's update with files read at once, for the three programs'
   copies of cd_queue.c (boot/, dat00/ and dat01/cd_queue.c include this
   after their REPLACES line; the copies' names and types are the same).

   Why: the game loads its files (the programs and the ACE2.DAT entries: a
   list from cdq_load_list or one from cdq_load_entry) through its CD loader,
   a state machine of drive commands, their interrupts and one sector per
   interrupt at the drive's 150 a second. The files are in the player's image
   on a disk or in memory; there is no drive to wait for.

   cdq_update runs once a vertical blank (from the loader's cdld_vsync). When
   a load is waiting and the loader is idle, this one reads every file of the
   list straight from the image (alphaville_cd_load) and calls the load's
   callback, in the same vertical blank; the game sees a load that took one.
   Everything else is Bellissima's: streams (XA audio) and their fades, which
   stay on the drive until the port has sound, and whatever the loader is
   still busy with. */
void cdq_update(void)
{
    /* The queue is in load mode (cdq_set_load_area: 0x40000000, and not the
       stream list's top bit), with a load (0x10000) or a stop (2) asked, and
       the loader is doing nothing. cdld_poll is Bellissima's first step
       too: when it has just finished something here, Bellissima's update
       below sees it idle, which it treats the same. */
    if (cdq_flags >= 0 && (cdq_flags & 0x40000000) && (cdq_flags & 0x10002) &&
        cdld_poll() == 0) {
        if (cdq_flags & 2) {
            /* As Bellissima's with an idle loader: only the last file is
               left. */
            cdq_load_index = cdq_count - 1;
            cdq_flags &= ~2;
        } else {
            for (; cdq_load_index < cdq_count; cdq_load_index++) {
                CdldRequest *q = &cdq_list[cdq_load_index];
                FileEnt *file = (FileEnt *)q->entry;

                /* The length is in words; the position is the entry's
                   second word. */
                alphaville_cd_load((CdlLOC *)(q->entry + 1),
                                   (int)((((unsigned int)file->len << 2) - 1) >> 11) + 1,
                                   (unsigned int)q->dest);
            }
            cdq_load_index = cdq_count - 1;
            cdq_flags &= ~0x10000;
            cdq_state = 0;
            if (cdq_load_callback)
                ((void (*)(void))cdq_load_callback)();
        }
        return;
    }

    BELLISSIMA(cdq_update)();
}

/* As Bellissima's, with the addresses at full width.

   Why: the files of a list are placed one after the other from
   cdq_area_base, a host address, which Bellissima's counts in 32 bits
   (unsigned int, as the console's addresses are) and compares with the
   area's limit, a host address too. On a 64-bit host those 32 bits are
   not the address. The places are counted here at full width, and each id
   is replaced by its file's whole address, which the game reads back as a
   pointer. The request's destination stays 32 bits, as the CD loader keeps
   it: the low bits of the address, which alphaville_ptr32 (memory.h) finds
   the address from. On a 32-bit host it is Bellissima's. */
int cdq_load_list(intptr_t *ids, unsigned int n, intptr_t arg)
{
    intptr_t *p;
    CdldRequest rec[60];
    CdldRequest *ptrs[60];
    unsigned int i;
    int *e;
    unsigned int v;
    unsigned int len;
    uintptr_t pos = 0; /* a mode other than 0 or 1 leaves it so on every platform */
    uintptr_t x;
    uintptr_t y;

    if (!(cdq_flags & 0x40000000) && cdq_state != 0)
        return 0;
    if (n >= 61)
        return 0;
    p = ids;
    x = cdq_area_base;
    y = cdq_area_top;
    for (i = 0; i < n; i++, p++) {
        ptrs[i] = &rec[i];
        e = filetab_entry(0, *p);
        rec[i].entry = (unsigned int *)e;
        v = *e;
        len = (((v & 0x0FFFFFFF) * 4 - 1) >> 11) + 1;
        switch (v >> 28) {
        case 0:
            pos = x;
            x = pos + (len << 11);
            if (x >= (uintptr_t)cdq_area_limit) {
                puts("Not enough mem");
                SystemError(0x43, 0xC);
                ChangeTh(0);
                exit(0);
            }
            break;
        case 1:
            pos = y - (len << 11);
            y = pos;
            if (pos < (uintptr_t)cdq_area_limit) {
                puts("Not enough mem");
                SystemError(0x43, 0xC);
                ChangeTh(0);
                exit(0);
            }
            break;
        }
        rec[i].mode = 0;
        rec[i].dest = (int)pos;
        *p = (intptr_t)pos;
    }
    cdq_sort(ptrs, 0, n - 1);
    for (i = 0; i < n; i++)
        cdq_list[i] = *ptrs[i];
    cdq_load_index = 0;
    cdq_count = n;
    cdq_load_callback = arg;
    cdq_flags |= 0x10000;
    return 1;
}
