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
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

/* As the game defines them: boot.c's main is void, pad_read.c's (dat00) int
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

/* Where Exec returns to: the loop in alphaville_run_programs, so that the
   stack does not grow with each switch. */
static jmp_buf program_switch;
static int program_switch_set;
static int program_running = ALPHAVILLE_BOOT;

int alphaville_program_running(void)
{
    return program_running;
}

void alphaville_run_programs(void)
{
    /* volatile: kept across longjmp */
    volatile int program = ALPHAVILLE_BOOT;
    int next;

    next = setjmp(program_switch);
    program_switch_set = 1;
    if (next)
        program = next - 1;
    program_running = program;

    /* TODO: what loading the program did on the console, restore its
       initialised data and clear its cleared data. Until then a program
       started a second time finds its data as it left them. The game
       program starts again after the intro the title replays and after
       each ending, and plays on as on the console without it
       (docs/release.md, "The campaign"): it sets up what it reads, though
       some 280 of its variables then differ from a fresh start (two of
       them initialised: the CD streams' fade). */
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
#ifdef ALPHAVILLE_DEVELOPMENT
            /* On the way to a mission (--mission) or the title's menu
               (--title), the intro movie is passed: the game program
               starts in its place. */
            if (i == ALPHAVILLE_DAT01 && (alphaville_develop_mission || alphaville_develop_title))
                i = ALPHAVILLE_DAT00;
#endif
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
