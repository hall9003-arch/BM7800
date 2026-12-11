/*
 * platform.c - BM7800 Atari 7800 platform layer and main loop.
 *
 * BM7800 - A bare metal Atari 7800 emulator for Raspberry Pi 4 and 5
 * Based on BMA800XL's platform timing & VSync architecture
 * (Copyright (C) 2026 aminch <https://github.com/aminch>)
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

#include "bm7800.h"
#include "input.h"
#include "osd.h"
#include "../host.h"

#include "Bios.h"
#include "BupChip.h"
#include "Cartridge.h"
#include "Database.h"
#include "Maria.h"
#include "Memory.h"
#include "Palette.h"
#include "Pokey.h"
#include "ProSystem.h"
#include "Region.h"
#include "Tia.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

struct bm7800_config bm_cfg = {
	REGION_AUTO,              /* region */
	REGION_PALETTE_PROSYSTEM, /* palette */
	BM7800_BORDER_NORMAL,     /* border */
	0,                        /* low_pass */
	60,                       /* low_pass_pct */
	0,                        /* dual_stick */
	0,                        /* swap_buttons */
	0,                        /* swap_ports */
	0,                        /* use_bios */
	1,                        /* left_diff: B (Beginner) */
	0,                        /* right_diff: A (Advanced) */
	0                         /* state_slot */
};

/* ---- Framebuffer & timing state ----------------------------------------- */

static uint8_t *fb_pixels = NULL;
static int fb_pitch = 0;
static int view_x = 0, view_y = 0, view_w = 320, view_h = 223;

static double refresh_rate = 60.0;
static int vsync_lock = 0;
static int vsync_pal = -1;
static int refresh_refined = 0;
static double vbl_window_start = 0.0;
static double vbl_last = 0.0;
static long vbl_count = 0;

/* ---- Audio state -------------------------------------------------------- */

#define AUDIO_MAX_OUT_FRAMES 2048
static unsigned sound_hw_rate = 0;
static unsigned sound_target_latency = 0;
static int16_t audio_src_stereo[TIA_BUFFER_SIZE * 2];
static int16_t audio_out_stereo[AUDIO_MAX_OUT_FRAMES * 2];
static const int16_t audio_silence[1024 * 2];
static int32_t lpf_prev = 0;
static int32_t dc_prev_in = 0;
static int32_t dc_prev_out = 0;
static double resample_frac = 0.0;

/* ---- Cartridge & toast state -------------------------------------------- */

static int cart_loaded = 0;
static char cart_display_name[64] = "(None)";
static char cart_info_str[64] = "";
static char cart_state_base[64] = "cart";

static char toast_msg[64] = "";
static double toast_until = 0.0;

/* Console switch pulse (for OSD actions: Reset/Select/Pause) */
static int pulse_index = -1;
static int pulse_frames = 0;

/* Power/reboot request from core 0 (e.g. Pi 5 physical power button in src/pi45/board.cpp). */
static volatile int request_power = -1; /* 0 = reboot, 1 = power off */

void bma_request_power(int power_off)
{
	request_power = power_off ? 1 : 0;
}

static void handle_power_request(void)
{
	if (request_power >= 0) {
		int power_off = request_power;
		request_power = -1;
		bm7800_save_config();
		if (power_off)
			host_power_off();
		else
			host_reboot();
	}
}

/* ---- Helpers ------------------------------------------------------------ */

static int opt_bool(const char *name, int def)
{
	const char *v = host_option(name, def ? "1" : "0");
	return strcmp(v, "1") == 0 || strcmp(v, "on") == 0 ||
	       strcmp(v, "true") == 0 || strcmp(v, "yes") == 0;
}

