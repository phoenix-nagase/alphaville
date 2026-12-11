/* The console's memory that the game reaches by address (memory.h). */
#include "memory.h"
#include "../platform/log.h"

#include <libgte.h>
#include <libgpu.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Where the executable's data is: the linker's names for the start of the
   executable in memory (Windows) and of its data and its end (Linux), and
   the data segment (macOS). */
#if defined(_WIN32)
extern char __ImageBase;
#elif defined(__APPLE__)
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#elif defined(__linux__) && !defined(__EMSCRIPTEN__)
extern char __data_start[];
extern char _end[];
#endif

unsigned char alphaville_scratchpad[ALPHAVILLE_SCRATCHPAD_SIZE];
unsigned char alphaville_ram[ALPHAVILLE_RAM_SIZE];

/* The file table, from 0x80016800 to the start of the game program
   (0x80018000): its first word points to the programs' EXEC records (boot.c,
   sys_init_files), and the table follows. The boot program fills it through
   FIXED_RAM; the game program and the movie player read the first word by
   this name, which Bellissima gives it in both, and the table through
   FIXED_RAM. One object for all three. */
unsigned int D_80016800[(0x80018000 - 0x80016800) / 4];
unsigned int *const alphaville_filetab = D_80016800;

/* The arena: the executable's data, where the game's own data and the
   memory above are (memory.h). */
static uintptr_t arena_start;
static uintptr_t arena_size;

/* The console's main memory (cd.c): its addresses are the copy's above. */
#define CONSOLE_RAM 0x80000000u

void *alphaville_ptr32(unsigned int address)
{
    uint32_t offset = (uint32_t)(address - (uint32_t)arena_start);

    if (address == 0)
        return NULL;
    /* The arena first: the low 32 bits of one of its addresses may look
       like the console's. */
    if (offset < arena_size)
        return (void *)(arena_start + offset);
    if (address - CONSOLE_RAM < ALPHAVILLE_RAM_SIZE)
        return alphaville_ram + (address - CONSOLE_RAM);
    return (void *)(uintptr_t)address;
}

int alphaville_memory_clashes(unsigned long long start, unsigned long long size)
{
    uint32_t low = (uint32_t)start;

    if (size == 0)
        return 0;
    if (size >= 0x100000000ull)
        return 1;
    /* Two ranges on the 32-bit circle meet when either starts in the
       other. */
    return (uint32_t)(CONSOLE_RAM - low) < size
        || (uint32_t)(low - CONSOLE_RAM) < ALPHAVILLE_RAM_SIZE;
}

/* The game's primitives and ordering tables are in the arena, all of it
   this executable's data: PsyCross finds them in the 16 MB from its start
   (the tags' 24 bits), and the addresses the game keeps in 32 bits are
   found in it the same way (alphaville_ptr32). The web's memory starts at
   0, and the data is in its first 16 MB. Elsewhere, the start of the
   executable (Windows), of its data (Linux) or its data segment (macOS),
   which are smaller than that. */
void alphaville_memory_arena(unsigned char **start, unsigned long *size)
{
    *start = (unsigned char *)arena_start;
    *size = (unsigned long)arena_size;
}

void alphaville_memory_init(void)
{
#if defined(_WIN32)
    /* The image's size, from its PE header: e_lfanew at 0x3C gives the NT
       headers, whose optional header (at 0x18) has SizeOfImage at 0x38. */
    const unsigned char *image = (const unsigned char *)&__ImageBase;
    const unsigned char *nt = image + *(const int32_t *)(image + 0x3C);
    arena_start = (uintptr_t)image;
    arena_size = *(const uint32_t *)(nt + 0x18 + 0x38);
#elif defined(__APPLE__)
    unsigned long size;
    arena_start = (uintptr_t)getsegmentdata(&_mh_execute_header, "__DATA", &size);
    arena_size = size;
#elif defined(__linux__) && !defined(__EMSCRIPTEN__)
    arena_start = (uintptr_t)__data_start;
    arena_size = (uintptr_t)_end - (uintptr_t)__data_start;
#else
    arena_start = 0;
    arena_size = (uintptr_t)alphaville_ram + ALPHAVILLE_RAM_SIZE;
#endif
    if (arena_size > ALPHAVILLE_ARENA_SIZE)
    {
        alphaville_error("the game's memory is %lu bytes, more than the %u "
                "a primitive's tag reaches", (unsigned long)arena_size,
                (unsigned)ALPHAVILLE_ARENA_SIZE);
        exit(1);
    }
    if (alphaville_memory_clashes(arena_start, arena_size))
    {
        alphaville_error("the game's memory is at 0x%llx, where the low 32 bits "
                "of its addresses look like the console's (0x%x to 0x%x); this build "
                "must be linked at a fixed address (docs/architecture.md, \"64-bit hosts\")",
                (unsigned long long)arena_start, CONSOLE_RAM,
                CONSOLE_RAM + ALPHAVILLE_RAM_SIZE);
        exit(1);
    }
    PsyX_SetPrimBase((void *)arena_start);
}
