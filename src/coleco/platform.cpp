/*
 * platform.cpp - BMColeco ColecoVision platform layer and main loop.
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

#include "bmcoleco.h"
#include "input.h"
#include "osd.h"
#include "../host.h"
#include "../av/audio_sync.h"

#include "GearcolecoCore.h"
#include "Memory.h"
#include "Video.h"
#include "Cartridge.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

/* Required by Gearcoleco's src/log.h */
bool g_mcp_stdio_mode = false;

struct bmcoleco_config bmc_cfg = {
	BMCOLECO_REGION_AUTO,   /* region */
	BMCOLECO_PAL_COLECO,    /* palette */
	BMCOLECO_OVERSCAN_NONE, /* overscan */
	0,                      /* no_sprite_limit */
	0,                      /* swap_buttons */
	0,                      /* swap_ports */
	0                       /* state_slot */
};

/* ---- Core & framebuffer state ------------------------------------------- */

static GearcolecoCore *gc_core = NULL;
static uint8_t *fb_pixels = NULL;
static int fb_pitch = 0;
static int game_w = 256, game_h = 192;
static int osd_view_active = 0;

static uint8_t index_buf[BMCOLECO_FB_WIDTH * BMCOLECO_FB_HEIGHT];

static double target_fps = 59.922743;
static double refresh_rate = 60.0;
static int refresh_measured = 0;
static int vsync_lock = 0;
static int refresh_refined = 0;
static double vbl_window_start = 0.0;
static double vbl_last = 0.0;
static long vbl_count = 0;

/* ---- Audio state -------------------------------------------------------- */

#define AUDIO_MAX_OUT_FRAMES 2048
static unsigned sound_hw_rate = 0;
static s16 gc_audio_buf[GC_AUDIO_BUFFER_SIZE];
static int16_t audio_out_stereo[AUDIO_MAX_OUT_FRAMES * 2];
static const int16_t audio_silence[1024 * 2] = {0};
static struct audio_sync_state audio_sync;

/* ---- Cartridge, BIOS, toast & virtual keypad state ---------------------- */

static int bios_loaded = 0;
static int cart_loaded = 0;
static char cart_display_name[64] = "(None)";
static char cart_info_str[64] = "";
static char cart_state_base[64] = "cart";

static char toast_msg[64] = "";
static double toast_until = 0.0;

static int pulse_kpad_key = 0;
static int pulse_kpad_frames = 0;

/* Pi 5 physical power button hook (called from core 0 via src/pi45/board.cpp) */
static volatile int request_power = -1;

extern "C" void bma_request_power(int power_off)
{
	request_power = power_off ? 1 : 0;
}

