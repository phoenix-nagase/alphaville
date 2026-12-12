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

/* The ladder and the tapes between the pixels. hud_draw_main places the
   ladder's rungs and numbers by the pitch, turned by the roll, and scrolls
   the heading's, the altitude's and the speed's tapes by their readouts,
   each to the whole pixel: as the aircraft turned or climbed, a rung's end
   or a tape went on by a pixel now and then, at the display's rate as at
   the game's, while the world and, as the look turns the view, the HUD's
   middle (1CEC8.c) went on evenly. With vertices=native or precise each
   rung's corners and each number are drawn where the same rule puts them
   without the roundings (PsyX_Nudge_Corner, PsyX_Nudge_Add): from the
   frame's angles with their fractions and the readouts undivided
   (hud_msg.c, alphaville_hud_fine), the turn by the roll in floating point.
   The tapes' strips and their numbers move together, the numbers' values
   and the readouts' digits as the game has them. */
REPLACES(hud_draw_main)

extern int alphaville_vertices_between; /* src/game/config.c */
extern int alphaville_hud_angles[3];    /* hud_msg.c */
extern double alphaville_hud_fine[5];
void PsyX_Nudge_Add(const void *packet, float dx, float dy);                   /* PsyCross */
void PsyX_Nudge_Corner(const void *packet, const void *corner, float dx, float dy);
double cos(double);
double sin(double);
double fabs(double);

#define MAIN_NUDGE_MOST 2.0 /* pixels: more is not the same place (a rung that went to the next) */

/* A tape's strip and its rows of numbers moved by dy (or dx) */
static void main_tape(const SPRT *strip, const SPRT *nums, int count, double dx, double dy)
{
    int i;

    if (fabs(dx) > MAIN_NUDGE_MOST || fabs(dy) > MAIN_NUDGE_MOST || (dx == 0 && dy == 0))
        return;
    PsyX_Nudge_Add(strip, (float)dx, (float)dy);
    for (i = 0; i < count; i++)
        PsyX_Nudge_Add(&nums[i], (float)dx, (float)dy);
}

/* Where the ladder's point (x, y) from the middle, y with the pitch's
   part f, is drawn without the roundings, less where the game drew it
   (at, the packet's corner) */
static int main_rung_corner(int x, int y, double f, double c, double s, const short *at, float *dx, float *dy)
{
    double yy = y + f;
    double ex = hud_center_x + x * c - yy * s;
    double ey = hud_center_y + x * s + yy * c;

    *dx = (float)(ex - at[0]);
    *dy = (float)(ey - at[1]);
    return fabs(*dx) <= MAIN_NUDGE_MOST && fabs(*dy) <= MAIN_NUDGE_MOST;
}

