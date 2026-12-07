/* The console's memory that the game reaches by address (memory.h). */
#include "memory.h"

#include <libgte.h>
#include <libgpu.h>

/* The linker's names for the start of the executable in memory (Windows)
   and of its data (Linux). */
#if defined(_WIN32)
extern char __ImageBase;
#elif defined(__linux__)
extern char __data_start[];
#endif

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

/* The game's primitives and ordering tables are in its own data and in the
   memory above, all of it this executable's data: PsyCross finds them in
   the 16 MB from the address given here. The web's memory starts at 0, and
   the data is in its first 16 MB. Elsewhere, the start of the executable
   (Windows) or of its data (Linux), which are smaller than that. */
void alphaville_memory_init(void)
{
#if defined(_WIN32)
    PsyX_SetPrimBase(&__ImageBase);
#elif defined(__linux__)
    PsyX_SetPrimBase(__data_start);
#else
    PsyX_SetPrimBase(0);
#endif
}