static void handle_power_request(void)
{
	if (request_power >= 0) {
		int power_off = request_power;
		request_power = -1;
		bmcoleco_save_config();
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
	const char *pal = host_option("palette", "coleco");
	const char *ovs = host_option("overscan", "none");

	if (strcasecmp(reg, "ntsc") == 0) bmc_cfg.region = BMCOLECO_REGION_NTSC;
	else if (strcasecmp(reg, "pal") == 0) bmc_cfg.region = BMCOLECO_REGION_PAL;
	else bmc_cfg.region = BMCOLECO_REGION_AUTO;

	bmc_cfg.palette = (strcasecmp(pal, "tms9918") == 0) ? BMCOLECO_PAL_TMS9918 : BMCOLECO_PAL_COLECO;

	if (strcasecmp(ovs, "320") == 0 || strcasecmp(ovs, "wide") == 0)
		bmc_cfg.overscan = BMCOLECO_OVERSCAN_320;
	else if (strcasecmp(ovs, "284") == 0 || strcasecmp(ovs, "normal") == 0)
		bmc_cfg.overscan = BMCOLECO_OVERSCAN_284;
	else
		bmc_cfg.overscan = BMCOLECO_OVERSCAN_NONE;

	bmc_cfg.no_sprite_limit = opt_bool("no_sprite_limit", 0);
	bmc_cfg.swap_buttons = opt_bool("swap_buttons", 0);
	bmc_cfg.swap_ports = opt_bool("swap_ports", 0);
}

int bmcoleco_save_config(void)
{
	static const char *const reg_names[3] = {"auto", "ntsc", "pal"};
	static const char *const ovs_names[3] = {"none", "284", "320"};
	host_option_set("region", reg_names[bmc_cfg.region % 3]);
	host_option_set("palette", bmc_cfg.palette ? "tms9918" : "coleco");
	host_option_set("overscan", ovs_names[bmc_cfg.overscan % 3]);
	host_option_set("no_sprite_limit", bmc_cfg.no_sprite_limit ? "1" : "0");
	host_option_set("swap_buttons", bmc_cfg.swap_buttons ? "1" : "0");
	host_option_set("swap_ports", bmc_cfg.swap_ports ? "1" : "0");
	return host_options_save();
}

void bmcoleco_show_toast(const char *message)
{
	if (!message)
		return;
	snprintf(toast_msg, sizeof(toast_msg), "%s", message);
	toast_until = host_time() + 2.0;
}

void bmcoleco_pulse_keypad(int gc_key)
{
	pulse_kpad_key = gc_key;
	pulse_kpad_frames = 10;
}

/* ---- Palette & Video ---------------------------------------------------- */

static void apply_osd_palette_entries(void)
{
	host_video_set_palette(BMC_COL_BG,     0x090D16);
	host_video_set_palette(BMC_COL_PANEL,  0x131B2E);
	host_video_set_palette(BMC_COL_BORDER, 0x3A4F7A);
	host_video_set_palette(BMC_COL_TEXT,   0xF2F6FF);
	host_video_set_palette(BMC_COL_MUTED,  0x9DB0D1);
	host_video_set_palette(BMC_COL_HEADER, 0x0E5A8A);
	host_video_set_palette(BMC_COL_SEL_BG, 0x1E4B85);
	host_video_set_palette(BMC_COL_ACCENT, 0xFFC845);
	host_video_set_palette(BMC_COL_OK,     0x4ADE80);
	host_video_set_palette(BMC_COL_WARN,   0xFF5C6C);
}

void bmcoleco_apply_palette(void)
{
	const u8 *pal = bmc_cfg.palette ? kPalette_888_tms9918 : kPalette_888_coleco;
	if (gc_core && gc_core->GetVideo())
		gc_core->GetVideo()->SetPredefinedPalette(bmc_cfg.palette ? 1 : 0);

	for (int i = 0; i < 16; i++) {
		uint32_t r = pal[i * 3 + 0];
		uint32_t g = pal[i * 3 + 1];
		uint32_t b = pal[i * 3 + 2];
		host_video_set_palette(i, (r << 16) | (g << 8) | b);
	}
	apply_osd_palette_entries();
	host_video_update_palette();
}

static void sync_f18a_palette_if_needed(void)
{
	if (!gc_core || !gc_core->GetVideo())
		return;
	Video *v = gc_core->GetVideo();
	if (!v->IsF18AHardware() || !v->IsF18AUnlocked())
		return;
	const u16 *fpal = v->GetF18APalette();
	if (!fpal)
		return;
	for (int i = 0; i < 64; i++) {
		u16 c = fpal[i];
		uint32_t r = k4bitTo8bit[(c >> 8) & 0x0F];
		uint32_t g = k4bitTo8bit[(c >> 4) & 0x0F];
		uint32_t b = k4bitTo8bit[c & 0x0F];
		host_video_set_palette(i, (r << 16) | (g << 8) | b);
	}
	apply_osd_palette_entries();
	host_video_update_palette();
}

static void update_sync_mode(void);

static void measure_refresh_rate(void)
{
	enum { SKIP = 3, COUNT = 12 };
	double start = 0.0;
	char msg[64];

	for (int i = 0; i < SKIP + COUNT; i++) {
		host_video_present(1);
		if (i == SKIP - 1)
			start = host_time();
	}
	refresh_rate = COUNT / (host_time() - start);
	if (refresh_rate < 20.0 || refresh_rate > 240.0)
		refresh_rate = 60.0;
	refresh_measured = 1;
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
			update_sync_mode();
		}
	}
}

