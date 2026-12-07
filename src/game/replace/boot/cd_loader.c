/* The boot program's file table on a 64-bit host.

   Why: filetab_read fills the file table at 0x80016804, which the three
   programs read: for each of ACE2.DAT and ACE2.STH the count of its
   entries, and the address of its array of entries, in words. A word holds
   the low 32 bits of an address alone on a 64-bit host, and Bellissima's
   reads the arrays back through it to turn their offsets into disc
   positions. Here they are read through the address it was taken from;
   the table keeps its words, from which filetab_entry finds the address
   (../filetab.inc). On a 32-bit host it is Bellissima's. */
REPLACES(filetab_read)
REPLACES(filetab_entry)

int *filetab_read(int *buf, char *a, char *b, char *c)
{
    char *names[3];
    CdlLOC loc[3];
    CdlFILE file;
    int pos;
    int *p;
    int *q;
    SectorEnt *e;
    SectorEnt *ents[2];
    int i;
    int j;
    int n;
    int sectors;
    int size;
    int base;

    filetab_count = buf;
    filetab_entries = buf + 3;
    p = buf + 6;
    names[0] = a;
    names[1] = b;
    names[2] = c;
    for (i = 0; i < 3;) {
        switch ((intptr_t)CdSearchFile(&file, (unsigned char *)names[i])) {
        case -1:
            puts("SearchFalut");
            break;
        case 0:
            printf("File not found %s\n", names[i]);
            SystemError(0x43, 2);
            ChangeTh(0);
            exit(0);
        default:
            loc[i] = file.pos;
            i++;
        }
    }

    sectors = 1;
    for (i = 0; i < 2;) {
        while (CdControlB(2, (unsigned char *)&loc[i], 0) == 0)
            puts("CdlSetloc Falut");
        while (CdRead(sectors, (u_long *)p, 0x80) == 0)
            puts("CdRead Falut");
        if (CdReadSync(0, 0) != 0) {
            puts("Read Error .. retry");
            continue;
        }
        size = ((unsigned int)(p[1] << 3) >> 11) + 1;
        if (sectors < size) {
            sectors = size;
            continue;
        }
        filetab_count[i] = p[1];
        ents[i] = (SectorEnt *)(p + 2);
        filetab_entries[i] = (int)(intptr_t)ents[i];
        i++;
        p += p[1] * 2 + 2;
    }
    filetab_count[2] = 0;
    filetab_entries[2] = p[2];

    for (i = 0; i < 2; i++) {
        n = filetab_count[i];
        if (i == 0)
            base = CdPosToInt((CdlLOC *)&loc[0]);
        else
            base = CdPosToInt((CdlLOC *)&loc[2]);
        e = ents[i];
        for (j = 0; j < n; j++) {
            q = &e->sector;
            CdIntToPos(q[j * 2] + base, (CdlLOC *)&pos);
            q[j * 2] = pos;
        }
    }
    return p;
}

#include "../filetab.inc"
