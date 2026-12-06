/* The console's memory that the game reaches by address (memory.h). */
#include "memory.h"

unsigned char alphaville_scratchpad[1024];
unsigned char alphaville_ram[ALPHAVILLE_RAM_SIZE];

/* The file table, from 0x80016800 to the start of the game program
   (0x80018000): its first word points to the programs' EXEC records (boot.c,
   sys_init_files), and the table follows. The boot program fills it through
   FIXED_RAM; the game program and the movie player read the first word by
   this name, which Bellissima gives it in both, and the table through
   FIXED_RAM. One object for all three. */
unsigned int D_80016800[(0x80018000 - 0x80016800) / 4];
unsigned int *const alphaville_filetab = D_80016800;