static void load_config_from_options(void)
{
	const char *reg = host_option("region", "auto");
	const char *pal = host_option("palette", "prosystem");
	const char *brd = host_option("border", "normal");

	if (strcasecmp(reg, "ntsc") == 0) bm_cfg.region = REGION_NTSC;
	else if (strcasecmp(reg, "pal") == 0) bm_cfg.region = REGION_PAL;
	else bm_cfg.region = REGION_AUTO;

	bm_cfg.palette = (strcasecmp(pal, "warm") == 0) ? REGION_PALETTE_WARM_CRT : REGION_PALETTE_PROSYSTEM;
	bm_cfg.border = (strcasecmp(brd, "full") == 0) ? BM7800_BORDER_FULL : BM7800_BORDER_NORMAL;
	bm_cfg.low_pass = opt_bool("low_pass", 0);
	bm_cfg.low_pass_pct = host_option_int("low_pass_pct", 60);
	if (bm_cfg.low_pass_pct < 10) bm_cfg.low_pass_pct = 10;
	if (bm_cfg.low_pass_pct > 90) bm_cfg.low_pass_pct = 90;
	bm_cfg.dual_stick = opt_bool("dual_stick", 0);
	bm_cfg.swap_buttons = opt_bool("swap_buttons", 0);
	bm_cfg.swap_ports = opt_bool("swap_ports", 0);
	bm_cfg.use_bios = opt_bool("use_bios", 0);
	bm_cfg.left_diff = host_option_int("left_diff", 1) ? 1 : 0;
	bm_cfg.right_diff = host_option_int("right_diff", 0) ? 1 : 0;

	region_SetType((uint8_t)bm_cfg.region);
	region_SetPalettePreset(bm_cfg.palette);
}

int bm7800_save_config(void)
{
	static const char *const reg_names[3] = {"ntsc", "pal", "auto"};
	host_option_set("region", reg_names[bm_cfg.region % 3]);
	host_option_set("palette", bm_cfg.palette ? "warm" : "prosystem");
	host_option_set("border", bm_cfg.border ? "full" : "normal");
	host_option_set("low_pass", bm_cfg.low_pass ? "1" : "0");
	host_option_set("dual_stick", bm_cfg.dual_stick ? "1" : "0");
	host_option_set("swap_buttons", bm_cfg.swap_buttons ? "1" : "0");
	host_option_set("swap_ports", bm_cfg.swap_ports ? "1" : "0");
	host_option_set("use_bios", bm_cfg.use_bios ? "1" : "0");
	host_option_set("left_diff", bm_cfg.left_diff ? "1" : "0");
	host_option_set("right_diff", bm_cfg.right_diff ? "1" : "0");
	return host_options_save();
}

void bm7800_show_toast(const char *message)
{
	if (!message)
		return;
	snprintf(toast_msg, sizeof(toast_msg), "%s", message);
	toast_until = host_time() + 2.0;
}

/* ---- Video & VSync ------------------------------------------------------ */

void bm7800_apply_palette(void)
{
	int i;
	for (i = 0; i < 256; i++) {
		uint32_t r = palette_data[i * 3 + 0];
		uint32_t g = palette_data[i * 3 + 1];
		uint32_t b = palette_data[i * 3 + 2];
		host_video_set_palette(i, (r << 16) | (g << 8) | b);
	}
	host_video_update_palette();
}

static void measure_refresh_rate(void)
{
	enum { SKIP = 3, COUNT = 12 };
	double start = 0.0;
	int i;
	char msg[64];

	for (i = 0; i < SKIP + COUNT; i++) {
		host_video_present(1);
		if (i == SKIP - 1)
			start = host_time();
	}
	refresh_rate = COUNT / (host_time() - start);
	if (refresh_rate < 20.0 || refresh_rate > 240.0)
		refresh_rate = 60.0;
	snprintf(msg, sizeof(msg), "Display refresh rate: %.3f Hz", refresh_rate);
	host_log(msg);
}

static void reset_refresh_tracking(void)
{
	refresh_refined = 0;
	vbl_count = 0;
}

static void track_refresh_rate(void)
{
	double t = host_time();
	double period = 1.0 / refresh_rate;

	if (vbl_count == 0 || t - vbl_last > 1.5 * period || t - vbl_last < 0.5 * period) {
		vbl_window_start = t;
		vbl_count = 0;
	}
	vbl_last = t;
	vbl_count++;

	if (!refresh_refined && vbl_count >= 200) {
		double measured = (vbl_count - 1) / (vbl_last - vbl_window_start);
		if (measured > 20.0 && measured < 240.0) {
			char msg[64];
			refresh_rate = measured;
			refresh_refined = 1;
			snprintf(msg, sizeof(msg), "Refined display refresh rate: %.4f Hz", refresh_rate);
			host_log(msg);
		}
	}
}

