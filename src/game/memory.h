/* The console's memory that the game reaches by address rather than by name
   (Bellissima's docs/port.md): the scratchpad, through SCRATCHPAD(off), and
   a few fixed places in main memory that the programs agree on, through
   FIXED_RAM(addr). memory.c allocates them. */
#ifndef ALPHAVILLE_MEMORY_H
#define ALPHAVILLE_MEMORY_H

#ifdef __cplusplus
extern "C" {
#endif

/* The scratchpad: 1 KB of fast memory at 0x1F800000. The game lays its
   own types over it (Bellissima's GameScratch, Scratch3F24 and others),
   which have pointer members: on a 64-bit host they are larger than the
   1 KB they fill on the console, so the port's is larger. */
#define ALPHAVILLE_SCRATCHPAD_SIZE (sizeof(void *) == 4 ? 0x400 : 0x800)
extern unsigned char alphaville_scratchpad[ALPHAVILLE_SCRATCHPAD_SIZE];

/* Main memory below and around the programs, for the fixed addresses: 2 MB
   from 0x80000000, as the console's. */
#define ALPHAVILLE_RAM_SIZE 0x200000
extern unsigned char alphaville_ram[ALPHAVILLE_RAM_SIZE];

/* The file table the boot program reads to 0x80016800 and the others read
   by the name D_80016800 (memory.c): one object, so FIXED_RAM maps its
   addresses to it. Not an address constant, so only inside functions, where
   the game uses it. */
extern unsigned int *const alphaville_filetab;

/* The arena: the game's memory, the executable's data, in which a
   primitive's tag holds 24 bits of the next one's address and the rest
   comes from where the arena starts (docs/architecture.md, "Primitives").
   Its size is checked when the game starts. */
#define ALPHAVILLE_ARENA_SIZE 0x1000000u

/* Finds the arena and tells PsyCross where it is, before the game starts. */
void alphaville_memory_init(void);

/* Where the arena starts and how long it is (a development build's
   --trace-draw compares it around the game's drawing). */
void alphaville_memory_arena(unsigned char **start, unsigned long *size);

/* A pointer from the 32 bits of it that the game kept in an int (its file
   table, a destination in its CD requests, the addresses in its loaded
   packs): the address with those bits in the arena, else the console's
   main memory copy's (0x80000000 on), else the bits themselves, which are
   the address on a 32-bit host (docs/architecture.md, "64-bit hosts"). */
void *alphaville_ptr32(unsigned int address);

/* Whether an arena from start, size bytes long, would make some 32-bit
   addresses mean two things: the low 32 bits of its addresses, which wrap
   at 4 GB, among the console's main memory's (0x80000000 to 0x80200000).
   alphaville_memory_init stops the game when they would; the executable is
   linked at a fixed address where they do not (docs/architecture.md,
   "64-bit hosts"). */
int alphaville_memory_clashes(unsigned long long start, unsigned long long size);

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
