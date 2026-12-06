/* What the game still lacks to link, each with what it stands for. All of it
   is in the game program (dat00), all of it data, and each is an object of
   its own here where on the console it is part of another: the game reads
   and writes it, but not where the code that reaches the other object by
   its own name does. Each goes when Bellissima turns the name into C that
   says what it is (docs/architecture.md, "Hand-written assembly", on link
   tricks); until then the parts of the game that use them are wrong.

   Count: grep -c '^STUB' src/game/stubs.c */

/* STUB(name, bytes): an object of the given size, 8-aligned, zeroed. */
#define STUB(name, bytes) long long name[((bytes) + 7) / 8]

/* Names commons.c gives to an offset into a common (ALIAS_AT); the size is
   what is left of the common from there. */
STUB(msel_choice_missions_1, 0x20);  /* msel_choice_missions + 1 */
STUB(debrief_ace_ac, 8 - 4);         /* debrief_bonus_ac + 4 */
STUB(cam_obj_pos_y, 0xF0 - 4);       /* cam_obj + 4 */
STUB(cam_obj_pos_z, 0xF0 - 8);       /* cam_obj + 8 */
STUB(cam_obj_rot, 0xF0 - 0x10);      /* cam_obj + 0x10 */
STUB(cam_obj_rot_yaw, 0xF0 - 0x14);  /* cam_obj + 0x14 */
STUB(cam_obj_vel_x, 0xF0 - 0x34);    /* cam_obj + 0x34 */
STUB(cam_obj_path_pitch, 0xF0 - 0x44); /* cam_obj + 0x44 */
STUB(snd_common_mvol, 0x28 - 4);     /* snd_common_attr + 4 */
STUB(pad_cfg_analog_calib, 0x18 - 4); /* pad_cfg_analog_axes + 4 */
STUB(menu_cam_eye_from, 0x50 - 8);   /* menu_cam + 8 */
STUB(menu_cam_at_from, 0x50 - 0x2C); /* menu_cam + 0x2C */
STUB(menu_cam_at_to, 0x50 - 0x3C);   /* menu_cam + 0x3C */
STUB(pad_cfg_joystick_axis2, 0x18 - 2); /* pad_cfg_joystick_axes + 2 */
STUB(pad_cfg_joystick_calib, 0x18 - 4); /* pad_cfg_joystick_axes + 4 */
STUB(loadscr_disp0_screen_x, 0x450 - 100); /* loadscr_bufs + 100 */
STUB(loadscr_disp0_screen_y, 0x450 - 102); /* loadscr_bufs + 102 */
STUB(loadscr_disp1_screen_x, 0x450 - 652); /* loadscr_bufs + 652 */
STUB(loadscr_disp1_screen_y, 0x450 - 654); /* loadscr_bufs + 654 */
STUB(hud_alert_counts_7, 0x50 - 0x1C); /* hud_alert_counts + 0x1C */
STUB(pad_cfg_negcon_calib, 0x18 - 4); /* pad_cfg_negcon_axes + 4 */
STUB(debrief_terms, 0x38 - 28);      /* debrief_row_credit + 28 */
STUB(hud_msg_queue_at, 0x30 - 4);    /* hud_msg_queue_id + 4 */
STUB(snd_voices_timer, 0x60 - 2);    /* snd_voices + 2 */
STUB(snd_voices_busy, 0x60 - 3);     /* snd_voices + 3 */
STUB(rec_log_values_13, 0x30);       /* rec_log_values + 0x34, past its end */

/* Names a unit gives an object of another, or of itself, as an assembler
   name (`__asm__("name")`, `.set`): prelude.h leaves the C name. */
STUB(cam_obj_w, 0xF0);               /* cam_obj (dat00/variables.h) */
STUB(D_800B97EA, 0x58 - 2);          /* keycfg_btn_screen + 2 (keycfg.c) */
STUB(keycfg_axes_saved_at, 4);       /* keycfg_axes_saved (keycfg.c) */
STUB(bd208, 8);                      /* cam_view_at (70DCC.c) */
STUB(bd1f8, 8);                      /* cam_view_eye (70DCC.c) */
STUB(bd20c, 4);                      /* cam_view_at_y (70DCC.c) */
STUB(w1f8, 4);                       /* cam_view_eye (70DCC.c) */
STUB(w20c, 4);                       /* cam_view_at_y (70DCC.c) */
STUB(w200, 8);                       /* cam_view_eye_z (70DCC.c) */

/* Names for addresses the game reaches elsewhere through SCRATCHPAD,
   FIXED_RAM or another object. */
STUB(D_1F800080, 0x400 - 0x80);      /* the scratchpad + 0x80: SCRATCHPAD(0x80) */
STUB(D_80010060, 0x100);             /* the game's state + 0x60: FIXED_RAM(0x80010000) */
STUB(D_800A9524, 0xC00 * 4);         /* mat_sin_tbl - 0x2000, read from index 0x800 */