static void update_sync_mode(void)
{
	const char *mode = host_option("vsync", "auto");
	double fps = region_ExactFps();
	double ratio = refresh_rate / fps;
	char msg[96];

	if (strcmp(mode, "off") == 0 || strcmp(mode, "0") == 0)
		vsync_lock = 0;
	else if (strcmp(mode, "on") == 0 || strcmp(mode, "1") == 0)
		vsync_lock = 1;
	else
		vsync_lock = (ratio > 0.98 && ratio < 1.02);

	vsync_pal = region_IsPAL() ? 1 : 0;

	snprintf(msg, sizeof(msg), "BM7800: display %.2f Hz, 7800 %.2f Hz (%s), %s",
	         refresh_rate, fps, vsync_pal ? "PAL" : "NTSC",
	         vsync_lock ? "VSync locked" : "timer paced");
	host_log(msg);
}

void bm7800_apply_video(void)
{
	double fps = region_ExactFps();
	double aspect;

	if (bm_cfg.border == BM7800_BORDER_FULL) {
		view_x = 0;
		view_y = 0;
		view_w = (int)Rect_GetLength(&maria_displayArea);
		view_h = (int)Rect_GetHeight(&maria_displayArea);
	} else {
		view_x = 0;
		view_y = (int)(maria_visibleArea.top - maria_displayArea.top);
		view_w = (int)Rect_GetLength(&maria_visibleArea);
		view_h = (int)Rect_GetHeight(&maria_visibleArea);
	}

	if (view_w > BM7800_FB_WIDTH) view_w = BM7800_FB_WIDTH;
	if (view_y + view_h > BM7800_FB_HEIGHT) view_h = BM7800_FB_HEIGHT - view_y;

	aspect = (4.0 / 3.0) * host_option_double("aspect", 1.0);
	host_video_set_view(view_x, view_y, view_w, view_h, aspect);

	if (host_display_match_rate(fps)) {
		measure_refresh_rate();
		reset_refresh_tracking();
	}
	update_sync_mode();
}

/* ---- Audio mixing & resampling ------------------------------------------ */

static void audio_init(void)
{
	unsigned buffer_ms = (unsigned)host_option_int("audio_buffer_ms", 40);
	unsigned min_ms = host_sound_min_buffer_ms();
	unsigned latency_44k;

	if (buffer_ms < 16)
		buffer_ms = 16;
	if (buffer_ms < min_ms)
		buffer_ms = min_ms;

	latency_44k = 44100 * buffer_ms / 1000;
	sound_hw_rate = host_sound_open(44100, 2, latency_44k);
	if (sound_hw_rate > 0)
		sound_target_latency = sound_hw_rate * buffer_ms / 1000;
	lpf_prev = 0;
	dc_prev_in = 0;
	dc_prev_out = 0;
	resample_frac = 0.0;
}

static void audio_feed_silence(void)
{
	unsigned frames;
	if (sound_hw_rate == 0)
		return;
	frames = host_sound_free_frames();
	if (frames > 1024)
		frames = 1024;
	if (frames > 0)
		host_sound_write(audio_silence, frames);
}

static void mix_bupchip(int16_t *target_stereo, unsigned length)
{
	unsigned i;
	uint32_t bup_samples = CORETONE_BUFFER_SAMPLES * 4;
	for (i = 0; i < length; i++) {
		double pos = (double)i * (double)bup_samples / (double)length;
		uint32_t lo = (uint32_t)pos;
		uint32_t hi = lo + 1;
		double t = pos - (double)lo;
		int ch;
		if (lo >= bup_samples) lo = bup_samples - 1;
		if (hi >= bup_samples) hi = bup_samples - 1;
		for (ch = 0; ch < 2; ch++) {
			int32_t a = bupchip_buffer[lo * 2 + ch];
			int32_t b = bupchip_buffer[hi * 2 + ch];
			int32_t s = (int32_t)(a + (b - a) * t) + target_stereo[i * 2 + ch];
			if (s > 32767) s = 32767;
			if (s < -32768) s = -32768;
			target_stereo[i * 2 + ch] = (int16_t)s;
		}
	}
}

