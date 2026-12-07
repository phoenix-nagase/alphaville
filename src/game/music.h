/* Streamed music and speech: the disc's XA audio, read from the image and
   decoded by the port, in place of the console's drive playing it
   (docs/architecture.md, "Sound"). The game program's CD loader starts and
   stops it where it sent the drive its commands
   (replace/dat00/cd_loader.c); the game keeps its own count of a stream's
   length, its volume and its fades (CdMix and the SPU's CD volume, which
   PsyCross's mixer applies).

   All of it runs where the game's loader does, in the vertical blank's
   callback. */
#ifndef ALPHAVILLE_MUSIC_H
#define ALPHAVILLE_MUSIC_H

#ifdef __cplusplus
extern "C" {
#endif

/* Starts the stream at sector `lba` of the disc: the audio sectors of XA
   file number `file` and channel `channel` from there on, `sectors` of
   them. What a stream before it has queued still plays out first, so a
   stream that follows another, or itself, does so without a gap. */
void alphaville_music_start(int lba, int file, int channel, int sectors);

/* Goes on with another channel of the same sectors, from where the sound
   is now. */
void alphaville_music_set_channel(int channel);

/* Stops at once: nothing more is read, and what was queued is dropped. */
void alphaville_music_stop(void);

/* Once a vertical blank: reads and decodes the sectors the next moments
   play. */
void alphaville_music_update(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_MUSIC_H */
