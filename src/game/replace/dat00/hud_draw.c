/* The radar and the map, between the game's frames (flt_main.c): for an
   update's frame the HUD runs with the newest poses, for the game; these
   two only draw, from where the player and the others are, so they draw
   from the frame's poses, as the rest of the frame. */
REPLACES(hud_draw_map)
REPLACES(hud_draw_radar)

void alphaville_poses_frame(int on); /* flt_main.c */

void hud_draw_map(void)
{
    alphaville_poses_frame(1);
    BELLISSIMA(hud_draw_map)();
    alphaville_poses_frame(0);
}

void hud_draw_radar(int mode, int tgt, int lock, int sel)
{
    alphaville_poses_frame(1);
    BELLISSIMA(hud_draw_radar)(mode, tgt, lock, sel);
    alphaville_poses_frame(0);
}

/* The gun's lead mark (hud_gun_lead): the game keeps the point ahead of
   the player's aircraft in a ring, an entry each frame drawn while not
   paused (sys_paused != 1), and shows the entry as old as a round's flight
   to the target, counted in those frames. A frame between, drawn as paused
   with sys_paused 2, kept one too: with frames between (framerate=display,
   the logic at the display's rate) the ring ran faster than the game's
   steps, at 144 a second five times, and the mark showed a fifth of the
   lead. Here a frame between keeps no entry: the ring is the game steps',
   as on the console, and the mark the same entry as the game step's frame.
   With the player's aircraft on the clock (the frame at the logic's time)
   the entry shown is placed between it and the next by the frame's part of
   the game step, as the game's next frame will show it, and projected from
   the aircraft as the frame draws it: the mark moves with the frames. */
REPLACES(hud_gun_lead)

#include "clock.h"

extern int alphaville_drawing_between; /* flt_main.c */
int alphaville_player_shown(void);     /* plr_flight.c */

/* The mark drawn last (a development build's --log aim): its place on the
   screen from the middle, and the round's flight to the target in game
   steps (-1 for none). */
int alphaville_lead_mark[3];
unsigned int alphaville_lead_count; /* the marks worked out */
/* The entry the game step's frame read and then kept the newest point in
   (with no target, or one too far: the oldest). */
static int lead_oldest[4];

/* The mark of a frame f of a game step on (0 < f < 1) from its last
   frame, whose call kept the ring's newest entry at hud_lead_pos: the
   entry that frame read placed toward the one after it by f, the ring
   left as it was. */
static int lead_toward(int idx, unsigned short *v, int num, int den)
{
    int *ring = (int *)hud_lead_points;
    int pos = hud_lead_pos, len = hud_lead_len, q, j, k, r;
    int kept_j[4], kept_pos[4], was[3];
    const int *next;

    q = -1;
    if (idx >= 0 && hud_lead_speed > 0)
    {
        q = (obj_table[idx]->plr_dist << 4) / hud_lead_speed;
        if (len < q)
            q = -1;
    }
    j = ((pos + len - 1 - q) % len + len) % len;
    for (k = 0; k < 4; k++)
    {
        kept_j[k] = ring[j * 4 + k];
        kept_pos[k] = ring[pos * 4 + k];
    }
    /* (the oldest, read before the newest took its place: no target) */
    for (k = 0; k < 3; k++)
        was[k] = j == pos ? lead_oldest[k] : ring[j * 4 + k];
    next = &ring[((j + 1) % len) * 4];
    for (k = 0; k < 3; k++)
    {
        double d = ((double)next[k] - was[k]) * num / den;

        ring[j * 4 + k] = was[k] + (int)(d < 0 ? d - 0.5 : d + 0.5);
    }
    /* the game's own steps the ring on by one and keeps an entry there:
       both put back */
    hud_lead_pos = (pos + len - 1) % len;
    r = BELLISSIMA(hud_gun_lead)(idx, v);
    for (k = 0; k < 4; k++)
    {
        ring[j * 4 + k] = kept_j[k];
        ring[pos * 4 + k] = kept_pos[k];
    }
    hud_lead_pos = pos;
    return r;
}

int hud_gun_lead(int idx, unsigned short *v)
{
    int *ring = (int *)hud_lead_points;
    int pos = hud_lead_pos, len = hud_lead_len, k, r, num = 0, den = 1;
    int shown = alphaville_player_shown();

    if (shown)
        alphaville_clock_past(&num, &den);
    if (sys_paused == 1 || len <= 0 || pos < 0 || pos >= len)
        r = BELLISSIMA(hud_gun_lead)(idx, v);
    else if (alphaville_drawing_between)
    {
        /* the ring as the game step's frame left it; the entry it read,
           at the frame's time with the player's aircraft on the clock */
        r = lead_toward(idx, v, num, den);
    }
    else
    {
        /* the game step's frame keeps its entry; drawn past the step's
           whole time (a logic step that ends after it), the mark is
           that time's */
        for (k = 0; k < 4; k++)
            lead_oldest[k] = ring[((pos + 1) % len) * 4 + k];
        r = BELLISSIMA(hud_gun_lead)(idx, v);
        if (num > 0)
        {
            /* from the player's aircraft as the frame draws it */
            alphaville_poses_frame(1);
            r = lead_toward(idx, v, num, den);
            alphaville_poses_frame(0);
        }
    }
    alphaville_lead_count++;
    alphaville_lead_mark[0] = (short)v[0];
    alphaville_lead_mark[1] = (short)v[1];
    alphaville_lead_mark[2] = idx >= 0 && hud_lead_speed > 0 ? (obj_table[idx]->plr_dist << 4) / hud_lead_speed : -1;
    return r;
}
