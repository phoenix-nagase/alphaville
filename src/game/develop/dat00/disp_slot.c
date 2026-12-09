/* --trace-motion (src/game/develop.c): each polygon, line and sprite each
   display slot draws, as its packets go to PsyCross: which slot, what drew
   it (the sky, the ground, the other things, the player's aircraft behind
   it, the HUD, the text), its packet's address and its corners on the
   screen, where PsyCross draws them (to the sub-pixel where the GTE
   projected them, vertices=precise). Frames drawn from the same display
   buffer reuse its packets' addresses for the same things, so a corner can
   be followed from frame to frame (tools/motion.py): a frame between the
   game's should put it a share of the way along. */
REPLACES(disp_slot_draw)

#include "dat00/prim.h"
#include "develop.h"

extern int alphaville_drawing_between, alphaville_drawn_share; /* flt_main.c */

/* The packet buffers' fronts the game draws into, at each mark. */
#define FRONTS 6
#define MARKS 512

static uintptr_t fronts_now(int k)
{
    switch (k)
    {
    case 0: return (uintptr_t)prim_f3_next;
    case 1: return (uintptr_t)prim_f4_next;
    case 2: return (uintptr_t)prim_ft3_next[0];
    case 3: return (uintptr_t)prim_gt3_next;
    case 4: return (uintptr_t)prim_ft4_next;
    default: return (uintptr_t)prim_gt4_next;
    }
}

typedef struct
{
    int what;
    uintptr_t at[FRONTS];
} Mark;

/* For each display buffer: the frame drawn into it, its share, and its
   marks. */
static struct
{
    int frame, between, share, marks;
    Mark mark[MARKS];
} built[2];

static int motion_frame;

void alphaville_motion_mark(int what)
{
    int b = disp_buf & 1;
    int k;

    if (!alphaville_develop_motion)
        return;
    if (what == 0)
    {
        built[b].frame = motion_frame++;
        built[b].between = alphaville_drawing_between;
        built[b].share = alphaville_drawn_share;
        built[b].marks = 0;
    }
    if (built[b].marks >= MARKS)
        return;
    built[b].mark[built[b].marks].what = what;
    for (k = 0; k < FRONTS; k++)
        built[b].mark[built[b].marks].at[k] = fronts_now(k);
    built[b].marks++;
}

/* What drew the packet at q: the mark before the front that passed it. */
static int packet_what(int b, uintptr_t q)
{
    int m, k;

    for (m = 0; m + 1 < built[b].marks; m++)
        for (k = 0; k < FRONTS; k++)
            if (q >= built[b].mark[m].at[k] && q < built[b].mark[m + 1].at[k])
                return built[b].mark[m].what;
    return -1;
}

/* The corners' words of a packet, by its code: polygons, lines and
   sprites; 0 for the rest. */
static int packet_corners(const u32 *w, int code, int len, int at[4])
{
    int n = 0, i, k;

    if ((code & 0xE0) == 0x20)
    {
        int corners = code & 8 ? 4 : 3, shaded = code & 0x10, textured = code & 4;

        k = 1;
        for (i = 0; i < corners; i++)
        {
            if (i == 0 || shaded)
                k++;
            at[n++] = k++;
            if (textured)
                k++;
        }
    }
    else if ((code & 0xE0) == 0x40 && !(code & 8))
    {
        at[n++] = 2;
        at[n++] = code & 0x10 ? 4 : 3;
    }
    else if ((code & 0xE0) == 0x60)
        at[n++] = 2;
    for (i = 0; i < n; i++)
        if (at[i] > len)
            return 0;
    return n;
}

static void motion_record(DispSlot *p)
{
    int b = disp_buf & 1;
    u32 *ot = p->ot[disp_buf];
    void *q = ot + p->depth - 1;
    int entry = p->depth - 1, n = 0;

    if (!alphaville_develop_motion_now(built[b].frame))
        return;
    alphaville_develop_motion_frame(built[b].frame, built[b].between, built[b].share,
                                    (int)(p - disp_slots));
    for (; !isendprim(q) && n < 0x10000; n++)
    {
        int at[4], corners, i;
        short xy[8];
        const u32 *w;

        q = nextPrim(q);
        if ((u32 *)q >= ot && (u32 *)q < ot + p->depth)
        {
            entry = (int)((u32 *)q - ot);
            continue;
        }
        w = (const u32 *)q;
        corners = packet_corners(w, getcode(q), getlen(q), at);
        if (!corners)
            continue;
        for (i = 0; i < corners; i++)
        {
            xy[i * 2] = (short)(w[at[i]] & 0xFFFF);
            xy[i * 2 + 1] = (short)(w[at[i]] >> 16);
        }
        /* a textured polygon's texture (its first corner's place in it, its
           palette, its page), to tell one from another at an address */
        alphaville_develop_motion_packet(packet_what(b, (uintptr_t)q), entry, q,
                                         (getcode(q) & 0xE4) == 0x24 ? (int)(w[at[0] + 1] ^ (w[at[1] + 1] >> 16) << 16) : 0,
                                         getcode(q), corners, xy);
    }
}

void disp_slot_draw(void *arg)
{
    if (alphaville_develop_motion)
        motion_record((DispSlot *)arg);
    BELLISSIMA(disp_slot_draw)(arg);
}
