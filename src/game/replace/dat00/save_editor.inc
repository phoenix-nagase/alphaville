/* The title's save editor. Work on a copy of the full block, including
   bytes after the last backup. The game owns the layouts, the release's
   filename and the checksum routines. */
#include "extras.h"

extern char menu_ac_order_0[], menu_ac_order_1[];

typedef union
{
    SaveFile file;
    unsigned char bytes[ALPHAVILLE_CARD_BLOCK];
} EditorBlock;

_Static_assert(sizeof(SaveFile) == 0x1BBC, "Unexpected card layout");

static EditorBlock editor_original;
static int editor_loaded;

static int editor_valid(SaveFile *f)
{
    int i;

    if (f->head.magic[0] != 'S' || f->head.magic[1] != 'C' || f->head.blocks != 1 ||
        !save_sys_check_sum(&f->sys) || !save_sys_check_sum(&f->sys_bak) ||
        f->sys.last_slot >= 8 || !save_slot_check_sum(&f->slot_bak))
        return 0;
    for (i = 0; i < 8; i++)
    {
        SaveSlot *s = &f->slot[i];

        if (!save_slot_check_sum(s) || (s->play_time && (s->level > 2 || s->ac_set > 1)))
            return 0;
    }
    return 1;
}

static void editor_read(AlphavilleSaveEdit *edit, const SaveFile *f)
{
    int i, j;

    edit->last_slot = f->sys.last_slot;
    edit->kills = f->sys.kills;
    edit->losses = f->sys.losses;
    edit->best_rank = f->sys.best_rank;
    edit->unlocks = f->sys.unlocks & 15;
    edit->all_missions = (edit->unlocks & 2) != 0;
    for (i = 0; i < ALPHAVILLE_EXTRAS_MISSIONS; i++)
        if (alphaville_extras_mission_name(i + 1) && !(f->sys.missions[i] & 3))
            edit->all_missions = 0;
    edit->all_aircraft = (edit->unlocks & 1) != 0;
    for (i = 0; i < ALPHAVILLE_EXTRAS_AIRCRAFT; i++)
        if (f->sys.ac_flown[i] < -1)
            edit->all_aircraft = 0;
    for (i = 0; i < 8; i++)
    {
        const SaveSlot *s = &f->slot[i];
        AlphavilleCampaign *d = &edit->slots[i];

        d->occupied = s->play_time > 0;
        d->stage = s->stage;
        d->extra = s->ac_set;
        d->money = s->money;
        d->level = s->level;
        d->owned = 0;
        for (j = 0; j < 16; j++)
        {
            d->aircraft[j] = (s->ac_set ? menu_ac_order_1 : menu_ac_order_0)[j];
            if (s->ac_seen[j])
                d->owned |= 1u << j;
        }
    }
}

/* Mirror only explicit changes into the live shared record. In particular
   a later save_sys_merge would otherwise put a lowered loss count back.
   Leave unsaved game options, times and other progress alone. */
static void editor_shared(SaveSys *sys, const AlphavilleSaveEdit *edit, const SaveSys *before)
{
    int i;

    if (edit->kills != before->kills)
        sys->kills = edit->kills;
    if (edit->losses != before->losses)
        sys->losses = edit->losses;
    if (edit->best_rank != before->best_rank)
        sys->best_rank = edit->best_rank;
    sys->unlocks |= edit->unlocks & 15;
    if (edit->all_missions)
    {
        sys->unlocks |= 2;
        for (i = 0; i < ALPHAVILLE_EXTRAS_MISSIONS; i++)
            if (alphaville_extras_mission_name(i + 1) && !(sys->missions[i] & 3))
                sys->missions[i] |= 1;
        /* The selection needs at least one aircraft, even on a new card. */
        if (sys->ac_flown[0] < -1)
            sys->ac_flown[0] = -1;
    }
    if (edit->all_aircraft)
    {
        sys->unlocks |= 1;
        for (i = 0; i < ALPHAVILLE_EXTRAS_AIRCRAFT; i++)
            if (sys->ac_flown[i] < -1)
                sys->ac_flown[i] = -1;
    }
    save_sys_set_sum(sys);
}

static const char *editor_apply(SaveFile *f, const AlphavilleSaveEdit *edit)
{
    int i, j;

    if (edit->kills < 0 || edit->kills > ALPHAVILLE_MAX_RECORD ||
        edit->losses < 0 || edit->losses > ALPHAVILLE_MAX_RECORD ||
        edit->best_rank < 0 || edit->best_rank > 20)
        return "Check the shared record values.";
    for (i = 0; i < 8; i++)
    {
        SaveSlot *s = &f->slot[i];
        const AlphavilleCampaign *d = &edit->slots[i];

        if (s->play_time <= 0)
            continue;
        if (d->level < 0 || d->level > 2 || d->money < 0 || d->money > ALPHAVILLE_MAX_MONEY)
            return "Check the campaign difficulty and credits.";
        s->money = d->money;
        s->level = d->level;
        for (j = 0; j < 16; j++)
        {
            /* As in the shop, make a newly granted aircraft available,
               bought and ready for its first flight. */
            if ((d->owned & (1u << j)) && !s->ac_seen[j])
            {
                s->ac_owned[j] = s->ac_seen[j] = 1;
                if (s->ac_uses[j] == 0xFF)
                    s->ac_uses[j] = 0;
            }
        }
        save_slot_set_sum(s);
    }
    editor_shared(&f->sys, edit, &editor_original.file.sys);
    f->sys_bak = f->sys;
    f->slot_bak = f->slot[f->sys.last_slot];
    return NULL;
}

const char *alphaville_save_edit(AlphavilleSaveEdit *edit, int write)
{
    EditorBlock current;
    const char *error;
    int i;

    if (!alphaville_extras_title() || !save_sys_rec)
        return "Return to the title menu to edit saves.";
    if (!write)
        editor_loaded = 0;
    if (!alphaville_card_block(SAVE_FILE_NAME, current.bytes))
        return "No readable 8 KB save for this release on card 1. Save in the game first.";
    if (!write)
    {
        if (!editor_valid(&current.file))
            return "Invalid save header, slot or checksum. The card was left untouched.";
        editor_read(edit, &current.file);
        editor_original = current;
        editor_loaded = 1;
        return NULL;
    }

    for (i = 0; i < ALPHAVILLE_CARD_BLOCK; i++)
        if (!editor_loaded || current.bytes[i] != editor_original.bytes[i])
            return "The save changed. Reload it before editing.";
    error = editor_apply(&current.file, edit);
    if (error)
        return error;
    if (!alphaville_card_backup(SAVE_FILE_NAME, editor_original.bytes))
        return "Could not create the backup. The save was left untouched.";
    if (alphaville_card_write(0, 0, SAVE_FILE_NAME, current.bytes, ALPHAVILLE_CARD_BLOCK, 0))
        return "Could not write the save. The original is in the .bak file.";

    game_state->file = current.file;
    editor_shared(save_sys_rec, edit, &editor_original.file.sys);
    editor_original = current;
    editor_read(edit, &current.file);
    return NULL;
}
