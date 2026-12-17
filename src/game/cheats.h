/* Session switches and the editable fields of one memory card file.
   The game's save_card.c owns the actual records and their checksums. */
#ifndef ALPHAVILLE_CHEATS_H
#define ALPHAVILLE_CHEATS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    int missiles, rapid, fuel, health, ground, never_fail, money;
} AlphavilleCheats;

extern AlphavilleCheats alphaville_cheats;
void alphaville_cheats_menu(void);

#define ALPHAVILLE_MAX_MONEY 9999990
#define ALPHAVILLE_MAX_RECORD 99999999

typedef struct
{
    int occupied, stage, extra;
    int money, level;
    int aircraft[16]; /* aircraft type by line-up position */
    unsigned int owned;
} AlphavilleCampaign;

typedef struct AlphavilleSaveEdit
{
    AlphavilleCampaign slots[8];
    int last_slot;
    int kills, losses, best_rank;
    unsigned int unlocks;
    int all_missions, all_aircraft;
} AlphavilleSaveEdit;

/* Read a draft or commit it to the active release's card. NULL on success,
   otherwise a message for the player. */
const char *alphaville_save_edit(AlphavilleSaveEdit *edit, int write);

#ifdef __cplusplus
}
#endif
#endif