static void audio_output_frame(void)
{
	unsigned i, src_len = tia_size;
	unsigned out_frames, avail;
	double effective_fps, exact_out;
	int32_t lp_a = (bm_cfg.low_pass_pct * 0x10000) / 100;
	int32_t lp_b = 0x10000 - lp_a;

	if (sound_hw_rate == 0 || src_len == 0 || src_len > TIA_BUFFER_SIZE)
		return;

	/* 1. Mix TIA (0..120) + optional POKEY (8..248) into signed 16-bit stereo
	 *    with a DC-blocking high-pass filter so unipolar hardware waveforms
	 *    stay centered at 0 without clipping or menu-pause pops. */
	for (i = 0; i < src_len; i++) {
		int32_t u8 = tia_buffer[i];
		int32_t x, s16;
		if (cartridge_pokey_address)
			u8 = (u8 + pokey_buffer[i]) >> 1;
		x = u8 * 128; /* 0..31744, never overflows int16_t */
		s16 = x - dc_prev_in + ((dc_prev_out * 254) >> 8);
		dc_prev_in = x;
		dc_prev_out = s16;
		if (s16 > 32767) s16 = 32767;
		if (s16 < -32768) s16 = -32768;
		if (bm_cfg.low_pass) {
			lpf_prev = (lpf_prev * lp_a + s16 * lp_b) >> 16;
			s16 = lpf_prev;
		}
		audio_src_stereo[i * 2 + 0] = (int16_t)s16;
		audio_src_stereo[i * 2 + 1] = (int16_t)s16;
	}

	/* 2. Mix optional BupChip (Rikki & Vikki). */
	if (cartridge_bupchip)
		mix_bupchip(audio_src_stereo, src_len);

	/* 3. Compute output frame count locked to display/emulator rate with
	 *    gentle buffer-level nudge so DMA neither underruns nor drifts. */
	effective_fps = vsync_lock ? refresh_rate : region_ExactFps();
	exact_out = (double)sound_hw_rate / effective_fps;

	host_yield();
	avail = host_sound_free_frames();
	if (sound_target_latency > 0) {
		int32_t queued = (int32_t)sound_target_latency - (int32_t)avail;
		int32_t target = (int32_t)(sound_target_latency / 2);
		int32_t err = target - queued;
		double adj = (double)err * 0.015;
		if (adj > 3.0) adj = 3.0;
		if (adj < -3.0) adj = -3.0;
		exact_out += adj;
	}

	exact_out += resample_frac;
	out_frames = (unsigned)exact_out;
	resample_frac = exact_out - (double)out_frames;

	if (out_frames > AUDIO_MAX_OUT_FRAMES)
		out_frames = AUDIO_MAX_OUT_FRAMES;
	if (out_frames > avail && avail > 0)
		out_frames = avail;
	if (out_frames == 0)
		return;

	/* 4. Linear resample src_len -> out_frames. */
	for (i = 0; i < out_frames; i++) {
		double pos = (double)i * (double)(src_len - 1) / (double)(out_frames > 1 ? out_frames - 1 : 1);
		unsigned lo = (unsigned)pos;
		unsigned hi = lo + 1 < src_len ? lo + 1 : lo;
		double t = pos - (double)lo;
		int32_t l = (int32_t)(audio_src_stereo[lo * 2 + 0] +
		            (audio_src_stereo[hi * 2 + 0] - audio_src_stereo[lo * 2 + 0]) * t);
		int32_t r = (int32_t)(audio_src_stereo[lo * 2 + 1] +
		            (audio_src_stereo[hi * 2 + 1] - audio_src_stereo[lo * 2 + 1]) * t);
		audio_out_stereo[i * 2 + 0] = (int16_t)l;
		audio_out_stereo[i * 2 + 1] = (int16_t)r;
	}

	host_sound_write(audio_out_stereo, out_frames);
}

/* ---- Cartridge, BIOS, and Save States ----------------------------------- */

