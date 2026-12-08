/* The port's own code, without the game or a disc (tests/CMakeLists.txt):
   the player's folder, the memory card's files, the console's addresses and
   controls.cfg.

       alphaville_unit WORK

   WORK is an empty folder for the settings (ctest empties it first). Prints
   each check that fails; exits 1 if any did. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The parser is static: the test reads input.c's own variables. */
#include "../src/input.c"

#include "card.h"
#include "memory.h"
#include "prefs.h"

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

    if (failed)
        printf("%d check(s) failed\n", failed);
    else
        printf("all checks passed\n");
    return failed ? 1 : 0;
}
