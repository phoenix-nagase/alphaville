/* An entry of the file table, for the three programs' copies of
   cd_loader.c (boot/, dat00/ and dat01/cd_loader.c include this after their
   REPLACES line; the copies' names and types are the same).

   Why: the file table (at 0x80016804, which the boot program fills and the
   three read) is words: for each of ACE2.DAT and ACE2.STH the count of its
   entries, and the address of its array of entries. On a 64-bit host a
   word holds the low 32 bits of that address alone (filetab_read, in the
   boot program), from which the address is found (alphaville_ptr32,
   memory.h); on a 32-bit host it is the address. */
int *filetab_entry(unsigned int type, unsigned int idx)
{
    if (type < 4 && idx < (unsigned int)filetab_count[type])
        return (int *)alphaville_ptr32((unsigned int)filetab_entries[type]) + idx * 2;
    return 0;
}