static void build_cart_metadata(const char *path)
{
	const char *base = strrchr(path, '/');
	const char *dot;
	size_t len, i;
	const char *type_str = "Normal";
	char extra[32] = "";

	base = base ? base + 1 : path;
	dot = strrchr(base, '.');
	len = dot ? (size_t)(dot - base) : strlen(base);
	if (len >= sizeof(cart_state_base))
		len = sizeof(cart_state_base) - 1;
	for (i = 0; i < len; i++) {
		char c = base[i];
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
		    (c >= '0' && c <= '9') || c == '-' || c == '_')
			cart_state_base[i] = c;
		else
			cart_state_base[i] = '_';
	}
	cart_state_base[len] = '\0';

	if (cartridge_title[0] != '\0')
		snprintf(cart_display_name, sizeof(cart_display_name), "%s", cartridge_title);
	else
		snprintf(cart_display_name, sizeof(cart_display_name), "%.*s", (int)len, base);

	switch (cartridge_type) {
	case CARTRIDGE_TYPE_SUPERCART:       type_str = "SuperCart"; break;
	case CARTRIDGE_TYPE_SUPERCART_LARGE: type_str = "Super144K"; break;
	case CARTRIDGE_TYPE_SUPERCART_RAM:   type_str = "SuperRAM"; break;
	case CARTRIDGE_TYPE_SUPERCART_ROM:   type_str = "SuperROM"; break;
	case CARTRIDGE_TYPE_ABSOLUTE:        type_str = "Absolute"; break;
	case CARTRIDGE_TYPE_ACTIVISION:      type_str = "Activision"; break;
	case CARTRIDGE_TYPE_SOUPER:          type_str = "SOUPER"; break;
	default:                             type_str = "Standard"; break;
	}
	if (cartridge_bankset) strncat(extra, "+BS", sizeof(extra) - strlen(extra) - 1);
	if (cartridge_xm) strncat(extra, "+XM", sizeof(extra) - strlen(extra) - 1);
	if (cartridge_pokey_address) {
		char pbuf[16];
		snprintf(pbuf, sizeof(pbuf), " PKY$%X", cartridge_pokey_address);
		strncat(extra, pbuf, sizeof(extra) - strlen(extra) - 1);
	}

	snprintf(cart_info_str, sizeof(cart_info_str), "%s%s (%s)",
	         type_str, extra, region_IsPAL() ? "PAL" : "NTSC");
}

static void load_optional_bios(void)
{
	static const char *const ntsc_bios[] = {
		"/atari7800/bios/7800 BIOS (U).rom", "/atari7800/bios/7800_u.rom", "/atari7800/bios/7800.rom",
		"/bios/7800 BIOS (U).rom", "/bios/7800_u.rom", "/bios/7800.rom"
	};
	static const char *const pal_bios[] = {
		"/atari7800/bios/7800 BIOS (E).rom", "/atari7800/bios/7800_e.rom", "/atari7800/bios/7800.rom",
		"/bios/7800 BIOS (E).rom", "/bios/7800_e.rom", "/bios/7800.rom"
	};
	const char *const *list = region_IsPAL() ? pal_bios : ntsc_bios;
	size_t count = sizeof(ntsc_bios) / sizeof(ntsc_bios[0]);
	size_t i;

	bios_enabled = false;
	bios_Release();
	if (!bm_cfg.use_bios)
		return;

	for (i = 0; i < count; i++) {
		if (bios_Load(list[i])) {
			char msg[96];
			bios_enabled = true;
			snprintf(msg, sizeof(msg), "Loaded 7800 BIOS: %s", list[i]);
			host_log(msg);
			return;
		}
	}
}

int bm7800_load_cart(const char *path)
{
	FILE *fp;
	long fsize;
	uint8_t *buf;
	int ok = 0;
	char msg[128];

	if (!path || !*path)
		return 0;

	fp = fopen(path, "rb");
	if (!fp) {
		snprintf(msg, sizeof(msg), "Cannot open cartridge: %s", path);
		host_log(msg);
		return 0;
	}
	if (fseek(fp, 0, SEEK_END) != 0) {
		fclose(fp);
		return 0;
	}
	fsize = ftell(fp);
	if (fsize <= 128 || fsize > 4 * 1024 * 1024) {
		fclose(fp);
		return 0;
	}
	rewind(fp);

	buf = (uint8_t *)malloc((size_t)fsize);
	if (!buf) {
		fclose(fp);
		return 0;
	}
	if (fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize) {
		free(buf);
		fclose(fp);
		return 0;
	}
	fclose(fp);

	if (cart_loaded) {
		prosystem_Close(false);
		bios_Release();
		cart_loaded = 0;
	}

	if (fsize >= 10 && memcmp(buf, "ProSystem", 9) == 0) {
		char wdir[256];
		const char *slash = strrchr(path, '/');
		if (slash) {
			size_t dlen = (size_t)(slash - path);
			if (dlen >= sizeof(wdir)) dlen = sizeof(wdir) - 1;
			memcpy(wdir, path, dlen);
			wdir[dlen] = '\0';
		} else {
			strcpy(wdir, "/");
		}
		ok = cartridge_LoadFromCDF((const char *)buf, (size_t)fsize, wdir);
	} else {
		ok = cartridge_Load(false, buf, (uint32_t)fsize);
	}
	free(buf);

	if (!ok) {
		host_log("Invalid Atari 7800 cartridge image");
		return 0;
	}

	database_Load(cartridge_digest);
	region_SetType((uint8_t)bm_cfg.region);
	region_SetPalettePreset(bm_cfg.palette);
	load_optional_bios();
	prosystem_Reset();

	cart_loaded = 1;
	build_cart_metadata(path);
	bm7800_apply_palette();
	bm7800_apply_video();

	snprintf(msg, sizeof(msg), "Loaded %s [%s]", cart_display_name, cart_info_str);
	host_log(msg);
	bm7800_show_toast(cart_display_name);
	return 1;
}

