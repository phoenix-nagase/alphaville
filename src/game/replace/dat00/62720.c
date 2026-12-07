/* The game program's card code: saves are files (../card.inc says how).
   Its card_init and card_stop are in 616E4.c. */
REPLACES(card_check)
REPLACES(card_load_dir)
REPLACES(card_dir_count)
REPLACES(card_read_file)
REPLACES(card_write_file)
REPLACES(card_format)

#include "../card.inc"