static void update_sync_mode(void)
{
	const char *mode = host_option("vsync", "auto");
	double ratio = refresh_rate / target_fps;
	char msg[96];

	if (strcmp(mode, "off") == 0 || strcmp(mode, "0") == 0)
		vsync_lock = 0;
	else if (strcmp(mode, "on") == 0 || strcmp(mode, "1") == 0)
		vsync_lock = 1;
	else
		vsync_lock = (ratio > 0.98 && ratio < 1.02);

	snprintf(msg, sizeof(msg), "BMColeco: display %.2f Hz, Coleco %.2f Hz, %s",
	         refresh_rate, target_fps, vsync_lock ? "VSync locked" : "timer paced");
	host_log(msg);
}

static void set_active_view(int for_osd)
{
	double aspect = (4.0 / 3.0) * host_option_double("aspect", 1.0);
	if (for_osd) {
		host_video_set_view(0, 0, 320, 240, aspect);
		osd_view_active = 1;
	} else {
		host_video_set_view(0, 0, game_w, game_h, aspect);
		osd_view_active = 0;
	}
}

void bmcoleco_apply_video(void)
{
	if (gc_core && gc_core->GetVideo()) {
		Video::Overscan ovs = Video::OverscanDisabled;
		if (bmc_cfg.overscan == BMCOLECO_OVERSCAN_284)
			ovs = Video::OverscanFull284;
		else if (bmc_cfg.overscan == BMCOLECO_OVERSCAN_320)
			ovs = Video::OverscanFull320;
		gc_core->GetVideo()->SetOverscan(ovs);
		gc_core->GetVideo()->SetNoSpriteLimit(bmc_cfg.no_sprite_limit != 0);

		GC_RuntimeInfo info;
		gc_core->GetRuntimeInfo(info);
		game_w = info.screen_width;
		game_h = info.screen_height;
		if (game_w <= 0 || game_w > BMCOLECO_FB_WIDTH)  game_w = 256;
		if (game_h <= 0 || game_h > BMCOLECO_FB_HEIGHT) game_h = 192;
		target_fps = (info.fps > 40.0 && info.fps < 70.0) ? info.fps : 59.922743;
	} else {
		game_w = 256;
		game_h = 192;
		target_fps = 59.922743;
	}

	set_active_view(bmcoleco_osd_is_open());

	if (host_display_match_rate(target_fps) || !refresh_measured) {
		measure_refresh_rate();
		reset_refresh_tracking();
	}
	update_sync_mode();
}

/* ---- Audio -------------------------------------------------------------- */

static void audio_init(void)
{
	unsigned buffer_ms = (unsigned)host_option_int("audio_buffer_ms", 40);
	unsigned min_ms = host_sound_min_buffer_ms();
	if (buffer_ms < 16) buffer_ms = 16;
	if (buffer_ms < min_ms) buffer_ms = min_ms;

	unsigned latency_44k = 44100 * buffer_ms / 1000;
	sound_hw_rate = host_sound_open(44100, 2, latency_44k);
	audio_sync_configure(&audio_sync, sound_hw_rate, host_sound_chunk_frames(), buffer_ms);
}

static void audio_feed_silence(void)
{
	if (sound_hw_rate == 0)
		return;
	/* Keep only a minimal floor of silence queued while in the OSD menu so
	 * returning to gameplay never starts with an overfilled, laggy buffer. */
	unsigned floor_frames = audio_sync.chunk_frames + 192;
	unsigned queued = host_sound_queued_frames();
	if (queued >= floor_frames)
		return;
	unsigned frames = floor_frames - queued;
	if (frames > 1024)
		frames = 1024;
	if (frames > 0)
		host_sound_write(audio_silence, frames);
}

static void audio_output_frame(const s16 *src_interleaved, int sample_count, double actual_fps)
{
	unsigned src_frames = (unsigned)(sample_count / 2);
	if (sound_hw_rate == 0 || src_frames == 0 || src_frames > (GC_AUDIO_BUFFER_SIZE / 2))
		return;

	host_yield();
	unsigned queued = host_sound_queued_frames();
	double effective_fps = vsync_lock ? refresh_rate : target_fps;
	if (!vsync_lock && actual_fps > 20.0 && actual_fps < target_fps * 0.98)
		effective_fps = actual_fps;
	double base_ratio = ((double)sound_hw_rate / (double)GC_AUDIO_SAMPLE_RATE) *
	                    (target_fps / effective_fps);

	unsigned out_frames = audio_sync_resample(&audio_sync,
	                                          (const int16_t *)src_interleaved,
	                                          src_frames,
	                                          audio_out_stereo,
	                                          AUDIO_MAX_OUT_FRAMES,
	                                          base_ratio,
	                                          queued);
	if (out_frames > 0)
		host_sound_write(audio_out_stereo, out_frames);
}

