/* The game program's card driver, started and stopped here: saves are
   files (../card.inc), so there is none to start or stop, and no card
   events to open. */
REPLACES(card_init)
REPLACES(card_stop)

void card_init(int pad)
{
    (void)pad;
}

void card_stop(void)
{
}
