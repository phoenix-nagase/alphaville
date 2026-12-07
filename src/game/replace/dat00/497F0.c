/* The game program's start-up on a 64-bit host.

   Why: the word at 0x80016800 points to the programs' EXEC records, in the
   file table the boot program read. It is a word: on a 64-bit host the low
   32 bits of the address, which Bellissima's reads as a whole pointer. The
   address is found from them here (alphaville_ptr32, memory.h); on a 32-bit
   host they are the address. */
REPLACES(sys_init_files)

void sys_init_files(void)
{
    filetab_set((int *)FIXED_RAM(0x80016804));
    cdld_init();
    sys_exec_base = (struct EXEC *)alphaville_ptr32(*(unsigned int *)FIXED_RAM(0x80016800));
}
