/* Streamed music and speech from the disc image (music.h). */
#include <libcd.h>

#include "PsyX/PsyX_audio.h"

#include "music.h"

/* How much sound is kept queued ahead of what plays: enough to cover the
   vertical blanks a busy frame or a browser's timer delays, little enough
   that the game's volume changes and fades, which apply to what plays now,
   stay with the music they were meant for. */
#define MUSIC_AHEAD_MS 150

/* The drive read 150 sectors a second: where the sound now playing was on
   the disc, for a change of channel. */
#define MUSIC_SECTORS_A_SECOND 150

/* A stream has one audio sector in eight for each of its channels; a
   vertical blank never needs to look further than this for the next. */
#define MUSIC_SECTORS_A_BLANK 64

static int music_lba;       /* the next sector to read */
static int music_file;
static int music_channel;
static int music_left;      /* audio sectors still to play; 0: not reading */
static PsyX_XAState music_state;

void alphaville_music_start(int lba, int file, int channel, int sectors)
{
    music_lba = lba;
    music_file = file;
    music_channel = channel;
    music_left = sectors;
    PsyX_XA_Reset(&music_state);
}

void alphaville_music_set_channel(int channel)
{
    if (music_left > 0)
    {
        /* Back to the sector whose sound plays now, and on from there. */
        music_lba -= PsyX_SPU_CDAudioQueued() * MUSIC_SECTORS_A_SECOND / 1000;
        PsyX_SPU_CDAudioClear();
        PsyX_XA_Reset(&music_state);
    }

    music_channel = channel;
}

void alphaville_music_stop(void)
{
    music_left = 0;
    PsyX_SPU_CDAudioClear();
}

void alphaville_music_update(void)
{
    static unsigned char sector[PSYX_XA_SECTOR_SIZE];
    static short samples[PSYX_XA_MAX_SAMPLES];
    int read;

    for (read = 0; music_left > 0 && read < MUSIC_SECTORS_A_BLANK &&
                   PsyX_SPU_CDAudioQueued() < MUSIC_AHEAD_MS; read++)
    {
        int frames, rate, stereo;

        if (PsyX_CD_ReadRawSectors(music_lba, 1, sector) != 1)
        {
            /* The image ends here. */
            music_left = 0;
            break;
        }
        music_lba++;

        /* The sub-header: file, channel, submode, coding. */
        if (!(sector[2] & PSYX_XA_SUBMODE_AUDIO) || sector[0] != music_file ||
            sector[1] != music_channel)
            continue;

        frames = PsyX_XA_DecodeSector(sector, &music_state, samples, &rate, &stereo);
        PsyX_SPU_CDAudioWrite(samples, frames, rate, stereo);
        music_left--;
    }
}
