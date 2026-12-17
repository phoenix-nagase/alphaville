/* Saves as files (docs/architecture.md, "Saves"): the memory cards are
   folders of the player's folder (prefs.h), card1 for the card in the first
   port and card2 for the second's, and each file of a card is a file there
   under its name on the card ("BASLUS-00404ACECMBT2"), holding what the
   game wrote to it: its 8 KB blocks, header and icon first. The game's card
   code is replaced by calls of these (src/game/replace/), so no card image,
   BIOS call or event is involved; each call is done when it returns. */
#ifndef ALPHAVILLE_CARD_H
#define ALPHAVILLE_CARD_H

#ifdef __cplusplus
extern "C" {
#endif

/* A card's block: the unit of a file's size. */
#define ALPHAVILLE_CARD_BLOCK 8192

/* A card's files have names of 20 characters at most. */
#define ALPHAVILLE_CARD_NAME 20

typedef struct
{
    char name[ALPHAVILLE_CARD_NAME + 1];
    int size; /* in bytes, whole blocks */
} AlphavilleCardFile;

/* Whether there is a card in port `port` (0 or 1), slot `slot` (0; a
   multitap's other slots have none): 1 when its folder is there or can be
   made. */
int alphaville_card_check(int port, int slot);

/* Lists the card's files into `files`, `max` at most; returns how many. */
int alphaville_card_dir(int port, int slot, AlphavilleCardFile *files, int max);

/* Reads `size` bytes of the file `name` into buf: 0, or -1 when it is not
   there or is shorter. */
int alphaville_card_read(int port, int slot, const char *name, void *buf, int size);

/* Writes `size` bytes from buf as the file `name`, which must be there
   unless `create`: 0, or -1. The file is replaced whole, or not at all. */
int alphaville_card_write(int port, int slot, const char *name, const void *buf,
                          int size, int create);

/* Editor operations on one existing block. The backup beside a full-length
   card name is too long to be listed by the game's card directory. */
int alphaville_card_block(const char *name, void *block);
int alphaville_card_backup(const char *name, const void *block);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_CARD_H */
