/* The memory card's calls as files (src/platform/card.h), for the replacements of
   the units with the card code (boot/save_card.c, dat00/save_card.c). The
   game's calls above them (the save's header, its checksums, the retries
   and the statuses the menus show) are kept; what they called was the card
   driver's, through BIOS calls and the card's events, which the port no
   longer imitates. card_dir is the program's table of the card's files,
   which card_dir_has_file and card_free_blocks read. */
#include "../../platform/card.h"
#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

/* card_dir's length: the files a card holds at most. */
#define CARD_DIR_MAX 15

/* 1, the card is there, or -1, there is none (no folder for it). The
   console's other answers, a card just put in (2) and an error (-3), do
   not arise. */
int card_check(int port, int slot)
{
    return alphaville_card_check(port, slot) ? 1 : -1;
}

/* As card_check: a folder is always formatted, and its files are listed
   when card_dir_count asks. */
int card_load_dir(int port, int slot)
{
    return card_check(port, slot);
}

/* Lists the card's files into card_dir; returns how many there are. */
int card_dir_count(int port, int slot)
{
    AlphavilleCardFile files[CARD_DIR_MAX];
    int count = alphaville_card_dir(port, slot, files, CARD_DIR_MAX);
    int i;

    /* By hand: the boot program's unit declares memcpy with its own
       types. */
    for (i = 0; i < count; i++)
    {
        struct DIRENTRY entry = { { 0 } };
        int j;

        for (j = 0; j < ALPHAVILLE_CARD_NAME && files[i].name[j]; j++)
            entry.name[j] = files[i].name[j];
        entry.size = files[i].size;
        card_dir[i] = entry;
    }
    return count;
}

/* Reads `blocks` blocks of a file; 0 on success, else -1. A development
   build says which file and how it went (the tests of the releases' saves,
   which each look for their own). */
int card_read_file(int port, int slot, char *name, void *buf, int blocks)
{
    int result = alphaville_card_read(port, slot, name, buf, blocks * ALPHAVILLE_CARD_BLOCK);

#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_card("read", port, name, blocks, result);
#endif
    return result;
}

/* Writes `blocks` blocks as a file, made first if `create` is 1; 0 on
   success, else -1. Said in a development build, as a read. */
int card_write_file(int port, int slot, char *name, void *buf, int blocks, int create)
{
    int result = alphaville_card_write(port, slot, name, buf, blocks * ALPHAVILLE_CARD_BLOCK,
                                       create == 1);

#ifdef ALPHAVILLE_DEVELOPMENT
    alphaville_develop_card("wrote", port, name, blocks, result);
#endif
    return result;
}

/* A folder needs no format: 1, done, when the card is there. */
int card_format(int port, int slot)
{
    return card_check(port, slot);
}
