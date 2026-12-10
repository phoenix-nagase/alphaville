/* The game program's start-up on a 64-bit host.

   Why: the word at 0x80016800 points to the programs' EXEC records, in the
   file table the boot program read. It is a word: on a 64-bit host the low
   32 bits of the address, which Bellissima's reads as a whole pointer. The
   address is found from them here (alphaville_ptr32, memory.h); on a 32-bit
   host they are the address. */
REPLACES(sys_init_files)
REPLACES(snd_play)

#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

void sys_init_files(void)
{
    filetab_set((int *)FIXED_RAM(0x80016804));
    cdld_init();
    sys_exec_base = (struct EXEC *)alphaville_ptr32(*(unsigned int *)FIXED_RAM(0x80016800));
}

/* --- The HUD's sounds in a frame between (docs/architecture.md, "What the
   clock runs")

   The HUD starts its tones as it is drawn, by timers it counts a frame at
   a time while the game is not paused: the seeker's tone when its count is
   1 (or 4), the warning's when its count equals its mode, the lock's when
   the lock is new. A frame between the game's steps is drawn as when
   paused, the timers standing, and the HUD started the tone again on each
   of them, as it does on the console while the pause menu shows: at 144 a
   second up to five times in a step, each on a voice the game picks anew.
   A tone is at a count of the game's steps: a frame between starts none. */
extern int alphaville_drawing_between; /* flt_main.c */

int snd_play(int a, int b, int c)
{
    if (alphaville_drawing_between)
    {
#ifdef ALPHAVILLE_DEVELOPMENT
        alphaville_develop_event("sound-again", a, "between");
#endif
        return -1;
    }
    return BELLISSIMA(snd_play)(a, b, c);
}