static void main_ladder(HudPrims *b)
{
    /* the ladder's points from the middle before the turn (hud_draw_main's
       sc[]): the numbers at either side, then each rung's corners */
    static const short flat[4] = { -0x2C, -0xD, 0xD, 0x2C };
    static const short slope[6] = { -0x25, -0x25, -0xD, 0xD, 0x25, 0x25 };
    int n = hud_data->f1C, pv, t5, nn, i, k, j7 = 0, j6 = 0;
    double pitch = alphaville_hud_fine[0] - alphaville_hud_angles[1];
    double roll = alphaville_hud_fine[2] - alphaville_hud_angles[2];
    double f, a, c, s;

    pv = (n >= 0 ? n : n + 0x1000) * 0x132;
    t5 = (short)(pv / 512);
    /* the pitch's part, in the ladder's pixels */
    f = ((n >= 0 ? n : n + 0x1000) + pitch) * 0x132 / 512.0 - t5;
    nn = t5 / 34 % 72;
    t5 %= 34;
    /* the turn by the roll (rcos(-f20), rsin(-f20)) */
    a = -(hud_data->f20 + roll) * (6.283185307179586 / 4096.0);
    c = cos(a);
    s = sin(a);
    for (i = 0; i < 7; i++)
    {
        int yv = t5 - 0x66 + i * 34, d = (nn + 0x5D - i) % 72, v;
        float dx, dy;

        v = d < 36 ? d % 36 - 18 : 18 - d % 36;
        /* the numbers, sprites at the point less their own offsets */
        for (k = 0; k < 2; k++)
        {
            int x = k ? -0x30 : 0x30;
            short at[2];

            at[0] = (short)(hud_center_x + ((x * rcos(-hud_data->f20) - yv * rsin(-hud_data->f20)) >> 12));
            at[1] = (short)(hud_center_y + ((x * rsin(-hud_data->f20) + yv * rcos(-hud_data->f20)) >> 12));
            if (main_rung_corner(x, yv, f, c, s, at, &dx, &dy))
                PsyX_Nudge_Add(&b->ladder_num[i * 2 + k], dx, dy);
        }
        if (v == 0 || v == 18 || v == -18)
        {
            /* two lines of two corners */
            LINE_F2 *l = &b->f7AC[j7];

            for (k = 0; k < 4; k++)
            {
                short *at = k & 1 ? &l[k / 2].x1 : &l[k / 2].x0;

                if (main_rung_corner(flat[k], yv, f, c, s, at, &dx, &dy))
                    PsyX_Nudge_Corner(&l[k / 2], at, dx, dy);
            }
            j7 += 2;
        }
        else
        {
            /* two lines of three, the ends bent toward the horizon */
            LINE_F3 *l = &b->ladder[j6];
            int end = v > 0 ? 2 : -2, side = v > 0 ? -3 : 3;

            for (k = 0; k < 6; k++)
            {
                LINE_F3 *q = &l[k / 3];
                short *at = k % 3 == 0 ? &q->x0 : k % 3 == 1 ? &q->x1 : &q->x2;
                int y = yv + (k == 0 || k == 5 ? end : side);

                if (main_rung_corner(slope[k], y, f, c, s, at, &dx, &dy))
                    PsyX_Nudge_Corner(q, at, dx, dy);
            }
            j6 += 2;
        }
    }
}