void bm7800_reset_cart(void)
{
	if (!cart_loaded)
		return;
	prosystem_Reset();
	bm7800_apply_palette();
}

void bm7800_pulse_console(int index)
{
	if (index >= 12 && index <= 14) {
		pulse_index = index;
		pulse_frames = 6;
	}
}

static void state_path(int slot, char *out, size_t size)
{
	snprintf(out, size, "/atari7800/states/%s.s%d", cart_state_base, slot % 10);
}

static void legacy_state_path(int slot, char *out, size_t size)
{
	snprintf(out, size, "/states/%s.s%d", cart_state_base, slot % 10);
}

int bm7800_save_state(int slot)
{
	char path[128];
	size_t sz;
	char *buf;
	FILE *fp;

	if (!cart_loaded)
		return 0;
	mkdir("/atari7800", 0755);
	mkdir("/atari7800/states", 0755);
	state_path(slot, path, sizeof(path));

	sz = prosystem_SaveSize(true);
	buf = (char *)calloc(1, sz);
	if (!buf)
		return 0;

	if (!prosystem_Save(buf, true)) {
		free(buf);
		return 0;
	}

	fp = fopen(path, "wb");
	if (!fp) {
		free(buf);
		return 0;
	}
	if (fwrite(buf, 1, sz, fp) != sz) {
		fclose(fp);
		free(buf);
		return 0;
	}
	fflush(fp);
	fsync(fileno(fp));
	fclose(fp);
	free(buf);
	return 1;
}

int bm7800_load_state(int slot)
{
	char path[128];
	size_t expected;
	char *buf;
	FILE *fp;
	int ok;

	if (!cart_loaded)
		return 0;
	state_path(slot, path, sizeof(path));

	fp = fopen(path, "rb");
	if (!fp) {
		legacy_state_path(slot, path, sizeof(path));
		fp = fopen(path, "rb");
	}
	if (!fp)
		return 0;
	expected = prosystem_SaveSize(true);
	buf = (char *)malloc(expected);
	if (!buf) {
		fclose(fp);
		return 0;
	}
	if (fread(buf, 1, expected, fp) != expected) {
		free(buf);
		fclose(fp);
		return 0;
	}
	fclose(fp);

	ok = prosystem_Load(buf, true) ? 1 : 0;
	free(buf);
	if (ok)
		bm7800_apply_palette();
	return ok;
}

/* ---- Status getters ----------------------------------------------------- */

int bm7800_is_cart_loaded(void) { return cart_loaded; }
const char *bm7800_cart_name(void) { return cart_display_name; }
const char *bm7800_cart_info(void) { return cart_info_str; }
double bm7800_target_fps(void) { return region_ExactFps(); }
double bm7800_display_hz(void) { return refresh_rate; }
int bm7800_vsync_locked(void) { return vsync_lock; }

/* ---- Main loop (Core 1) ------------------------------------------------- */

static void copy_maria_to_fb(void)
{
	int y;
	int h = (int)Rect_GetHeight(&maria_displayArea);
	if (h > BM7800_FB_HEIGHT)
		h = BM7800_FB_HEIGHT;
	for (y = 0; y < h; y++)
		memcpy(fb_pixels + y * fb_pitch, maria_surface + y * 320, 320);
}

