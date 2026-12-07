/* The console's memory that the game reaches by address rather than by name
   (Bellissima's docs/port.md): the scratchpad, through SCRATCHPAD(off), and
   a few fixed places in main memory that the programs agree on, through
   FIXED_RAM(addr). memory.c allocates them. */
#ifndef ALPHAVILLE_MEMORY_H
#define ALPHAVILLE_MEMORY_H

#ifdef __cplusplus
extern "C" {
#endif

/* The scratchpad: 1 KB of fast memory at 0x1F800000. */
extern unsigned char alphaville_scratchpad[1024];

/* Main memory below and around the programs, for the fixed addresses: 2 MB
   from 0x80000000, as the console's. */
#define ALPHAVILLE_RAM_SIZE 0x200000
extern unsigned char alphaville_ram[ALPHAVILLE_RAM_SIZE];

/* The file table the boot program reads to 0x80016800 and the others read
   by the name D_80016800 (memory.c): one object, so FIXED_RAM maps its
   addresses to it. Not an address constant, so only inside functions, where
   the game uses it. */
extern unsigned int *const alphaville_filetab;

/* Tells PsyCross where the game's memory is, before the game starts: a
   primitive's tag holds 24 bits of the next one's address, the rest comes
   from here (docs/architecture.md, "Primitives"). */
void alphaville_memory_init(void);

#ifdef __cplusplus
}
#endif

/* FIXED_RAM(addr), for each address the game uses: a new one is a compile
   error naming ALPHAVILLE_FIXED_RAM_<addr>, to be added here. */
#define ALPHAVILLE_FIXED_RAM(addr) ALPHAVILLE_FIXED_RAM_##addr
/* The game's state, kept across programs (GameState). */
#define ALPHAVILLE_FIXED_RAM_0x80010000 ((char *)alphaville_ram + 0x10000)
/* The file table: a pointer to the programs' EXEC records, then the table. */
#define ALPHAVILLE_FIXED_RAM_0x80016800 ((char *)alphaville_filetab)
#define ALPHAVILLE_FIXED_RAM_0x80016804 ((char *)alphaville_filetab + 4)
/* The boot program's load area, 1 MB. */
#define ALPHAVILLE_FIXED_RAM_0x800C0000 ((char *)alphaville_ram + 0xC0000)

#endif /* ALPHAVILLE_MEMORY_H */
