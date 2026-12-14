/* A movie from the disc image (movie.h). */
#include <string.h>

#include <libcd.h>
#include <libgte.h>
#include <libgpu.h>

#include "PsyX/PsyX_audio.h"
#include "PsyX/PsyX_public.h"

#include "movie.h"

/* The sound is read this many sectors ahead of the pictures (a fifth of a
   second at the drive's 150 a second), so that a late vertical blank does
   not interrupt it. It plays from the first moment, so a sector's sound is
   heard when the drive would have passed the sector, as its pictures are
   seen. */
#define MOVIE_SOUND_AHEAD 30

/* A video sector's data: a header of 32 bytes, then 2016 of the frame's
   bitstream. */
#define CHUNK_HEADER 32
#define CHUNK_DATA 2016
#define CHUNK_MAGIC 0x0160
#define MAX_CHUNKS 16

typedef struct {
    unsigned short magic;       /* CHUNK_MAGIC */
    unsigned short type;
    unsigned short chunk;       /* this chunk's number in the frame, from 0 */
    unsigned short chunks;      /* the frame's chunks */
    unsigned int frame;         /* the frame's number, from 1 */
    unsigned int size;          /* the bitstream's bytes */
    unsigned short width, height;
} ChunkHeader;

static int movie_lba;           /* the movie's first sector */
static int movie_sectors;
static int movie_video;         /* the next sector to look at for pictures */
static int movie_sound;         /* and for sound */
static PsyX_XAState movie_xa;

/* The frame being put together and the last whole one, which the caller
   has while the next is read; each with room after it for the decoder to
   read past a bitstream that ends early. */
static unsigned int movie_bitstreams[2][(MAX_CHUNKS * CHUNK_DATA + 4096) / 4];
static int movie_filling;       /* which of the two is being put together */
static int movie_chunks;        /* chunks of it read so far */

static unsigned char movie_sector[PSYX_XA_SECTOR_SIZE];

static unsigned int read16(const unsigned char *p)
{
    return p[0] | (p[1] << 8);
}

static unsigned int read32(const unsigned char *p)
{
    return read16(p) | (read16(p + 2) << 16);
}

void alphaville_movie_open(int lba, int sectors)
{
    movie_lba = lba;
    movie_sectors = sectors;
    movie_video = 0;
    movie_sound = 0;
    movie_chunks = 0;
    PsyX_XA_Reset(&movie_xa);

    PsyX_SPU_CDAudioClear();
}

int alphaville_movie_ended(void)
{
    return movie_video >= movie_sectors;
}

/* The pictures' textures, made when the first is shown, and the pixels
   of one half of a picture on its way to one. */
static unsigned int movie_textures[2];
static unsigned char movie_rgba[ALPHAVILLE_MOVIE_TEXTURE * ALPHAVILLE_MOVIE_TEXTURE * 4];

/* The GL context they were made in (PsyX_ContextsMade): one lost took
   them with it, and their names are forgotten, not deleted (the new
   context may have given them to objects of its own). */
static unsigned int movie_context;

static void movie_context_check(void)
{
    if (movie_context == PsyX_ContextsMade())
        return;
    movie_context = PsyX_ContextsMade();
    movie_textures[0] = movie_textures[1] = 0;
}

void alphaville_movie_close(void)
{
    int i;

    movie_sectors = 0;
    PsyX_SPU_CDAudioClear();

    movie_context_check();
    for (i = 0; i < 2; i++) {
        if (movie_textures[i])
            PsyX_DestroyRGBATexture(movie_textures[i]);
        movie_textures[i] = 0;
    }
}

