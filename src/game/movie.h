/* A movie from the disc image: the sectors of a stream file (STR), read by
   the port in place of the console's drive and the SDK's stream calls
   (docs/architecture.md, "Movies"). A movie's sectors are video (the
   chunks of a frame's bitstream, five or so to a frame) with one of audio
   (XA ADPCM) in every eight; the drive passed them at 150 a second, and
   that is the movie's clock here too. The movie player's own loop
   (replace/dat01/movie.c) asks for the frames and shows them. */
#ifndef ALPHAVILLE_MOVIE_H
#define ALPHAVILLE_MOVIE_H

#ifdef __cplusplus
extern "C" {
#endif

/* A frame as the stream has it. */
typedef struct {
    unsigned int *bitstream; /* for DecDCTvlc; good until the next frame
                                is returned */
    int number;              /* the frame's number in the movie, from 1 */
    int width, height;
} AlphavilleMovieFrame;

/* Opens the movie of `sectors` sectors at sector `lba` of the disc. */
void alphaville_movie_open(int lba, int sectors);

/* Reads on, up to the movie's sector `upto` (0 is its first): the sound of
   the sectors passed, and of a moment ahead, is queued to play. Returns 1
   with the next frame whose last chunk lies in them, 0 when there is none
   up to there. */
int alphaville_movie_read(int upto, AlphavilleMovieFrame *frame);

/* Whether the movie's last sector has been read. */
int alphaville_movie_ended(void);

/* Ends the movie: what sound is still queued is dropped. */
void alphaville_movie_close(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_MOVIE_H */
