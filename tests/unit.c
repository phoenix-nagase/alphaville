/* The port's own code, without the game or a disc (tests/CMakeLists.txt):
   the player's folder, the memory card's files, the console's addresses,
   controls.cfg, the logic's clock, the times it opens (timed), the finer
   state of what it steps (fine), the turns it shares among its steps
   (turn) and PsyCross's drawing environment packet (draw_env).

       alphaville_unit WORK

   WORK is an empty folder for the settings (ctest empties it first). Prints
   each check that fails; exits 1 if any did. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The parser is static: the test reads input.c's own variables. */
#include "../src/input.c"

#include "card.h"
#include "clock.h"
#include "fine.h"
#include "timed.h"
#include "turn.h"
#include "memory.h"
#include "prefs.h"

#include <libgte.h>
#include <libgpu.h>

static int failed;

#define CHECK(cond)                                                       \
    do                                                                    \
    {                                                                     \
        if (!(cond))                                                      \
        {                                                                 \
            printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond);     \
            failed++;                                                     \
        }                                                                 \
    } while (0)

static void write_file(const char *dir, const char *name, const char *text)
{
    char path[1024];
    FILE *f;

    snprintf(path, sizeof path, "%s/%s", dir, name);
    f = fopen(path, "w");
    if (f)
    {
        fputs(text, f);
        fclose(f);
    }
}

/* ALPHAVILLE_PREFS names the folder, made if it is not there. */
static void test_prefs(const char *work)
{
    char *path = alphaville_prefs_path("controls.cfg");
    char want[1024];

    snprintf(want, sizeof want, "%s/controls.cfg", work);
    CHECK(path && strcmp(path, want) == 0);
    free(path);
}

/* A card is a folder; a file is written whole, read back, listed in whole
   blocks; a missing file is neither read nor rewritten. */
static void test_card(void)
{
    static unsigned char out[ALPHAVILLE_CARD_BLOCK * 2], in[sizeof out];
    AlphavilleCardFile files[4];
    int i, n;

    for (i = 0; i < (int)sizeof out; i++)
        out[i] = (unsigned char)(i * 7);

    CHECK(alphaville_card_check(0, 0) == 1);
    CHECK(alphaville_card_dir(0, 0, files, 4) == 0);
    CHECK(alphaville_card_write(0, 0, "BASLUS-00404ACECMBT2", out, sizeof out, 0) == -1);
    CHECK(alphaville_card_write(0, 0, "BASLUS-00404ACECMBT2", out, sizeof out, 1) == 0);
    CHECK(alphaville_card_read(0, 0, "BASLUS-00404ACECMBT2", in, sizeof in) == 0);
    CHECK(memcmp(in, out, sizeof out) == 0);

    n = alphaville_card_dir(0, 0, files, 4);
    CHECK(n == 1);
    if (n == 1)
    {
        CHECK(strcmp(files[0].name, "BASLUS-00404ACECMBT2") == 0);
        CHECK(files[0].size == (int)sizeof out);
    }

    out[0] ^= 0xFF;
    CHECK(alphaville_card_write(0, 0, "BASLUS-00404ACECMBT2", out, sizeof out, 0) == 0);
    CHECK(alphaville_card_read(0, 0, "BASLUS-00404ACECMBT2", in, sizeof in) == 0);
    CHECK(in[0] == out[0]);

    CHECK(alphaville_card_read(0, 0, "BASLUS-00404NOSUCH", in, 16) == -1);
    CHECK(alphaville_card_read(0, 0, "BASLUS-00404ACECMBT2", in, sizeof in + 1) == -1);
    CHECK(alphaville_card_dir(1, 0, files, 4) == 0);
}

static int probe = 0x5A5A; /* in the executable's data, the arena */

/* The console's addresses the game keeps in 32 bits: its main memory, and
   the low 32 bits of an address in the arena. */
static void test_memory(void)
{
    alphaville_memory_init();
    CHECK(alphaville_ptr32(0) == NULL);
    CHECK(alphaville_ptr32(0x80000000u) == (void *)alphaville_ram);
    CHECK(alphaville_ptr32(0x80010000u) == (void *)ALPHAVILLE_FIXED_RAM(0x80010000));
    CHECK(alphaville_ptr32(0x801FFFFCu) == (void *)(alphaville_ram + 0x1FFFFC));
    CHECK(alphaville_ptr32((unsigned int)(uintptr_t)&probe) == (void *)&probe);
    CHECK(alphaville_ptr32((unsigned int)(uintptr_t)alphaville_ram) == (void *)alphaville_ram);

    /* Where an arena may be: macOS's executable (moved less than 4 GB from
       0x100000000), Linux's and Windows' at their fixed addresses, the web's
       memory from 0. */
    CHECK(!alphaville_memory_clashes(0x105004000ull, 0x1000000));
    CHECK(!alphaville_memory_clashes(0x400000ull, 0x1000000));
    CHECK(!alphaville_memory_clashes(0x140000000ull, 0x1000000));
    CHECK(!alphaville_memory_clashes(0, 0x800000));
    /* Where it may not: its low 32 bits across 0x80000000, inside the
       console's 2 MB, or starting in them. */
    CHECK(alphaville_memory_clashes(0x57F800000ull, 0x1000000));
    CHECK(alphaville_memory_clashes(0x580100000ull, 0x1000));
    CHECK(alphaville_memory_clashes(0x5801FF000ull, 0x2000));
    CHECK(alphaville_memory_clashes(0x80000000ull, 0x1000));
    /* Just outside: ending at 0x80000000, starting at 0x80200000. */
    CHECK(!alphaville_memory_clashes(0x57FFFF000ull, 0x1000));
    CHECK(alphaville_memory_clashes(0x57FFFF000ull, 0x1001));
    CHECK(!alphaville_memory_clashes(0x580200000ull, 0x1000000));
    /* Wrapping at 4 GB, to the low addresses: no clash. */
    CHECK(!alphaville_memory_clashes(0x2FFFF0000ull, 0x20000));
    CHECK(!alphaville_memory_clashes(0x123, 0));
}