void bm7800_main(void)
{
	const char *boot_cart;
	uint8_t input_state[17];
	double next_frame_time;

	host_log("BM7800 core 1 starting");
	load_config_from_options();
	bm7800_input_init();
	bm7800_osd_init();

	if (host_video_init(BM7800_FB_WIDTH, BM7800_FB_HEIGHT, &fb_pixels, &fb_pitch) != 0) {
		host_log("BM7800: failed to initialize video");
		for (;;)
			host_sleep_us(100000);
	}

	/* Initialize default NTSC/PAL region & palette before showing browser. */
	region_Reset();
	bm7800_apply_palette();
	bm7800_apply_video();
	audio_init();

	/* Boot straight into a cartridge if cart=... is configured; otherwise
	 * open the cartridge browser. */
	boot_cart = host_option("cart", "");
	if (boot_cart[0] != '\0' && bm7800_load_cart(boot_cart)) {
		bm7800_osd_close();
	} else {
		bm7800_osd_open_browser();
	}

	next_frame_time = host_time();

	for (;;) {
		handle_power_request();

		if (bm7800_osd_is_open()) {
			enum bm7800_nav nav = bm7800_input_poll_nav();
			if (nav != BM_NAV_NONE)
				bm7800_osd_handle_nav(nav);

			if (bm7800_osd_is_open()) {
				bm7800_osd_render(fb_pixels, fb_pitch, view_x, view_y, view_w, view_h);
				audio_feed_silence();
				host_video_present(1);
				track_refresh_rate();
				next_frame_time = host_time();
				continue;
			}
		}

		/* Live Atari 7800 emulation frame. */
		if (cart_loaded) {
			enum bm7800_hotkey hk = bm7800_input_poll_game(input_state);
			switch (hk) {
			case BM_HK_MENU:
				bm7800_osd_open_menu();
				continue;
			case BM_HK_QUICK_SAVE:
				if (bm7800_save_state(bm_cfg.state_slot)) {
					char msg[32];
					snprintf(msg, sizeof(msg), "Saved Slot %d", bm_cfg.state_slot);
					bm7800_show_toast(msg);
				} else {
					bm7800_show_toast("Save Failed");
				}
				break;
			case BM_HK_QUICK_LOAD:
				if (bm7800_load_state(bm_cfg.state_slot)) {
					char msg[32];
					snprintf(msg, sizeof(msg), "Loaded Slot %d", bm_cfg.state_slot);
					bm7800_show_toast(msg);
				} else {
					bm7800_show_toast("No Saved State");
				}
				break;
			case BM_HK_HARD_RESET:
				bm7800_reset_cart();
				bm7800_show_toast("Console Reset");
				break;
			case BM_HK_TOGGLE_LEFT_DIFF:
				bm_cfg.left_diff = !bm_cfg.left_diff;
				bm7800_show_toast(bm_cfg.left_diff ? "Left Diff: B (Beginner)" : "Left Diff: A (Advanced)");
				break;
			case BM_HK_TOGGLE_RIGHT_DIFF:
				bm_cfg.right_diff = !bm_cfg.right_diff;
				bm7800_show_toast(bm_cfg.right_diff ? "Right Diff: B (Beginner)" : "Right Diff: A (Advanced)");
				break;
			case BM_HK_POWER_OFF:
				bm7800_save_config();
				host_power_off();
				break;
			default:
				break;
			}

			if (pulse_frames > 0 && pulse_index >= 12 && pulse_index <= 14) {
				input_state[pulse_index] = 1;
				pulse_frames--;
			}

			prosystem_ExecuteFrame(input_state);
			copy_maria_to_fb();

			if (toast_until > 0.0 && host_time() < toast_until) {
				bm7800_osd_draw_toast(fb_pixels, fb_pitch, view_x, view_y,
				                      view_w, view_h, toast_msg);
			}

			audio_output_frame();

			if (vsync_lock) {
				host_video_present(1);
				track_refresh_rate();
			} else {
				double now, wait_s;
				host_video_present(0);
				next_frame_time += 1.0 / region_ExactFps();
				now = host_time();
				wait_s = next_frame_time - now;
				if (wait_s > 0.0 && wait_s < 0.1)
					host_sleep_us((unsigned)(wait_s * 1000000.0));
				else if (wait_s < -0.1)
					next_frame_time = now;
			}
		} else {
			bm7800_osd_open_browser();
		}
	}
}
