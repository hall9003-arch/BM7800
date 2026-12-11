/*
 * bm7800.h - internal interface of the BM7800 Atari 7800 port layer.
 *
 * BM7800 - A bare metal Atari 7800 emulator for Raspberry Pi 4 and 5
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef BM7800_PORT_H_
#define BM7800_PORT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BM7800_FB_WIDTH   320
#define BM7800_FB_HEIGHT  292

/* View framing mode */
#define BM7800_BORDER_NORMAL 0 /* 320x223 NTSC / 320x272 PAL visible area */
#define BM7800_BORDER_FULL   1 /* 320x243 NTSC / 320x291 PAL full MARIA area */

struct bm7800_config {
	int region;          /* REGION_AUTO, REGION_NTSC, REGION_PAL */
	int palette;         /* REGION_PALETTE_PROSYSTEM, REGION_PALETTE_WARM_CRT */
	int border;          /* BM7800_BORDER_NORMAL, BM7800_BORDER_FULL */
	int low_pass;        /* 0 = off, 1 = on */
	int low_pass_pct;    /* 10..90 (default 60) */
	int dual_stick;      /* 0 = off, 1 = P1 right stick controls P2 directions */
	int swap_buttons;    /* 0 = normal, 1 = swap Fire 1 / Fire 2 on gamepads */
	int swap_ports;      /* 0 = normal, 1 = swap P1 / P2 controllers */
	int use_bios;        /* 0 = off, 1 = load optional 7800 BIOS from /bios/ */
	int left_diff;       /* 1 = B (Beginner, default), 0 = A (Advanced) */
	int right_diff;      /* 0 = A (Advanced, default), 1 = B (Beginner) */
	int state_slot;      /* 0..9 */
};

extern struct bm7800_config bm_cfg;

/* Emulator entry point called by CKernel on core 1. */
void bm7800_main(void);

/* Platform actions callable from OSD / input hotkeys. */
int bm7800_load_cart(const char *path);
void bm7800_reset_cart(void);
void bm7800_pulse_console(int index); /* 12=Reset, 13=Select, 14=Pause */
int bm7800_save_state(int slot);
int bm7800_load_state(int slot);
void bm7800_apply_video(void);
void bm7800_apply_palette(void);
int bm7800_save_config(void);
void bm7800_show_toast(const char *message);

/* Status queries for the OSD. */
int bm7800_is_cart_loaded(void);
const char *bm7800_cart_name(void);
const char *bm7800_cart_info(void);
double bm7800_target_fps(void);
double bm7800_display_hz(void);
int bm7800_vsync_locked(void);

#ifdef __cplusplus
}
#endif

#endif /* BM7800_PORT_H_ */
