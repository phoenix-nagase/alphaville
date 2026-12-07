/* The three programs in one executable (programs.h). Each program's main is
   renamed by its game_renames.h to <program>__main; game_programs.h, written
   by the build from Bellissima's symbol files, gives their entry points,
   which is what an EXEC record names. */
#define ALPHAVILLE_PROGRAMS_C

#include <kernel.h>

#include <setjmp.h>
#include <stdio.h>

#include "programs.h"
#include "game_programs.h"
#include "memory.h"

/* As the game defines them: boot.c's main is void, 47220.c's (dat00) int
   and movie.c's (dat01) void. The types must agree with the definitions'
   (WebAssembly checks them); dat00's goes through run_dat00. */
void boot__main(void);
int dat00__main(void);
void dat01__main(void);

static void run_dat00(void)
{
    dat00__main();
}

static const struct
{
    const char *name;
    unsigned int start;
    void (*main)(void);
} programs[ALPHAVILLE_PROGRAMS] = {
    { "boot", ALPHAVILLE_BOOT_START, boot__main },
    { "dat00", ALPHAVILLE_DAT00_START, run_dat00 },
    { "dat01", ALPHAVILLE_DAT01_START, dat01__main },
};

/* save_card.c's pointer to the game's state, which Bellissima initialises
   with the state's console address, 0x80010000, rather than through
   FIXED_RAM (its docs/port.md): until it does, the port points it at its
   copy of that memory before the boot program runs. Declared without the
   game's type, which only the game's units know. */
extern void *sys_data;

/* Where Exec returns to: the loop in alphaville_run_programs, so that the
   stack does not grow with each switch. */
static jmp_buf program_switch;
static int program_switch_set;

void alphaville_run_programs(void)
{
    /* volatile: kept across longjmp */
    volatile int program = ALPHAVILLE_BOOT;
    int next;

    sys_data = ALPHAVILLE_FIXED_RAM_0x80010000;

    next = setjmp(program_switch);
    program_switch_set = 1;
    if (next)
        program = next - 1;

    /* TODO: what loading the program did on the console, restore its
       initialised data and clear its cleared data. Until then a program
       started a second time finds its data as it left them. */
    printf("alphaville: %s: main\n", programs[program].name);
    programs[program].main();
    printf("alphaville: %s: main returned\n", programs[program].name);
}

int alphaville_Exec(struct EXEC *exec, int argc, char **argv)
{
    int i;

    (void)argc;
    (void)argv;

    for (i = 0; i < ALPHAVILLE_PROGRAMS; i++)
    {
        if (exec && exec->pc0 == programs[i].start)
        {
            printf("alphaville: Exec %s\n", programs[i].name);
            if (program_switch_set)
                longjmp(program_switch, i + 1);
        }
    }

    /* The BIOS's Exec returns 0 when it cannot start the program. */
    printf("alphaville: Exec of an unknown program (pc0 %08X)\n",
           exec ? exec->pc0 : 0);
    return 0;
}
