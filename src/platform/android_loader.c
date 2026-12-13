/* Android's entry (docs/android.md): SDL's activity loads libSDL2.so and
   this small library, libmain.so, and calls SDL_main here in its thread.
   The game, libalphaville.so, is loaded from here, at an address chosen so
   that the low 32 bits of its data's addresses are not the console's main
   memory's.

   The game keeps some addresses in 32-bit words and finds them again from
   their low 32 bits (alphaville_ptr32, src/game/memory.c), which must not
   fall between 0x80000000 and 0x80200000, where the console's memory is
   (docs/architecture.md, "64-bit hosts"). A desktop links the program at
   a fixed address; a library cannot be, and Android loads it wherever its
   address space randomization says, above 4 GB, low bits anywhere: about
   one start in a hundred would stop. Here the space is reserved first,
   chosen again until its low bits are clear of the console's, and the
   library loaded into it (android_dlopen_ext, ANDROID_DLEXT_RESERVED_ADDRESS).
   memory.c still checks, wherever the library is. */
#include <android/dlext.h>
#include <android/log.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>

#define LOADER_LIBRARY "libalphaville.so"
#define LOADER_ENTRY "alphaville_main"
/* Room for the whole library: its code and its data (the arena, under
   16 MB, ALPHAVILLE_ARENA_SIZE); android_dlopen_ext fails if it is larger,
   and the game then says so. */
#define LOADER_ROOM (96u << 20)
#define LOADER_TRIES 16

/* The console's main memory, as memory.c has it (CONSOLE_RAM,
   ALPHAVILLE_RAM_SIZE). */
#define LOADER_CONSOLE_RAM 0x80000000u
#define LOADER_CONSOLE_RAM_SIZE 0x200000u

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "alphaville", __VA_ARGS__)

/* Whether start, size bytes long, has addresses whose low 32 bits are the
   console's (alphaville_memory_clashes, memory.c). */
static int loader_clashes(uintptr_t start, size_t size)
{
    uint32_t low = (uint32_t)start;

    if ((unsigned long long)size >= 0x100000000ull)
        return 1;
    return (uint32_t)(LOADER_CONSOLE_RAM - low) < size || (uint32_t)(low - LOADER_CONSOLE_RAM) < LOADER_CONSOLE_RAM_SIZE;
}

/* The space for the library: LOADER_ROOM bytes, none of them at the
   console's low bits. Those that were are kept while the next is chosen,
   so that the system gives another place, then given back. */
static void *loader_reserve(void)
{
    void *refused[LOADER_TRIES];
    void *room = NULL;
    int n = 0, i;

    while (n < LOADER_TRIES)
    {
        void *p = mmap(NULL, LOADER_ROOM, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);

        if (p == MAP_FAILED)
            break;
        if (!loader_clashes((uintptr_t)p, LOADER_ROOM))
        {
            room = p;
            break;
        }
        refused[n++] = p;
    }
    for (i = 0; i < n; i++)
        munmap(refused[i], LOADER_ROOM);
    if (n)
        LOG("loader: %d places refused, their low bits the console's", n);
    return room;
}

__attribute__((visibility("default"))) int SDL_main(int argc, char **argv)
{
    android_dlextinfo info = { 0 };
    void *room = loader_reserve();
    void *game = NULL;
    int (*entry)(int, char **);

    if (room)
    {
        info.flags = ANDROID_DLEXT_RESERVED_ADDRESS;
        info.reserved_addr = room;
        info.reserved_size = LOADER_ROOM;
        game = android_dlopen_ext(LOADER_LIBRARY, RTLD_NOW, &info);
        if (!game)
            LOG("loader: %s not loaded in its place (%s); loaded where the system says", LOADER_LIBRARY,
                dlerror());
        else
            LOG("loader: %s at %p", LOADER_LIBRARY, room);
    }
    if (!game)
    {
        if (room)
            munmap(room, LOADER_ROOM);
        game = dlopen(LOADER_LIBRARY, RTLD_NOW);
    }
    if (!game)
    {
        __android_log_print(ANDROID_LOG_ERROR, "alphaville", "loader: %s: %s", LOADER_LIBRARY, dlerror());
        return 1;
    }
    entry = (int (*)(int, char **))dlsym(game, LOADER_ENTRY);
    if (!entry)
    {
        __android_log_print(ANDROID_LOG_ERROR, "alphaville", "loader: no %s in %s", LOADER_ENTRY, LOADER_LIBRARY);
        return 1;
    }
    return entry(argc, argv);
}
