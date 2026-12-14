/* The boot program's card code: saves are files (../card.inc says how);
   there is no card driver to start or stop. The boot program reads the
   save, to take its settings, before the game program starts. */
REPLACES(card_init)
REPLACES(card_stop)
REPLACES(card_load_dir)
REPLACES(card_dir_count)
REPLACES(card_read_file)
/* The USA release's alone: the others' boot programs do without them
   (card.inc defines them all the same). */
#if !defined(REGION_EUROPE) && !defined(REGION_JAPAN)
REPLACES(card_check)
REPLACES(card_write_file)
REPLACES(card_format)
#endif

#include "../card.inc"

void card_init(int pad)
{
    (void)pad;
}

void card_stop(void)
{
}
