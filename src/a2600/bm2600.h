/*
 * bm2600.h - shared state, configuration, and platform API for BM2600.
 *
 * BM2600 - A bare metal Atari 2600 emulator for Raspberry Pi 4 and 5
 * Powered by Stella (GPL-2.0)
 */

#ifndef BM2600_H_
#define BM2600_H_

#include <stdint.h>

/* Framebuffer matches V3D CRT shader limit (320x292); TIA 160px width is
 * horizontally doubled to 320px for crisp scanlines and OSD rendering. */
#define BM2600_FB_WIDTH  320
#define BM2600_FB_HEIGHT 292

#define BM2600_PAL_STANDARD 0
#define BM2600_PAL_Z26      1

struct bm2600_config {
	int palette;          /* 0 = Standard, 1 = Z26 */
	int tv_color;         /* 1 = Color, 0 = B&W */
	int left_diff_b;      /* 1 = B (Beginner), 0 = A (Advanced) */
	int right_diff_b;     /* 1 = B (Beginner), 0 = A (Advanced) */
	int swap_ports;       /* 0 = Normal, 1 = Swap P1/P2 */
	int state_slot;       /* 0..9 */
};

extern struct bm2600_config bm26_cfg;

/* Cartridge and save-state management (implemented in platform.cpp). */
int bm2600_load_cart(const char *path);
void bm2600_reset_cart(void);
void bm2600_pulse_console_reset(void);
void bm2600_pulse_console_select(void);
int bm2600_save_state(int slot);
int bm2600_load_state(int slot);
int bm2600_save_config(void);
void bm2600_apply_palette(void);
void bm2600_apply_osd_palette(void);
void bm2600_show_toast(const char *message);

/* Status getters for OSD. */
int bm2600_is_cart_loaded(void);
const char *bm2600_cart_name(void);
const char *bm2600_cart_info(void);
double bm2600_target_fps(void);
double bm2600_display_hz(void);
int bm2600_vsync_locked(void);

/* Entry point called by CKernel on core 1. */
#ifdef __cplusplus
extern "C" {
#endif
void bm2600_main(void);
#ifdef __cplusplus
}
#endif

#endif /* BM2600_H_ */