/* controls.cfg: what a player writes replaces the defaults, and the file
   written when there is none reads back as the defaults, the modern
   preset's; the presets, and a file's lines over them. */
static void test_controls(const char *work)
{
    InputButton *cross, *l2;
    InputButton defaults[INPUT_BUTTONS];
    int i;

    write_file(work, "controls.cfg",
               "# a player's\n"
               "mode = digital\n"
               "key.cross = J, Space   # two keys\n"
               "pad.cross = -lefty, a\n"
               "key.l2 = none\n"
               "throttle = none\n"
               "yaw = rightx, -leftx\n"
               "rumble = off\n"
               "key.vertices = F2, 3\n"
               "key.framerate = none\n"
               "key.menu = F10\n"
               "no.such = 1\n");
    alphaville_input_init();
    cross = input_button("cross");
    l2 = input_button("l2");
    CHECK(input_mode == INPUT_DIGITAL);
    CHECK(input_rumble_on == 0);
    CHECK(cross && cross->key_count == 2 && cross->key[0] == SDL_SCANCODE_J &&
          cross->key[1] == SDL_SCANCODE_SPACE);
    CHECK(cross && cross->pad_count == 2 && cross->padbind[0].axis == 1 &&
          cross->padbind[0].index == SDL_CONTROLLER_AXIS_LEFTY && cross->padbind[0].sign == -1 &&
          cross->padbind[1].axis == 0 && cross->padbind[1].index == SDL_CONTROLLER_BUTTON_A);
    CHECK(l2 && l2->key_count == 0);
    CHECK(input_throttle.count == 0);
    CHECK(input_yaw.count == 2 && input_yaw.axis[1] == SDL_CONTROLLER_AXIS_LEFTX &&
          input_yaw.sign[1] == -1);
    CHECK(alphaville_input_bit("cross") == 0x4000 && alphaville_input_bit("Start") == 0x0008 &&
          alphaville_input_bit("nothing") == 0);
    /* The settings' keys and the menu's. */
    CHECK(alphaville_input_hotkey(SDL_SCANCODE_F2) && strcmp(alphaville_input_hotkey(SDL_SCANCODE_F2), "vertices") == 0);
    CHECK(alphaville_input_hotkey(SDL_SCANCODE_3) && strcmp(alphaville_input_hotkey(SDL_SCANCODE_3), "vertices") == 0);
    CHECK(alphaville_input_hotkey(SDL_SCANCODE_1) == NULL);
    CHECK(alphaville_input_hotkey(SDL_SCANCODE_7) && strcmp(alphaville_input_hotkey(SDL_SCANCODE_7), "edges") == 0);
    {
        SDL_Event e;

        memset(&e, 0, sizeof e);
        e.type = SDL_KEYDOWN;
        e.key.keysym.scancode = SDL_SCANCODE_F10;
        CHECK(alphaville_input_menu_event(&e));
        e.key.repeat = 1;
        CHECK(!alphaville_input_menu_event(&e));
        e.key.repeat = 0;
        e.key.keysym.scancode = SDL_SCANCODE_F1;
        CHECK(!alphaville_input_menu_event(&e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_GUIDE;
        CHECK(alphaville_input_menu_event(&e));
    }

    /* No file: the defaults, written out; read back, the same. */
    {
        char path[1024];

        snprintf(path, sizeof path, "%s/controls.cfg", work);
        remove(path);
    }
    input_mode = INPUT_AUTO;
    input_rumble_on = 1;
    alphaville_input_init();
    memcpy(defaults, input_buttons, sizeof defaults);
    CHECK(input_button("cross")->key_count == 2 && input_button("cross")->pad_count == 1);
    alphaville_input_init();
    for (i = 0; i < INPUT_BUTTONS; i++)
    {
        CHECK(input_buttons[i].key_count == defaults[i].key_count);
        CHECK(memcmp(input_buttons[i].key, defaults[i].key, sizeof defaults[i].key) == 0);
        CHECK(input_buttons[i].pad_count == defaults[i].pad_count);
        CHECK(memcmp(input_buttons[i].padbind, defaults[i].padbind,
                     defaults[i].pad_count * sizeof(InputPadBind)) == 0);
    }
    CHECK(input_mode == INPUT_AUTO && input_rumble_on == 1);
    CHECK(alphaville_input_hotkey(SDL_SCANCODE_1) && strcmp(alphaville_input_hotkey(SDL_SCANCODE_1), "framerate") == 0);
    CHECK(alphaville_input_hotkey(SDL_SCANCODE_F2) == NULL);

    /* The new file's preset: modern, its lines there to change. */
    CHECK(input_throttle.count == 2 && input_throttle.axis[0] == SDL_CONTROLLER_AXIS_TRIGGERRIGHT &&
          input_throttle.axis[1] == SDL_CONTROLLER_AXIS_TRIGGERLEFT &&
          input_throttle.sign[1] == -1);
    CHECK(input_yaw.count == 0);
    CHECK(input_lookx.count == 1 && input_lookx.axis[0] == SDL_CONTROLLER_AXIS_RIGHTX);
    CHECK(input_looky.count == 1 && input_looky.axis[0] == SDL_CONTROLLER_AXIS_RIGHTY);
    CHECK(input_button("r1")->pad_count == 0 && input_button("r1")->key_count == 1);
    CHECK(input_button("l2")->pad_count == 1 && input_button("l2")->padbind[0].axis == 0 &&
          input_button("l2")->padbind[0].index == SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
    CHECK(input_button("select")->pad_count == 2 &&
          input_button("select")->padbind[1].index == SDL_CONTROLLER_BUTTON_LEFTSTICK);
    CHECK(input_button("lookback")->pad_count == 1 &&
          input_button("lookback")->padbind[0].index == SDL_CONTROLLER_BUTTON_RIGHTSTICK);
    CHECK(input_button("r3")->pad_count == 0);
    CHECK(alphaville_input_target_hold() == 250);
    {
        int side, updown;

        alphaville_input_look_range(&side, &updown);
        CHECK(side == 0x800 && updown == 0x400);
    }
    CHECK(alphaville_input_bit("lookback") == INPUT_LOOK_BACK);
    {
        char path[1024], text[16384];
        FILE *f;
        size_t n;

        snprintf(path, sizeof path, "%s/controls.cfg", work);
        f = fopen(path, "r");
        n = f ? fread(text, 1, sizeof text - 1, f) : 0;
        text[n] = 0;
        if (f)
            fclose(f);
        CHECK(strstr(text, "\npreset = modern\n") != NULL);
        CHECK(strstr(text, "\n#throttle = righttrigger, -lefttrigger\n") != NULL);
        CHECK(strstr(text, "\n#key.cross = K, Space\n") != NULL);
        CHECK(strstr(text, "\n#pad.select = back, leftstick\n") != NULL);
        CHECK(strstr(text, "\n#key.lookback = Keypad 5, B\n") != NULL);
        CHECK(strstr(text, "\n#targethold = 0.25\n") != NULL);
        CHECK(strstr(text, "\n#lookside = 180\n#lookupdown = 90\n") != NULL);
    }

    /* Another preset, wherever its line is, and a line over it. */
    write_file(work, "controls.cfg",
               "targethold = 0.5\n"
               "lookside = 135\n"
               "lookupdown = 200   # past straight up: 90\n"
               "pad.lookback = y\n"
               "preset = original+camera\n");
    alphaville_input_init();
    CHECK(input_throttle.count == 0 && input_yaw.count == 0);
    CHECK(input_lookx.count == 1);
    CHECK(input_button("r1")->pad_count == 1 && input_button("l2")->pad_count == 1 &&
          input_button("l2")->padbind[0].index == SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    CHECK(input_button("lookback")->pad_count == 1 &&
          input_button("lookback")->padbind[0].index == SDL_CONTROLLER_BUTTON_Y);
    CHECK(alphaville_input_target_hold() == 500);
    {
        int side, updown;

        alphaville_input_look_range(&side, &updown);
        CHECK(side == 0x600 && updown == 0x400);
    }

    /* No preset line: the original, as files had before presets. */
    write_file(work, "controls.cfg", "rumble = on\n");
    alphaville_input_init();
    CHECK(input_throttle.count == 1 && input_throttle.axis[0] == SDL_CONTROLLER_AXIS_RIGHTY &&
          input_throttle.sign[0] == -1);
    CHECK(input_yaw.count == 1 && input_lookx.count == 0 && input_looky.count == 0);
    CHECK(input_button("lookback")->pad_count == 0 && input_button("lookback")->key_count == 0);
    CHECK(input_button("select")->pad_count == 1);
    CHECK(alphaville_input_target_hold() == 0);
}

/* The logic's clock (src/game/clock.h) over 3000 game steps, in logic
   steps of dt = num/den, the count stepped as the game steps its own: in
   the logic step that completes a game step. */
static void clock_run(int num, int den)
{
    enum { STEPS = 3000, PERIOD = 7, OFFSET = 3 };
    int count = 0, at_90 = 0, every = 0, every_30 = 0, steps = 0;
    int shares_ok = 1, counts_ok = 1, times_ok = 1, late_ok = 1;
    int n, d;

    alphaville_clock_reset();
    while (count < STEPS)
    {
        int whole = alphaville_clock_begin(num, den);
        double t = alphaville_clock_time();
        int e = alphaville_clock_every(count, 30, 0);

        /* the count is the whole part of the clock's time */
        if (count != (int)t)
            counts_ok = 0;
        if (alphaville_clock_crossed(count, 90))
        {
            at_90++;
            /* within a logic step of the 30 a second game's time */
            if (t < 90 || t >= 90 + (double)num / den)
                late_ok = 0;
        }
        every += alphaville_clock_every(count, PERIOD, OFFSET);
        every_30 += e;
        /* a multiple of 30 is crossed in the step it lies in */
        if (e)
        {
            double m = 30 * ceil(t / 30);

            if (m < t || m >= t + (double)num / den)
                times_ok = 0;
        }
        if (alphaville_clock_share(4096) < 0 || alphaville_clock_share(4096) >= 4096)
            shares_ok = 0;
        alphaville_clock_end();
        count += whole;
        steps++;
        if (alphaville_clock_time() != t + (double)num / den && den == 2)
            times_ok = 0;
    }
    alphaville_clock_dt(&n, &d);
    CHECK(n == num && d == den);
    CHECK(counts_ok);
    CHECK(shares_ok);
    CHECK(times_ok);
    CHECK(late_ok);
    /* a time is crossed once, whatever the steps' length */
    CHECK(at_90 == 1);
    /* the logic steps add up to the game's exactly */
    CHECK(num > den || (long long)steps * num == (long long)STEPS * den);
    /* the times with (count + 3) % 7 == 0 below the end, each once */
    {
        int want = 0, c;

        for (c = 0; c < count; c++)
            want += (c + OFFSET) % PERIOD == 0;
        CHECK(every == want || (num > den && every >= want && every <= want + 1));
        CHECK(every_30 == (count + 29) / 30 || num > den);
    }
}

/* The display's frames (alphaville_clock_frame): what a frame's time is
   taken as, and a run of frames of varying lengths, the display's rate
   changed mid-way, on the clock: the count the whole part of its time,
   each whole time crossed once, the steps adding up to the frames' times
   but for what was let go, and the gate (alphaville_clock_whole, given
   the next step's length) telling ahead every step that completes a game
   step. */
static void test_clock_frames(void)
{
    int num, den, k, i;
    int count = 0, crossed = 0, told = 1, counts_ok = 1, back = 0;
    double last = 0, sum = 0, let_go = 0;
    unsigned int seed = 12345;
    int nums[4000], dens[4000];

    /* on time, within a tenth of the period: 30/rate exactly */
    CHECK(alphaville_clock_frame(1.0 / 144, 144, &num, &den) == ALPHAVILLE_FRAME_ON_TIME);
    CHECK(num == 30 * 64 && den == 144 * 64);
    CHECK(alphaville_clock_frame(1.04 / 144, 144, &num, &den) == ALPHAVILLE_FRAME_ON_TIME && num == 30 * 64);
    CHECK(alphaville_clock_frame(1.0 / 165, 165, &num, &den) == ALPHAVILLE_FRAME_ON_TIME && num * 11 == den * 2);
    /* two frames dropped: three of the display's, measured */
    k = alphaville_clock_frame(3.0 / 144, 144, &num, &den);
    CHECK(k == ALPHAVILLE_FRAME_MEASURED && num == 3 * 30 * 64);
    /* a hitch longer than a game step: one game step */
    CHECK(alphaville_clock_frame(0.08, 144, &num, &den) == ALPHAVILLE_FRAME_CAPPED && num == den);
    /* a wait of more than four game steps (the window moved): a frame */
    CHECK(alphaville_clock_frame(0.5, 144, &num, &den) == ALPHAVILLE_FRAME_WAIT && num == 30 * 64);
    CHECK(alphaville_clock_frame(0, 60, &num, &den) == ALPHAVILLE_FRAME_WAIT && num * 2 == den);
    /* no time at all: the shortest step */
    CHECK(alphaville_clock_frame(0.0001, 144, &num, &den) == ALPHAVILLE_FRAME_SHORTEST_KIND);
    CHECK(num * ALPHAVILLE_FRAME_SHORTEST == den);
    /* a display of 25 a second: a game step each, the game slower */
    alphaville_clock_frame(1.0 / 25, 25, &num, &den);
    CHECK(num == den);

    /* A run of 4000 frames, 144 a second and then 60, jittered. */
    for (i = 0; i < 4000; i++)
    {
        double u, t;

        seed = seed * 1103515245u + 12345u;
        u = (seed >> 8) / 16777216.0;
        t = (i < 2000 ? 1.0 / 144 : 1.0 / 60) * (u < 0.1 ? 2.5 : u < 0.2 ? 0.3 : 0.9 + 0.2 * u);
        if (i % 700 == 0)
            t = 0.07;
        k = alphaville_clock_frame(t, i < 2000 ? 144 : 60, &nums[i], &dens[i]);
        sum += t;
        if (k == ALPHAVILLE_FRAME_CAPPED)
            let_go += t - 1.0 / 30;
    }
    alphaville_clock_reset();
    for (i = 0; i < 4000; i++)
    {
        int whole = alphaville_clock_begin(nums[i], dens[i]);
        double t = alphaville_clock_time();

        if (t < last - 1e-12)
            back = 1;
        if (count != (int)t)
            counts_ok = 0;
        crossed += alphaville_clock_crossed(count, 300);
        alphaville_clock_end();
        count += whole;
        last = alphaville_clock_time();
        /* told ahead: a step completes a game step when the step before
           said it would, given its length */
        if (i + 1 < 4000 && (alphaville_clock_whole(nums[i + 1], dens[i + 1]) > 0) !=
                                (alphaville_clock_time() + (double)nums[i + 1] / dens[i + 1] >= count + 1 - 1e-9))
            told = 0;
    }
    CHECK(!back);
    CHECK(counts_ok);
    CHECK(crossed == 1);
    CHECK(told);
    /* the clock's time is the steps' added up, to a part of the change
       of rate's rounding; and the frames' times less what the hitches let
       go, to the tenth a frame on time is taken to be the display's */
    {
        double steps = 0;

        for (i = 0; i < 4000; i++)
            steps += (double)nums[i] / dens[i];
        CHECK(fabs(alphaville_clock_time() - steps) <= 1.0 / (60 * 64) + 1e-9);
        CHECK(fabs(alphaville_clock_time() - (sum - let_go) * 30) < 0.05 * steps);
    }
    alphaville_clock_reset();
}

static void test_clock(void)
{
    int count, whole;

    /* Steps of 1: the game's own tests on its counts, and no fraction. */
    alphaville_clock_reset();
    for (count = 0; count < 200; count++)
    {
        whole = alphaville_clock_begin(1, 1);
        CHECK(whole == 1);
        CHECK(alphaville_clock_crossed(count, 120) == (count == 120));
        CHECK(alphaville_clock_every(count, 8, 0) == ((count & 7) == 0));
        CHECK(alphaville_clock_every(count, 9, 5) == ((count + 5) % 9 == 0));
        CHECK(alphaville_clock_every(count, 2, 1) == (count & 1));
        CHECK(alphaville_clock_share(4096) == 0);
        CHECK(alphaville_clock_time() == count);
        alphaville_clock_end();
    }
    /* Outside a step nothing is crossed. */
    CHECK(!alphaville_clock_crossed(200, 200));
    CHECK(alphaville_clock_every(200, 8, 0) == 0);

    /* 60, 144, 120, 240 and 50 a second, and steps longer than the
       game's (20 a second, and 24). */
    clock_run(1, 2);
    clock_run(5, 24);
    clock_run(1, 4);
    clock_run(1, 8);
    clock_run(3, 5);
    clock_run(3, 2);
    clock_run(5, 4);

    /* Half steps: the game's step in every second one, the share of a
       frame between at a half. */
    alphaville_clock_reset();
    CHECK(alphaville_clock_whole(1, 2) == 0 && alphaville_clock_whole(3, 2) == 1);
    CHECK(alphaville_clock_begin(1, 2) == 0);
    CHECK(alphaville_clock_crossed(0, 0) && alphaville_clock_share(4096) == 2048);
    /* the step after this one completes a game step; one of 5/2 from
       there, three */
    CHECK(alphaville_clock_whole(1, 2) == 1 && alphaville_clock_whole(5, 2) == 3);
    alphaville_clock_end();
    CHECK(alphaville_clock_whole(1, 2) == 1 && alphaville_clock_whole(1, 4) == 0);
    CHECK(alphaville_clock_begin(1, 2) == 1);
    CHECK(!alphaville_clock_crossed(0, 0) && !alphaville_clock_crossed(0, 1));
    CHECK(alphaville_clock_share(4096) == 0 && alphaville_clock_time_end() == 1);
    alphaville_clock_end();
    CHECK(alphaville_clock_begin(1, 2) == 0 && alphaville_clock_crossed(1, 1));
    alphaville_clock_end();
    /* The step's parts changed mid-way: the fraction kept (a half, as 12
       of 24), a step of 3 game steps completes three. */
    CHECK(alphaville_clock_begin(5, 24) == 0 && alphaville_clock_share(24) == 17);
    alphaville_clock_end();
    CHECK(alphaville_clock_begin(3, 1) == 3);
    alphaville_clock_end();
    alphaville_clock_reset();
}

/* What the clock runs (src/game/timed.h): a game of three counts stepped
   by the clock in logic steps of num/den, with something done on the mode's
   steps where (count + 3) % 7 == 0 and at the phase's step 90, by the
   converted code when the time is open and by the game's own step
   otherwise. The game pauses for a while at the mode's step 400 and sets
   the phase's count to 0 at its step 250, in its step, as the flight does. */
static int timed_done[4096], timed_at_90, timed_hook, timed_place, timed_late;
static double timed_t, timed_dt;

static void timed_hook_run(void)
{
    int n;

    for (n = 0; n < 4096; n++)
    {
        if ((n + 3) % 7 == 0 && alphaville_timed_crossed(ALPHAVILLE_TIMED_MODE, n))
        {
            CHECK(alphaville_timed_every(ALPHAVILLE_TIMED_MODE, 7, 3));
            timed_done[n]++;
            timed_hook++;
            /* in the logic step that holds the time */
            if (n < timed_t || n >= timed_t + timed_dt)
                timed_late++;
        }
    }
    if (alphaville_timed_crossed(ALPHAVILLE_TIMED_PHASE, 90))
        timed_at_90++;
}

static void timed_run(int num, int den)
{
    enum { STEPS = 3000 };
    int counts[ALPHAVILLE_TIMED_COUNTS] = { 0, 0, 0 };
    int paused = 0, pause_left = 9, phases = 0, n, k;

    alphaville_clock_reset();
    alphaville_timed_reset();
    memset(timed_done, 0, sizeof timed_done);
    timed_at_90 = timed_hook = timed_place = timed_late = 0;
    timed_dt = (double)num / den;
    while (counts[0] < STEPS)
    {
        int whole = alphaville_clock_begin(num, den);

        /* the count's time: the clock goes on while the game is paused */
        timed_t = alphaville_clock_time();
        timed_t = counts[0] + (timed_t - floor(timed_t));
        alphaville_timed_before(counts, whole, paused);
        timed_hook_run();
        for (k = 0; k < whole; k++)
        {
            /* the game's step */
            paused = counts[0] == 400 && pause_left-- > 0;
            if (!paused)
            {
                n = counts[0];
                if ((n + 3) % 7 == 0 && !alphaville_timed_served(ALPHAVILLE_TIMED_MODE, n))
                {
                    timed_done[n]++;
                    timed_place++;
                }
                if (counts[1] == 90 && !alphaville_timed_served(ALPHAVILLE_TIMED_PHASE, 90))
                    timed_at_90++;
                counts[0]++;
                counts[1]++;
                counts[2]++;
                if (counts[1] == 250)
                {
                    counts[1] = 0;
                    phases++;
                }
            }
            if (k == 0)
            {
                alphaville_timed_after(counts);
                timed_hook_run();
            }
        }
        alphaville_timed_close();
        CHECK(!alphaville_timed_crossed(ALPHAVILLE_TIMED_MODE, counts[0]));
        alphaville_clock_end();
    }
    /* each time once, by the clock or by the game's step */
    for (n = 0; n < STEPS; n++)
    {
        if (timed_done[n] != ((n + 3) % 7 == 0))
            break;
    }
    CHECK(n == STEPS);
    CHECK(timed_at_90 == phases + (counts[1] > 90));
    CHECK(timed_late == 0 || num > den);
    if (num == den)
        CHECK(timed_hook == 0); /* steps of 1: all the game's own */
    else if (num < den)
        CHECK(timed_place == 0); /* shorter: all by the clock */
}

static void test_timed(void)
{
    timed_run(1, 1);
    timed_run(1, 2);
    timed_run(5, 24);
    timed_run(1, 4);
    timed_run(1, 8);
    timed_run(3, 5);
    timed_run(3, 2);
    timed_run(5, 4);
    timed_run(2, 1);
    timed_run(5, 2);
}

/* Finer state (src/game/fine.h): a game of one thing with a place moved by
   a velocity that gravity adds to each step, a place moved evenly, an
   angle kept under 4096 and a fade held at 0, stepped by the clock in
   logic steps of num/den as the port steps the flight's (up to the whole
   time, the game's step, seated, on past it). The game pauses for a while
   at its step 40, and the thing is replaced by a new one at step 100. */
static void fine_run(int num, int den)
{
    enum { STEPS = 300, GRAVITY = 0x744 };
    static int places[STEPS + 2];
    AlphavilleFine q;
    AlphavilleFineSeat v[4];
    int x = 1000, vx = -70000, y = 5, angle = 4000, fade = 0x8000;
    int count = 0, pause_left = 7, stood = 0, owed, off = 0, uneven = 0, behind = 0;
    double dt = (double)num / den, most = 0;

    memset(&q, 0, sizeof q);
    memset(v, 0, sizeof v);
    alphaville_clock_reset();
    alphaville_fine_reset();
    while (count < STEPS)
    {
        int whole = alphaville_clock_begin(num, den);
        int past_num, past_den, paused = 0;
        double before[4], t = alphaville_fine_time();
        int was = q.live;

        alphaville_clock_past(&past_num, &past_den);
        memcpy(before, q.at, sizeof before);
        /* not while the game stands: its counts and its things wait */
        if (!whole && q.live && !stood)
        {
            alphaville_fine_advance(dt);
            alphaville_fine_move(&q);
            /* by the step's share of the amount: the gravity's part is
               GRAVITY dt dt / 2 */
            if (fabs(q.at[1] - before[1] - dt * 300000) > 1e-6 ||
                fabs(q.at[0] - before[0] - dt * (q.rate[0] - GRAVITY * dt / 2)) > 1e-6)
                uneven++;
        }
        for (owed = whole; owed > 0; owed--)
        {
            int values[4], same = count != 100;

            paused = stood = count == 40 && pause_left-- > 0;
            if (paused)
                break;
            alphaville_fine_advance(alphaville_fine_left());
            alphaville_fine_move(&q);
            /* the game's step */
            if (count == 100)
            {
                x = -5000000;
                vx = 123456;
            }
            x += vx;
            vx += GRAVITY;
            y += 300000;
            angle += 0x60;
            if (angle >= 0x1000)
                angle &= 0xFFF;
            fade -= 0x700;
            if (fade < 0)
                fade = 0;
            count++;
            places[count] = x;
            values[0] = x;
            values[1] = y;
            values[2] = angle;
            values[3] = fade;
            if (q.live && same)
            {
                double error;

                if (!alphaville_fine_landed(&q, values, &error))
                    off++;
                if (error > most)
                    most = error;
            }
            v[0].at = x;
            v[0].step = vx;
            v[0].gain = GRAVITY;
            v[1].at = y;
            v[1].step = 300000;
            v[2].at = angle;
            v[2].step = 0x60;
            v[2].wrap = 0x1000;
            v[3].at = fade;
            v[3].step = -0x700;
            v[3].limited = 1;
            alphaville_fine_seat(&q, same, 4, v);
            if (owed == 1 && past_num)
            {
                alphaville_fine_advance((double)past_num / past_den);
                alphaville_fine_move(&q);
            }
        }
        /* never a whole game step's amount in a shorter logic step */
        if (num < den && was && count != 101 && !paused &&
            fabs(q.at[1] - before[1]) > 300000 * (alphaville_fine_time() - t) + 1e-6)
            uneven++;
        /* a game step behind, the place is between the game's two before */
        if (q.live && count > 2 && count != 101 && count != 102 && !stood)
        {
            double out[4], back = alphaville_fine_time() - 1.0, part = back - floor(back);
            int n = (int)floor(back);
            double lo = places[n], hi = places[n + 1];

            alphaville_fine_at(&q, back, out);
            /* (by a gravity's worth where the velocity turns round) */
            if (out[0] < (lo < hi ? lo : hi) - GRAVITY || out[0] > (lo < hi ? hi : lo) + GRAVITY)
                behind++;
            if (part == 0 && out[0] != places[n])
                behind++;
        }
        alphaville_clock_end();
    }
    CHECK(off == 0);
    CHECK(most < 1e-3);
    CHECK(uneven == 0);
    CHECK(behind == 0);
    CHECK(fade == 0 && q.at[3] == 0);
}

static void test_fine(void)
{
    AlphavilleFine q;
    AlphavilleFineSeat v = { 0 };
    double out[1];

    fine_run(1, 1);
    fine_run(1, 2);
    fine_run(5, 24);
    fine_run(1, 4);
    fine_run(1, 16);
    fine_run(3, 5);
    fine_run(3, 2);
    fine_run(5, 2);

    /* a thing made at a whole time is there from then: before, where it
       was made; after the last kept, where it is */
    memset(&q, 0, sizeof q);
    alphaville_fine_reset();
    alphaville_fine_advance(1.0);
    v.at = 100;
    v.step = 40;
    alphaville_fine_seat(&q, 0, 1, &v);
    alphaville_fine_advance(0.25);
    alphaville_fine_move(&q);
    CHECK(alphaville_fine_time() == 1.25 && alphaville_fine_left() == 0.75 && q.at[0] == 110);
    CHECK(!alphaville_fine_at(&q, 0.5, out) && out[0] == 100);
    CHECK(alphaville_fine_at(&q, 1.125, out) && out[0] == 105);
    CHECK(!alphaville_fine_at(&q, 2.0, out) && out[0] == 110);
    /* a part past the whole time stops on it */
    alphaville_fine_advance(0.9);
    alphaville_fine_move(&q);
    CHECK(alphaville_fine_time() == 2.0 && q.at[0] == 140 && alphaville_fine_left() == 1.0);
    alphaville_fine_drop(&q);
    alphaville_fine_advance(0.5);
    alphaville_fine_move(&q);
    CHECK(q.at[0] == 140);
    alphaville_fine_reset();
}

/* Turns in finer state (src/game/turn.h): a game step's turn, as the game
   makes it from three whole angles (yaw * pitch * roll, in the aircraft's
   own axes), shared among logic steps: the shares one after the other are
   the turn, each the same axis and its share of the angle; the game's
   matrices and angles come back from the quaternion to their rounding. */
static double turn_apart(AlphavilleTurn a, AlphavilleTurn b)
{
    return alphaville_turn_angle(alphaville_turn_step(a, b));
}

static void turn_run(int num, int den)
{
    /* an attitude, and a step's turn of 7, -3 and 31 angle units */
    AlphavilleTurn at = alphaville_turn_of_angles(-300, 1700, 950);
    AlphavilleTurn step = alphaville_turn_of_angles(7, -3, 31);
    AlphavilleTurn whole = alphaville_turn_then(at, step), q = at, sum = alphaville_turn_none();
    double angle = alphaville_turn_angle(step), had = 0;
    int k, steps = (den + num - 1) / num;

    for (k = 0; k < steps; k++)
    {
        double part = k + 1 < steps ? (double)num / den : 1 - had;
        AlphavilleTurn before = q;

        sum = alphaville_turn_then(sum, alphaville_turn_part(step, part));
        q = alphaville_turn_then(at, sum);
        had += part;
        /* each share its part of the angle, never the whole turn at once */
        CHECK(fabs(turn_apart(before, q) - part * angle) < 1e-6);
    }
    CHECK(turn_apart(q, whole) < 1e-6);
}

static void test_turn(void)
{
    AlphavilleTurn q = alphaville_turn_of_angles(-300, 1700, 950), r;
    double pitch, yaw, roll, m[3][3];
    int wide[9], back[9], k;

    turn_run(1, 1);
    turn_run(1, 2);
    turn_run(5, 24);
    turn_run(1, 16);
    turn_run(3, 5);

    /* the angles come back, and the matrix is the game's: yaw about y,
       then pitch about x, then roll about z (mat_from_angles) */
    alphaville_turn_angles(q, &pitch, &yaw, &roll);
    CHECK(fabs(pitch + 300) < 1e-6 && fabs(yaw - 1700) < 1e-6 && fabs(roll - 950) < 1e-6);
    alphaville_turn_to(alphaville_turn_of_angles(0, 1024, 0), m);
    CHECK(fabs(m[0][2] - 1) < 1e-9 && fabs(m[2][0] + 1) < 1e-9 && fabs(m[1][1] - 1) < 1e-9);
    alphaville_turn_to(alphaville_turn_of_angles(1024, 0, 0), m);
    CHECK(fabs(m[1][2] + 1) < 1e-9 && fabs(m[2][1] - 1) < 1e-9);
    alphaville_turn_to(alphaville_turn_of_angles(0, 0, 1024), m);
    CHECK(fabs(m[0][1] + 1) < 1e-9 && fabs(m[1][0] - 1) < 1e-9);

    /* through the game's whole units and back: within their rounding */
    alphaville_turn_to_ints(q, wide, 0x4000);
    r = alphaville_turn_from_ints(wide, 0x4000);
    CHECK(turn_apart(q, r) < 0.1);
    alphaville_turn_to_ints(r, back, 0x4000);
    for (k = 0; k < 9; k++)
        CHECK(abs(back[k] - wide[k]) <= 1);

    /* the short way: a turn of nearly a whole turn is the small one back */
    CHECK(fabs(alphaville_turn_angle(alphaville_turn_of_angles(0, 4000, 0)) - 96) < 1e-6);
    alphaville_turn_angles(alphaville_turn_part(alphaville_turn_of_angles(0, 4000, 0), 0.5), &pitch, &yaw, &roll);
    CHECK(fabs(yaw + 48) < 1e-6);
    /* no turn has no axis: its parts are none */
    CHECK(alphaville_turn_angle(alphaville_turn_part(alphaville_turn_none(), 0.3)) == 0);
    /* straight up: the yaw holds the turn about the vertical */
    alphaville_turn_angles(alphaville_turn_of_angles(-1024, 500, 0), &pitch, &yaw, &roll);
    CHECK(fabs(pitch + 1024) < 1e-3 && fabs(yaw - 500) < 1e-3 && roll == 0);

    /* an ease's parts keep what the whole step keeps */
    CHECK(fabs(alphaville_fine_eased(2.0 / 3, 0.5) * alphaville_fine_eased(2.0 / 3, 0.5) - 2.0 / 3) < 1e-12);
}

/* SetDrawEnv's packet as the console's libgpu builds it (Bellissima's
   libgpu.c, and a GPU dump of the console's flight): the clip area, the
   offset, the drawing mode, the texture window, the mask, and with isbg a
   TILE of the background colour over the clip area, relative to the
   offset. The flight's lower buffer with mission 16's colour. */
static void test_draw_env(void)
{
    DRAWENV env;
    DR_ENV packet;

    SetDefDrawEnv(&env, 0, 240, 320, 240);
    env.isbg = 1;
    env.r0 = 0x16;
    env.g0 = 0x27;
    env.b0 = 0x28;
    SetDrawEnv(&packet, &env);
    CHECK(getlen(&packet) == 9);
    CHECK(packet.code[0] == 0xE303C000u);  /* clip from 0,240 */
    CHECK(packet.code[1] == 0xE4077D3Fu);  /* clip to 319,479 */
    CHECK(packet.code[2] == 0xE5078000u);  /* offset 0,240 */
    CHECK((packet.code[3] >> 24) == 0xE1 && (packet.code[3] & 0x1FF) == 10);
    CHECK(packet.code[4] == 0xE2000000u);  /* no texture window */
    CHECK(packet.code[5] == 0xE6000000u);  /* mask: neither set nor checked */
    CHECK(packet.code[6] == 0x60282716u);  /* TILE #162728 */
    CHECK(packet.code[7] == 0);             /* at 0,0 from the offset */
    CHECK(packet.code[8] == (320u | (240u << 16)));

    env.isbg = 0;
    SetDrawEnv(&packet, &env);
    CHECK(getlen(&packet) == 6);
    CHECK(packet.code[5] == 0xE6000000u);
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: alphaville_unit WORK\n");
        return 2;
    }
#ifdef _WIN32
    _putenv_s("ALPHAVILLE_PREFS", argv[1]);
#else
    setenv("ALPHAVILLE_PREFS", argv[1], 1);
#endif

    test_prefs(argv[1]);
    test_card();
    test_memory();
    test_controls(argv[1]);
    test_clock();
    test_clock_frames();
    test_timed();
    test_fine();
    test_turn();
    test_draw_env();

    if (failed)
        printf("%d check(s) failed\n", failed);
    else
        printf("all checks passed\n");
    return failed ? 1 : 0;
}