void alphaville_movie_picture(const unsigned char *rgb, int width, int height,
                              int half, unsigned int tex[2])
{
    int i, x, y;

    movie_context_check();
    for (i = 0; i < 2; i++) {
        int from = i == 0 ? 0 : half;
        int w = i == 0 ? half : width - half;
        unsigned char *out = movie_rgba;

        if (!movie_textures[i])
            movie_textures[i] = PsyX_CreateRGBATexture(ALPHAVILLE_MOVIE_TEXTURE,
                                                       ALPHAVILLE_MOVIE_TEXTURE);
        tex[i] = movie_textures[i];

        /* The half with a margin of ALPHAVILLE_MOVIE_MARGIN columns and
           rows about it: the picture's own next to the half (the other
           half's columns), its edge again past the picture's. A quad's
           edge may sample the texel past its last, and a filter
           (movies=bilinear, cubic) takes the texels about each pixel, up to
           two away: they are the picture's, not what the texture held
           before, and the two halves meet without a seam. */
        if (w <= 0 || height <= 0 || w + 2 * ALPHAVILLE_MOVIE_MARGIN > ALPHAVILLE_MOVIE_TEXTURE ||
            height + 2 * ALPHAVILLE_MOVIE_MARGIN > ALPHAVILLE_MOVIE_TEXTURE)
            continue;
        for (y = -ALPHAVILLE_MOVIE_MARGIN; y < height + ALPHAVILLE_MOVIE_MARGIN; y++) {
            const unsigned char *row = rgb + (y < 0 ? 0 : y < height ? y : height - 1) * width * 3;

            for (x = -ALPHAVILLE_MOVIE_MARGIN; x < w + ALPHAVILLE_MOVIE_MARGIN; x++, out += 4) {
                const int column = from + x;
                const unsigned char *in = row + (column < 0 ? 0 : column < width ? column : width - 1) * 3;

                out[0] = in[0];
                out[1] = in[1];
                out[2] = in[2];
                out[3] = 255;
            }
        }
        PsyX_UpdateRGBATexture(movie_textures[i], w + 2 * ALPHAVILLE_MOVIE_MARGIN, height + 2 * ALPHAVILLE_MOVIE_MARGIN,
                               movie_rgba);
    }
}

int alphaville_movie_read(int upto, AlphavilleMovieFrame *frame)
{
    static short samples[PSYX_XA_MAX_SAMPLES];

    if (upto >= movie_sectors)
        upto = movie_sectors - 1;

    /* The sound, up to a moment ahead. */
    for (; movie_sound <= upto + MOVIE_SOUND_AHEAD && movie_sound < movie_sectors; movie_sound++)
    {
        int frames, rate, stereo;

        if (PsyX_CD_ReadRawSectors(movie_lba + movie_sound, 1, movie_sector) != 1)
        {
            movie_sectors = movie_sound;
            break;
        }

        frames = PsyX_XA_DecodeSector(movie_sector, &movie_xa, samples, &rate, &stereo);
        if (frames > 0)
            PsyX_SPU_CDAudioWrite(samples, frames, rate, stereo);
    }

    /* The pictures: chunks into the frame, until one is whole. */
    while (movie_video <= upto && movie_video < movie_sectors)
    {
        const unsigned char *data = movie_sector + 8; /* after the sub-header */
        unsigned int chunk, chunks;

        if (PsyX_CD_ReadRawSectors(movie_lba + movie_video, 1, movie_sector) != 1)
        {
            movie_sectors = movie_video;
            break;
        }
        movie_video++;

        if ((movie_sector[2] & PSYX_XA_SUBMODE_AUDIO) || read16(data) != CHUNK_MAGIC)
            continue;

        chunk = read16(data + 4);
        chunks = read16(data + 6);
        if (chunks > MAX_CHUNKS || chunk >= chunks)
            continue;

        /* A frame starts at its chunk 0; one whose start was missed is
           passed over. */
        if (chunk == 0)
            movie_chunks = 0;
        if (chunk != (unsigned int)movie_chunks)
        {
            movie_chunks = 0;
            continue;
        }

        memcpy((unsigned char *)movie_bitstreams[movie_filling] + chunk * CHUNK_DATA,
               data + CHUNK_HEADER, CHUNK_DATA);
        movie_chunks++;

        if ((unsigned int)movie_chunks == chunks)
        {
            memset((unsigned char *)movie_bitstreams[movie_filling] + chunks * CHUNK_DATA, 0, 4096);
            movie_chunks = 0;
            frame->bitstream = movie_bitstreams[movie_filling];
            movie_filling = !movie_filling;
            frame->number = (int)read32(data + 8);
            frame->width = (int)read16(data + 16);
            frame->height = (int)read16(data + 18);
            return 1;
        }
    }

    return 0;
}