void hud_draw_main(void)
{
    HudPrims *b = (HudPrims *)hud_prims[disp_buf];
    int t5;
    double f, frac;

    BELLISSIMA(hud_draw_main)();
    if (!alphaville_vertices_between)
        return;

    /* the altitude's tape (the first: hud_draw_main's own readout is the
       altitude's), down by the readout */
    t5 = (hud_flags < 0 ? hud_data->alt_readout * 3 / 50000 : hud_data->alt_readout * 3 / 10000) & 0x7FFF;
    f = alphaville_hud_fine[3] * 3 / (hud_flags < 0 ? 50000.0 : 10000.0);
    if (hud_data->alt_readout > 0)
        main_tape(&b->spd.strip, &b->spd.num[0][0], 5 * 3, 0, f - t5);
    /* the speed's */
    if (hud_data->speed_readout >= 0)
    {
        t5 = (hud_flags < 0 ? hud_data->speed_readout * 3 / 5000 : hud_data->speed_readout * 3 / 10000) & 0x7FFF;
        f = alphaville_hud_fine[4] * 3 / (hud_flags < 0 ? 5000.0 : 10000.0);
        main_tape(&b->alt.strip, &b->alt.num[0][0], 5 * 4, 0, f - t5);
    }
    /* the heading's, left by the heading */
    frac = alphaville_hud_fine[1] - alphaville_hud_angles[0];
    {
        int hdg = hud_data->f18 & 0xFFF, per = hud_flags & 0x40000000 ? 640 : 1440;

        t5 = hdg * per / 4096;
        f = (hdg + frac) * per / 4096.0;
        main_tape(&b->hdg.strip, &b->hdg.num[0][0], 5 * 3, -(f - t5), 0);
    }
    main_ladder(b);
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
   the aircraft as the frame draws it: the mark moves with the frames.
   The game projects the entry from the aircraft's whole place and angles,
   in its units of 2048, to the whole pixel: the mark went on by a pixel
   now and then, up to two and a half off the line through the frames
   before and after. With vertices=native or precise it is drawn where the
   same projection puts it from the aircraft's place and attitude with
   their fractions, in floating point (hud_draw_gunsight). */
REPLACES(hud_gun_lead)
REPLACES(hud_draw_gunsight)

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

#include "../../turn.h"

double alphaville_player_time(double place[3], double turn[3]); /* plr_flight_player.inc */

#define LEAD_MOST 6.0 /* pixels */

/* The mark's part of a pixel past where the game put it (lead_part_any: of
   the last mark worked out) */
static int lead_part_any;
static float lead_part[2];

/* The game's hud_gun_lead, and where its entry falls without the
   roundings: the entry it reads (as it counts), from the player's
   aircraft as the game is given it, by the attitude's turn in floating
   point (the projection: flt_init_gfx's) */
static int lead_call(int idx, unsigned short *v)
{
    const int *ring = (const int *)hud_lead_points;
    int len = hud_lead_len, t, q = -1, j, k, r, rec[3];
    double place[3], turn[3], d[3], m[3][3], u[3], fx, fy;

    lead_part_any = 0;
    t = sys_paused != 1 ? hud_lead_pos + 1 : hud_lead_pos;
    if (idx >= 0 && hud_lead_speed > 0)
    {
        q = (obj_table[idx]->plr_dist << 4) / hud_lead_speed;
        if (len < q)
            q = -1;
    }
    j = len > 0 ? (t % len + len - 1 - q) % len : -1;
    for (k = 0; k < 3; k++)
        rec[k] = j >= 0 ? ring[j * 4 + k] : 0;
    r = BELLISSIMA(hud_gun_lead)(idx, v);
    if (!alphaville_vertices_between || j < 0)
        return r;
    alphaville_player_time(place, turn);
    alphaville_turn_to(alphaville_turn_of_angles(turn[0], turn[1], turn[2]), m);
    for (k = 0; k < 3; k++)
        d[k] = (rec[k] - place[k]) / 2048.0;
    for (k = 0; k < 3; k++)
        u[k] = m[0][k] * d[0] + m[1][k] * d[1] + m[2][k] * d[2];
    if (!(u[2] >= 1.0))
        return r;
    fx = u[0] * 384.0 / u[2] - (short)v[0];
    fy = u[1] * 384.0 / u[2] - (short)v[1];
    /* the same point, which the game's units of 2048 can put pixels off
       when it is near: further, not the game's drawing */
    if (fabs(fx) <= LEAD_MOST && fabs(fy) <= LEAD_MOST)
    {
        lead_part[0] = (float)fx;
        lead_part[1] = (float)fy;
        lead_part_any = 1;
    }
    return r;
}

double sqrt(double);
double floor(double);

/* The entry to show at a frame f of a game step on (part, toward the
   next: from) by the round's flight to the target from the frame's
   places, in game steps with its fraction: the game counts it in whole
   steps (q) at each step, from the distance the step left, so that as the
   target drew away the entry shown stayed the same for a few steps while
   the frames between went on toward the next, and the mark went back at
   each game step's frame, a pixel or more. 0 where the whole count must
   do (the age past the ring's, a target too far). */
static int lead_age(int idx, int pos, int len, double f, int *from, double *part)
{
    const int *o = &obj_table[idx]->m.pos.vx;
    double place[3], turn[3], d = 0, e, age;
    int k, j0;

    alphaville_player_time(place, turn);
    for (k = 0; k < 3; k++)
        d += ((o[k] - place[k]) / 2048.0) * ((o[k] - place[k]) / 2048.0);
    age = sqrt(d) * 16 / hud_lead_speed;
    if (!(age >= 0) || age > len - 2)
        return 0;
    e = pos - 1 - age + f;
    j0 = (int)floor(e);
    *part = e - j0;
    *from = (j0 % len + len) % len;
    return 1;
}

/* The mark of a frame f of a game step on (0 < f < 1) from its last
   frame, whose call kept the ring's newest entry at hud_lead_pos: the
   entry that frame read placed toward the one after it by f (or, with
   vertices=native or precise, the entry by lead_age), the ring left as it
   was. */
static int lead_toward(int idx, unsigned short *v, int num, int den)
{
    int *ring = (int *)hud_lead_points;
    int pos = hud_lead_pos, len = hud_lead_len, q, j, k, r, from;
    int kept_j[4], kept_pos[4], was[3];
    const int *next;
    double part = (double)num / den;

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
    from = j;
    if (q >= 0 && alphaville_vertices_between)
        lead_age(idx, pos, len, part, &from, &part);
    /* (the oldest, read before the newest took its place: no target) */
    for (k = 0; k < 3; k++)
        was[k] = from == pos ? lead_oldest[k] : ring[from * 4 + k];
    next = &ring[((from + 1) % len) * 4];
    for (k = 0; k < 3; k++)
    {
        double d = ((double)next[k] - was[k]) * part;

        ring[j * 4 + k] = was[k] + (int)(d < 0 ? d - 0.5 : d + 0.5);
    }
    /* the game's own steps the ring on by one and keeps an entry there:
       both put back */
    hud_lead_pos = (pos + len - 1) % len;
    r = lead_call(idx, v);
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
        r = lead_call(idx, v);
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
        r = lead_call(idx, v);
        if (num > 0 || (shown && idx >= 0 && alphaville_vertices_between))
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

void hud_draw_gunsight(int a0, int a1)
{
    HudGunsightPrims *p = hud_gunsight_prims[disp_buf];
    int k;

    lead_part_any = 0;
    BELLISSIMA(hud_draw_gunsight)(a0, a1);
    if (!lead_part_any)
        return;
    /* the ring, its range's segments and the mark without a target, each
       placed from the mark */
    PsyX_Nudge_Add(&p->ring, lead_part[0], lead_part[1]);
    for (k = 0; k < 4; k++)
        PsyX_Nudge_Add(&p->ring_fill[k], lead_part[0], lead_part[1]);
    PsyX_Nudge_Add(&p->lead, lead_part[0], lead_part[1]);
}

#ifdef ALPHAVILLE_DEVELOPMENT
/* --log hud (1CEC8.c): which of the main HUD's, the gunsight's, the map's
   and the radar's packets q is */
#include "develop.h"

#define MAIN_FIELD(f, E) { #f, (unsigned long)&((HudPrims *)0)->f, sizeof(((HudPrims *)0)->f), sizeof(E) }
#define SIGHT_FIELD(f, E) { "sight." #f, (unsigned long)&((HudGunsightPrims *)0)->f, sizeof(((HudGunsightPrims *)0)->f), sizeof(E) }
#define MAP_FIELD(f, E) { "map." #f, (unsigned long)&((HudMapPrims *)0)->f, sizeof(((HudMapPrims *)0)->f), sizeof(E) }
#define RADAR_FIELD(f, E) { "radar." #f, (unsigned long)&((RadarPrims *)0)->f, sizeof(((RadarPrims *)0)->f), sizeof(E) }

const char *alphaville_hud_part_draw(const void *q, int *index)
{
    static const AlphavilleHudField main[] = {
        MAIN_FIELD(spd.strip, SPRT),    MAIN_FIELD(spd.num, SPRT),       MAIN_FIELD(spd.digit, SPRT),
        MAIN_FIELD(spd.frame, LINE_F3), MAIN_FIELD(spd.mark, LINE_F2),   MAIN_FIELD(spd.area, DR_AREA),
        MAIN_FIELD(spd.clip, DR_AREA),  MAIN_FIELD(alt.strip, SPRT),     MAIN_FIELD(alt.num, SPRT),
        MAIN_FIELD(alt.digit, SPRT),    MAIN_FIELD(alt.frame, LINE_F3),  MAIN_FIELD(alt.mark, LINE_F2),
        MAIN_FIELD(alt.area, DR_AREA),  MAIN_FIELD(alt.clip, DR_AREA),   MAIN_FIELD(hdg.strip, SPRT),
        MAIN_FIELD(hdg.num, SPRT),      MAIN_FIELD(hdg.digit, SPRT),     MAIN_FIELD(hdg.frame, LINE_F3),
        MAIN_FIELD(hdg.mark, LINE_F2),  MAIN_FIELD(hdg.area, DR_AREA),   MAIN_FIELD(hdg.clip, DR_AREA),
        MAIN_FIELD(ladder_num, SPRT),   MAIN_FIELD(f7AC, LINE_F2),       MAIN_FIELD(ladder, LINE_F3),
        MAIN_FIELD(area, DR_AREA),      MAIN_FIELD(clip, DR_AREA),       MAIN_FIELD(fA84, LINE_F2),
        MAIN_FIELD(fAA4, LINE_F4),      MAIN_FIELD(alert_tpage, DR_TPAGE), MAIN_FIELD(alert_bg, TILE),
        MAIN_FIELD(alert, SPRT),        MAIN_FIELD(fDE4, SPRT),          MAIN_FIELD(fE34, TILE),
        MAIN_FIELD(fED4, POLY_FT4),     MAIN_FIELD(fF24, POLY_F3),       MAIN_FIELD(warn, SPRT),
    };
    static const AlphavilleHudField sight[] = {
        SIGHT_FIELD(ring, SPRT),      SIGHT_FIELD(ring_fill, SPRT),  SIGHT_FIELD(lead, SPRT),
        SIGHT_FIELD(bar, TILE),       SIGHT_FIELD(bar_line, LINE_F3), SIGHT_FIELD(bar_arrow, POLY_F3),
        SIGHT_FIELD(far_dot, SPRT),   SIGHT_FIELD(far_mark, SPRT),   SIGHT_FIELD(label, SPRT),
    };
    static const AlphavilleHudField map[] = {
        MAP_FIELD(map, POLY_FT4), MAP_FIELD(north, LINE_F4), MAP_FIELD(frame, LINE_F3),
        MAP_FIELD(edge, LINE_F3), MAP_FIELD(bound, LINE_F3), MAP_FIELD(plr, SPRT),
        MAP_FIELD(blip, SPRT),    MAP_FIELD(tgt_arrow, POLY_F3), MAP_FIELD(bg, TILE),
        MAP_FIELD(area, DR_AREA), MAP_FIELD(tpage, DR_TPAGE),
    };
    static const AlphavilleHudField radar[] = {
        RADAR_FIELD(frame, SPRT),  RADAR_FIELD(fov, LINE_F3),   RADAR_FIELD(arc, LINE_F4),
        RADAR_FIELD(box, LINE_F3), RADAR_FIELD(bg, TILE),       RADAR_FIELD(area, DR_AREA),
        RADAR_FIELD(ofs, RadarEnv2), RADAR_FIELD(tpage, DR_TPAGE), RADAR_FIELD(noise, TILE),
        RADAR_FIELD(blip, SPRT),   RADAR_FIELD(dot, TILE),      RADAR_FIELD(msl, TILE),
        RADAR_FIELD(mark, SPRT),   RADAR_FIELD(la, LINE_F2),    RADAR_FIELD(lb, LINE_F2),
        RADAR_FIELD(lc, LINE_F3),
    };
    const char *name;

#define FIELDS(a) a, (int)(sizeof(a) / sizeof(a[0]))
    if ((name = alphaville_hud_field(hud_prims[disp_buf], FIELDS(main), q, index)) ||
        (name = alphaville_hud_field(hud_gunsight_prims[disp_buf], FIELDS(sight), q, index)) ||
        (name = alphaville_hud_field(hud_map_prims[disp_buf], FIELDS(map), q, index)) ||
        (name = alphaville_hud_field(hud_radar_prims[disp_buf], FIELDS(radar), q, index)))
        return name;
#undef FIELDS
    return NULL;
}
#endif
