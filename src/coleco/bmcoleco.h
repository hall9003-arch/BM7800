/*
 * bmcoleco.h - internal interface of the BMColeco ColecoVision port layer.
 *
 * BMColeco - A bare metal ColecoVision emulator for Raspberry Pi 4 and 5
 * Powered by Gearcoleco (Copyright (C) 2021 Ignacio Sanchez)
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

#ifndef BMCOLECO_PORT_H_
#define BMCOLECO_PORT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BMCOLECO_FB_WIDTH   320
#define BMCOLECO_FB_HEIGHT  288

/* Region override */
#define BMCOLECO_REGION_AUTO 0
#define BMCOLECO_REGION_NTSC 1
#define BMCOLECO_REGION_PAL  2

/* Overscan / border framing */
#define BMCOLECO_OVERSCAN_NONE 0  /* 256x192 active area */
#define BMCOLECO_OVERSCAN_284  1  /* 284x240 NTSC / 284x288 PAL */
#define BMCOLECO_OVERSCAN_320  2  /* 320x240 NTSC / 320x288 PAL */

/* Palette preset */
#define BMCOLECO_PAL_COLECO   0
#define BMCOLECO_PAL_TMS9918  1

struct bmcoleco_config {
	int region;          /* 0=Auto, 1=NTSC, 2=PAL */
	int palette;         /* 0=ColecoVision, 1=TMS9918A */
	int overscan;        /* 0=None, 1=Normal (284), 2=Full (320) */
	int no_sprite_limit; /* 0=Hardware 4/line, 1=Unlimited */
	int swap_buttons;    /* 0=Normal, 1=Swap Left/Right Fire */
	int swap_ports;      /* 0=Normal, 1=Swap P1/P2 */
	int state_slot;      /* 0..9 */
};

extern struct bmcoleco_config bmc_cfg;

/* Emulator entry point called by CKernel on core 1. */
void bmcoleco_main(void);

/* Platform actions callable from OSD / input hotkeys. */
int bmcoleco_load_cart(const char *path);
void bmcoleco_reset_cart(void);
int bmcoleco_save_state(int slot);
int bmcoleco_load_state(int slot);
void bmcoleco_pulse_keypad(int gc_key); /* GC_Keys enum value, pulsed for ~10 frames */
void bmcoleco_apply_video(void);
void bmcoleco_apply_palette(void);
int bmcoleco_save_config(void);
void bmcoleco_show_toast(const char *message);

/* Status queries for the OSD. */
int bmcoleco_is_bios_loaded(void);
int bmcoleco_is_cart_loaded(void);
const char *bmcoleco_cart_name(void);
const char *bmcoleco_cart_info(void);
double bmcoleco_target_fps(void);
double bmcoleco_display_hz(void);
int bmcoleco_vsync_locked(void);

#ifdef __cplusplus
}
#endif

#endif /* BMCOLECO_PORT_H_ */
