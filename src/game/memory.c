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
#elif defined(__ANDROID__)
#include <link.h>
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
/* The game's heap: each release's units define sys_heap, 0x138800 bytes, as
   a common (cmake/Game.cmake, SHARES), and the linker keeps the largest of
   the definitions, this one. */
#if defined(_MSC_VER)
char sys_heap[ALPHAVILLE_HEAP_SIZE];
#else
__attribute__((common, aligned(8))) char sys_heap[ALPHAVILLE_HEAP_SIZE];
#endif

int alphaville_heap_console_next = -1;

/* The blocks whose host size is not their console size, in the order taken
   (so by offset): where, and the bytes beyond the console's. A flight has
   a few dozen. */
static struct
{
    long offset;
    int over;
} heap_blocks[512];
static int heap_count;
static int heap_over;

int alphaville_heap_taken(long offset, int host)
{
    int console = alphaville_heap_console_next;

    alphaville_heap_console_next = -1;
    while (heap_count > 0 && heap_blocks[heap_count - 1].offset >= offset)
        heap_over -= heap_blocks[--heap_count].over;
    if (console >= 0 && console != host && host > 0)
    {
        if (heap_count == (int)(sizeof(heap_blocks) / sizeof(heap_blocks[0])))
        {
            alphaville_log("memory: more than %d blocks of the heap larger than the console's",
                           heap_count);
            return heap_over;
        }
        heap_blocks[heap_count].offset = offset;
        heap_blocks[heap_count].over = host - console;
        heap_count++;
        heap_over += host - console;
    }
    return heap_over;
}

int alphaville_heap_over(void)
{
    return heap_over;
}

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
   0, and the data is in its first 16 MB. Elsewhere, the executable's
   written sections (Windows), its data (Linux) or its data segment
   (macOS), or the library's written segments (Android), which are smaller
   than that. */
#if defined(__ANDROID__)
/* Android: the game is a shared library (docs/android.md), whose data has
   no names of the linker's. Its loaded segments that are written, from the
   first to the end of the last: the library's own, the one this file's
   memory is in. */
static int memory_library_data(struct dl_phdr_info *info, size_t size, void *data)
{
    uintptr_t *range = (uintptr_t *)data; /* in: an address of ours; out: the start and the end */
    uintptr_t lo = UINTPTR_MAX, hi = 0;
    int ours = 0;
    int i;

    (void)size;
    for (i = 0; i < info->dlpi_phnum; i++)
    {
        const ElfW(Phdr) *ph = &info->dlpi_phdr[i];
        uintptr_t start = info->dlpi_addr + ph->p_vaddr, end = start + ph->p_memsz;

        if (ph->p_type != PT_LOAD)
            continue;
        if (range[0] >= start && range[0] < end)
            ours = 1;
        if (ph->p_flags & PF_W)
        {
            lo = start < lo ? start : lo;
            hi = end > hi ? end : hi;
        }
    }
    if (!ours || hi == 0)
        return 0;
    range[1] = lo;
    range[2] = hi;
    return 1;
}
#endif

void alphaville_memory_arena(unsigned char **start, unsigned long *size)
{
    *start = (unsigned char *)arena_start;
    *size = (unsigned long)arena_size;
}

void alphaville_memory_init(void)
{
#if defined(_WIN32)
    /* The image's sections that are written, from the first to the end of
       the last, from its PE header: e_lfanew at 0x3C gives the NT headers,
       whose file header (at 4) has NumberOfSections at 2 and
       SizeOfOptionalHeader at 16; the section table follows the optional
       header (at 0x18), 40 bytes a section: VirtualSize at 8,
       VirtualAddress at 12, Characteristics at 36 (IMAGE_SCN_MEM_WRITE,
       0x80000000). Not the whole image: its code, every release's, would
       take the 16 MB. */
    const unsigned char *image = (const unsigned char *)&__ImageBase;
    const unsigned char *nt = image + *(const int32_t *)(image + 0x3C);
    const unsigned char *section = nt + 0x18 + *(const uint16_t *)(nt + 4 + 16);
    unsigned sections = *(const uint16_t *)(nt + 4 + 2), i;
    uint32_t lo = UINT32_MAX, hi = 0;

    for (i = 0; i < sections; i++, section += 40)
    {
        uint32_t size = *(const uint32_t *)(section + 8), address = *(const uint32_t *)(section + 12);

        if (!(*(const uint32_t *)(section + 36) & 0x80000000u))
            continue;
        lo = address < lo ? address : lo;
        hi = address + size > hi ? address + size : hi;
    }
    arena_start = (uintptr_t)image + (hi ? lo : 0);
    arena_size = hi ? hi - lo : 0;
#elif defined(__APPLE__)
    unsigned long size;
    arena_start = (uintptr_t)getsegmentdata(&_mh_execute_header, "__DATA", &size);
    arena_size = size;
#elif defined(__ANDROID__)
    uintptr_t range[3] = { (uintptr_t)alphaville_ram, 0, 0 };

    dl_iterate_phdr(memory_library_data, range);
    arena_start = range[1];
    arena_size = range[2] - range[1];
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