/* ---- BIOS, Cartridge, Save States --------------------------------------- */

static void load_coleco_bios(void)
{
	static const char *const paths[] = {
		"/coleco/bios/coleco.rom",
		"/coleco/bios/COLECO.ROM",
		"/coleco/bios/colecovision.rom",
		"/coleco/bios/os7.rom",
		"/bios/coleco.rom"
	};

	bios_loaded = 0;
	for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
		FILE *fp = fopen(paths[i], "rb");
		if (!fp)
			continue;
		u8 buf[0x2000];
		size_t n = fread(buf, 1, sizeof(buf), fp);
		fclose(fp);
		if (n == 0x2000 && gc_core->GetMemory()->LoadBiosFromBuffer(buf, 0x2000)) {
			char msg[96];
			bios_loaded = 1;
			snprintf(msg, sizeof(msg), "Loaded ColecoVision BIOS: %s", paths[i]);
			host_log(msg);
			return;
		}
	}
	host_log("ColecoVision BIOS not found (expected /coleco/bios/coleco.rom)");
}

static Cartridge::ForceConfiguration build_force_config(void)
{
	Cartridge::ForceConfiguration cfg;
	cfg.type = Cartridge::CartridgeNotSupported;
	if (bmc_cfg.region == BMCOLECO_REGION_NTSC)
		cfg.region = Cartridge::CartridgeNTSC;
	else if (bmc_cfg.region == BMCOLECO_REGION_PAL)
		cfg.region = Cartridge::CartridgePAL;
	else
		cfg.region = Cartridge::CartridgeUnknownRegion;
	return cfg;
}

static void build_cart_metadata(const char *path)
{
	const char *base = strrchr(path, '/');
	base = base ? base + 1 : path;
	const char *dot = strrchr(base, '.');
	size_t len = dot ? (size_t)(dot - base) : strlen(base);
	if (len >= sizeof(cart_state_base))
		len = sizeof(cart_state_base) - 1;
	for (size_t i = 0; i < len; i++) {
		char c = base[i];
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
		    (c >= '0' && c <= '9') || c == '-' || c == '_')
			cart_state_base[i] = c;
		else
			cart_state_base[i] = '_';
	}
	cart_state_base[len] = '\0';

	const char *db_name = gc_core->GetCartridge()->GetGameDatabaseName();
	if (db_name && *db_name)
		snprintf(cart_display_name, sizeof(cart_display_name), "%s", db_name);
	else
		snprintf(cart_display_name, sizeof(cart_display_name), "%.*s", (int)len, base);

	const char *mapper = "Std";
	switch (gc_core->GetCartridge()->GetType()) {
	case Cartridge::CartridgeMegaCart:       mapper = "MegaCart"; break;
	case Cartridge::CartridgeActivisionCart: mapper = "Activision"; break;
	case Cartridge::CartridgeOCM:            mapper = "OCM"; break;
	default:                                 mapper = "Std"; break;
	}
	snprintf(cart_info_str, sizeof(cart_info_str), "%s %s",
	         mapper, gc_core->GetCartridge()->IsPAL() ? "PAL" : "NTSC");
}

int bmcoleco_load_cart(const char *path)
{
	if (!path || !*path || !gc_core)
		return 0;

	if (!bios_loaded)
		load_coleco_bios();
	if (!bios_loaded)
		return 0;

	FILE *fp = fopen(path, "rb");
	if (!fp)
		return 0;
	if (fseek(fp, 0, SEEK_END) != 0) {
		fclose(fp);
		return 0;
	}
	long fsize = ftell(fp);
	if (fsize <= 0 || fsize > MAX_ROM_SIZE) {
		fclose(fp);
		return 0;
	}
	rewind(fp);

	u8 *buf = (u8 *)malloc((size_t)fsize);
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

	Cartridge::ForceConfiguration fcfg = build_force_config();
	bool ok = gc_core->LoadROMFromBuffer(buf, (int)fsize, &fcfg, path, false);
	free(buf);

	if (!ok) {
		host_log("Invalid ColecoVision cartridge image");
		return 0;
	}

	cart_loaded = 1;
	build_cart_metadata(path);
	bmcoleco_apply_palette();
	bmcoleco_apply_video();
	audio_sync_reset(&audio_sync);

	char msg[160];
	snprintf(msg, sizeof(msg), "Loaded %s [%s]", cart_display_name, cart_info_str);
	host_log(msg);
	bmcoleco_show_toast(cart_display_name);
	return 1;
}

