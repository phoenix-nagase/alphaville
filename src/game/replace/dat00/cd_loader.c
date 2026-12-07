/* The game program's CD loader without a drive.

   Why: the loader is a state machine of drive commands and their interrupts
   (Setloc, Setfilter, Setmode, ReadN, Pause, each completing later through
   the CdSyncCallback, with a recovery path for disc errors). It served two
   kinds of request: a file, which the port's CD queue now reads from the
   image at once (../cd_queue.inc), and a stream, the XA music and speech the
   drive played by itself. The port plays a stream from the image too
   (../../music.h), so the commands have nothing left to do.

   What stays Bellissima's: the loader's own state as the queue reads it
   (cdld_poll: starting, playing, finished), the count of vertical blanks
   that ends a stream (cdld_request_count), and the volume, its fades and
   mutes (the cdvol functions, which set CdMix and the SPU's CD input:
   PsyCross's mixer applies both to what the port queues).

   What changes for the player: a stream starts at once instead of after a
   seek, and one that follows another (a loop above all) does so without the
   gap of the drive's seek. For that a stream is no longer muted when its
   count ends or when the next starts: the little that is still queued
   plays out. A stop the game asks for mutes and drops it, as before. */
REPLACES(cdld_init)
REPLACES(cdld_vsync)
REPLACES(cdld_start)
REPLACES(cdld_stop)
REPLACES(cdld_set_channel)
REPLACES(filetab_entry)

/* The unit's headers declared Bellissima's, under their other names. */
void cdld_vsync(void);

/* As Bellissima's, with the port's cdld_vsync as the callback. */
void cdld_init(void)
{
    cdld_error = 0;
    cdld_stage = 0;
    cdld_mode = 0;
    cdld_ready_result1 = 0;
    cdld_ready_result0 = 0;
    cdld_read_state = 0;
    cdvol_set_mono(cdvol_mono);
    cdvol_set(0);
    cdvol_set_start(0x1000);
    cdld_filter.file = 1;
    VSyncCallback((void (*)(void))cdld_vsync);
}

/* The vertical blank: the queue's update, the stream's next sectors, and
   the count that ends a stream, which Bellissima's started once the drive
   reported data and ended with a Pause. */
void cdld_vsync(void)
{
    cdq_update();
    alphaville_music_update();

    if (cdld_mode == 1 && cdld_stage == 5) {
        if (cdld_remaining > 0) {
            cdld_remaining--;
        } else {
            cdld_read_state = 0;
            /* What the Pause's completion did: finished, for cdld_poll. */
            cdld_stage = 6;
        }
    }
}

/* Starts request q when the loader is idle. A stream plays from now (stage
   5, where Bellissima's arrived after four commands); a file is read at
   once and is finished (the queue reads files itself, so this is only for
   completeness). Returns 1 if started, 0 if busy. */
int cdld_start(CdldRequest *q)
{
    FileEnt *file = (FileEnt *)q->entry;
    int pos = q->entry[1];

    if (cdld_stage != 0) {
        return 0;
    }

    cdld_request = *q;
    cdld_mode = q->mode;
    cdld_start_sector = CdPosToInt((CdlLOC *)&pos);
    cdld_ready_result1 = 0;
    cdld_ready_result0 = 0;
    cdld_frames = 0;

    if (q->mode == 1) {
        cdld_remaining = cdld_request_count(q);
        cdld_filter.channel = file->type;
        cdvol_level = cdvol_start_level;
        alphaville_music_start(cdld_start_sector, cdld_filter.file,
                               cdld_filter.channel, (int)file->len);
        cdvol_mute(0);
        cdld_read_state = 1;
        cdld_stage = 5;
    } else if (q->mode == 0) {
        alphaville_cd_load((CdlLOC *)&pos, cdld_request_count(q),
                           (unsigned int)q->dest);
        cdld_remaining = 0;
        cdld_read_state = 0;
        cdld_stage = 5;
    }
    return 1;
}

/* Stops the running request; a stream is muted and dropped. Always done at
   once: returns 1. */
int cdld_stop(void)
{
    if (cdld_stage != 0) {
        if (cdld_mode == 1) {
            cdvol_mute(1);
            alphaville_music_stop();
        }
        cdld_stage = 0;
        cdld_read_state = 0;
    }
    return 1;
}

/* Switches a playing stream to the channel of request r, as Bellissima's
   did with a Setfilter. Returns 0 when the stream is not playing yet, 1
   otherwise. */
int cdld_set_channel(CdldRequest *r)
{
    if (cdld_stage != 0 && cdld_mode == 1) {
        if (cdld_stage != 5) {
            return 0;
        }
        cdld_request = *r;
        cdld_filter.channel = (*r->entry >> 28) & 7;
        alphaville_music_set_channel(cdld_filter.channel);
        cdvol_mute(0);
        cdld_frames = 0;
    }
    return 1;
}

/* The file table on a 64-bit host (../filetab.inc says why and how). */
#include "../filetab.inc"