void bmcoleco_reset_cart(void)
{
	if (!cart_loaded || !gc_core)
		return;
	Cartridge::ForceConfiguration fcfg = build_force_config();
	gc_core->ResetROM(&fcfg);
	bmcoleco_apply_palette();
	audio_sync_reset(&audio_sync);
}

static void state_path(int slot, char *out, size_t size)
{
	snprintf(out, size, "/coleco/states/%s.s%d", cart_state_base, slot % 10);
}

int bmcoleco_save_state(int slot)
{
	if (!cart_loaded || !gc_core)
		return 0;
	mkdir("/coleco", 0755);
	mkdir("/coleco/states", 0755);

	size_t sz = 0;
	if (!gc_core->SaveState((u8 *)NULL, sz, false) || sz == 0)
		return 0;

	u8 *buf = (u8 *)malloc(sz);
	if (!buf)
		return 0;
	if (!gc_core->SaveState(buf, sz, false)) {
		free(buf);
		return 0;
	}

	char path[128];
	state_path(slot, path, sizeof(path));
	FILE *fp = fopen(path, "wb");
	if (!fp) {
		free(buf);
		return 0;
	}
	int ok = (fwrite(buf, 1, sz, fp) == sz);
	fflush(fp);
	fsync(fileno(fp));
	fclose(fp);
	free(buf);
	return ok;
}

int bmcoleco_load_state(int slot)
{
	if (!cart_loaded || !gc_core)
		return 0;

	char path[128];
	state_path(slot, path, sizeof(path));
	FILE *fp = fopen(path, "rb");
	if (!fp)
		return 0;
	if (fseek(fp, 0, SEEK_END) != 0) {
		fclose(fp);
		return 0;
	}
	long sz = ftell(fp);
	if (sz <= 0 || sz > 4 * 1024 * 1024) {
		fclose(fp);
		return 0;
	}
	rewind(fp);

	u8 *buf = (u8 *)malloc((size_t)sz);
	if (!buf) {
		fclose(fp);
		return 0;
	}
	if (fread(buf, 1, (size_t)sz, fp) != (size_t)sz) {
		free(buf);
		fclose(fp);
		return 0;
	}
	fclose(fp);

	int ok = gc_core->LoadState(buf, (size_t)sz) ? 1 : 0;
	free(buf);
	if (ok) {
		bmcoleco_apply_palette();
		bmcoleco_apply_video();
		audio_sync_reset(&audio_sync);
	}
	return ok;
}

/* ---- Status getters ----------------------------------------------------- */

int bmcoleco_is_bios_loaded(void) { return bios_loaded; }
int bmcoleco_is_cart_loaded(void) { return cart_loaded; }
const char *bmcoleco_cart_name(void) { return cart_display_name; }
const char *bmcoleco_cart_info(void) { return cart_info_str; }
double bmcoleco_target_fps(void) { return target_fps; }
double bmcoleco_display_hz(void) { return refresh_rate; }
int bmcoleco_vsync_locked(void) { return vsync_lock; }

/* ---- Main loop (Core 1) ------------------------------------------------- */

static void copy_indexed_to_fb(void)
{
	gc_core->RenderIndexFrame(index_buf);
	for (int y = 0; y < game_h; y++)
		memcpy(fb_pixels + y * fb_pitch, index_buf + y * game_w, (size_t)game_w);
}

extern "C" void bmcoleco_main(void)
{
	host_log("BMColeco core 1 starting");
	load_config_from_options();
	bmcoleco_input_init();
	bmcoleco_osd_init();

	if (host_video_init(BMCOLECO_FB_WIDTH, BMCOLECO_FB_HEIGHT, &fb_pixels, &fb_pitch) != 0) {
		host_log("BMColeco: failed to initialize video");
		for (;;)
			host_sleep_us(100000);
	}

	gc_core = new GearcolecoCore();
	gc_core->Init(GC_PIXEL_RGB565);
	gc_core->SetVideoChip(GC_VIDEO_CHIP_AUTO);
	load_coleco_bios();

	bmcoleco_apply_palette();
	bmcoleco_apply_video();
	audio_init();

	const char *boot_cart = host_option("cart", "");
	if (boot_cart[0] != '\0' && bmcoleco_load_cart(boot_cart))
		bmcoleco_osd_close();
	else
		bmcoleco_osd_open_browser();

	double next_frame_time = host_time();
	double last_game_time = 0.0;
	double actual_fps = target_fps;

	for (;;) {
		handle_power_request();

		if (bmcoleco_osd_is_open()) {
			if (!osd_view_active)
				set_active_view(1);
			enum bmcoleco_nav nav = bmcoleco_input_poll_nav();
			if (nav != BMC_NAV_NONE)
				bmcoleco_osd_handle_nav(nav);

			if (bmcoleco_osd_is_open()) {
				bmcoleco_osd_render(fb_pixels, fb_pitch, 0, 0, 320, 240);
				audio_feed_silence();
				host_video_present(1);
				track_refresh_rate();
				next_frame_time = host_time();
				last_game_time = 0.0;
				continue;
			}
			set_active_view(0);
			audio_sync_reset(&audio_sync);
			last_game_time = 0.0;
			actual_fps = target_fps;
		}

		if (cart_loaded) {
			int cur_pulse = 0;
			if (pulse_kpad_frames > 0) {
				cur_pulse = pulse_kpad_key;
				pulse_kpad_frames--;
			}

			enum bmcoleco_hotkey hk = bmcoleco_input_poll_game(gc_core, cur_pulse);
			switch (hk) {
			case BMC_HK_MENU:
				bmcoleco_osd_open_menu();
				continue;
			case BMC_HK_KEYPAD_POPUP:
				bmcoleco_osd_open_keypad();
				continue;
			case BMC_HK_QUICK_SAVE:
				if (bmcoleco_save_state(bmc_cfg.state_slot)) {
					char msg[32];
					snprintf(msg, sizeof(msg), "Saved Slot %d", bmc_cfg.state_slot);
					bmcoleco_show_toast(msg);
				} else {
					bmcoleco_show_toast("Save Failed");
				}
				break;
			case BMC_HK_QUICK_LOAD:
				if (bmcoleco_load_state(bmc_cfg.state_slot)) {
					char msg[32];
					snprintf(msg, sizeof(msg), "Loaded Slot %d", bmc_cfg.state_slot);
					bmcoleco_show_toast(msg);
				} else {
					bmcoleco_show_toast("No Saved State");
				}
				break;
			case BMC_HK_HARD_RESET:
				bmcoleco_reset_cart();
				bmcoleco_show_toast("Console Reset");
				break;
			case BMC_HK_POWER_OFF:
				bmcoleco_save_config();
				host_power_off();
				break;
			default:
				break;
			}

			double frame_now = host_time();
			if (last_game_time > 0.0) {
				double dt = frame_now - last_game_time;
				if (dt > 0.004 && dt < 0.100)
					actual_fps = actual_fps * 0.95 + (1.0 / dt) * 0.05;
			}
			last_game_time = frame_now;

			int sample_count = 0;
			gc_core->RunToVBlank(NULL, gc_audio_buf, &sample_count, NULL, false);
			sync_f18a_palette_if_needed();
			copy_indexed_to_fb();
			audio_output_frame(gc_audio_buf, sample_count, actual_fps);

			if (toast_msg[0] != '\0' && host_time() < toast_until)
				bmcoleco_osd_draw_toast(fb_pixels, fb_pitch, 0, 0, game_w, game_h, toast_msg);
			else
				toast_msg[0] = '\0';

			if (vsync_lock) {
				host_video_present(1);
				track_refresh_rate();
			} else {
				double period = 1.0 / target_fps;
				double now = host_time();
				next_frame_time += period;
				if (next_frame_time < now - period)
					next_frame_time = now;
				if (next_frame_time > now)
					host_sleep_us((unsigned)((next_frame_time - now) * 1000000.0));
				host_video_present(0);
			}
		} else {
			bmcoleco_osd_open_browser();
		}
	}
}
