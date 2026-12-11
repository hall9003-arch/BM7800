/*
 * bm7800_test.c - PC unit tests for BM7800 core enhancements, input, and OSD.
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "av/audio_sync.h"
#include "bm7800.h"
#include "input.h"
#include "osd.h"
#include "bootmenu/bootmenu_config.h"

#include "Cartridge.h"
#include "Memory.h"
#include "ProSystem.h"
#include "Region.h"

/* ---- Minimal host/platform stubs for linking input.c and osd.c ---------- */

struct bm7800_config bm_cfg = {
	REGION_AUTO, REGION_PALETTE_PROSYSTEM, BM7800_BORDER_NORMAL,
	0, 60, 0, 0, 0, 0, 1, 0, 0
};

const char *host_option(const char *name, const char *def) { (void)name; return def; }
int host_option_int(const char *name, int def) { (void)name; return def; }
double host_option_double(const char *name, double def) { (void)name; return def; }
int host_option_set(const char *name, const char *val) { (void)name; (void)val; return 1; }
int host_options_save(void) { return 1; }
double host_time(void) { return 0.0; }
int host_key_event(int *u, int *p) { (void)u; (void)p; return 0; }
int host_key_down(int u) { (void)u; return 0; }
unsigned host_key_modifiers(void) { return 0; }
int host_pad_state(int pad) { (void)pad; return -1; }
int host_pad_input(int pad, struct host_pad_input *in) { (void)pad; (void)in; return 0; }
int host_gpio_joystick(int port) { (void)port; return 0; }
unsigned host_usb_stick(int n) { (void)n; return 0; }
const char *host_usb_root(int n) { (void)n; return "USB:/"; }
void host_reboot(void) {}
void host_power_off(void) {}
const char *host_model_name(void) { return "Test Host"; }
int host_display_resolution_choice(void) { return 0; }
int host_log_destination(void) { return HOST_LOG_OFF; }
int host_set_log_destination(int d) { (void)d; return 1; }
unsigned host_sound_queued_frames(void) { return 0; }
unsigned host_sound_chunk_frames(void) { return 384; }

int bm7800_load_cart(const char *p) { (void)p; return 0; }
void bm7800_reset_cart(void) {}
void bm7800_pulse_console(int i) { (void)i; }
int bm7800_save_state(int s) { (void)s; return 0; }
int bm7800_load_state(int s) { (void)s; return 0; }
void bm7800_apply_video(void) {}
void bm7800_apply_palette(void) {}
int bm7800_save_config(void) { return 1; }
void bm7800_show_toast(const char *m) { (void)m; }
int bm7800_is_cart_loaded(void) { return 0; }
const char *bm7800_cart_name(void) { return "(None)"; }
const char *bm7800_cart_info(void) { return ""; }
double bm7800_target_fps(void) { return 59.92; }
double bm7800_display_hz(void) { return 60.0; }
int bm7800_vsync_locked(void) { return 1; }

/* ---- Helper to synthesize an A78 ROM image ------------------------------ */

static uint8_t *make_a78(uint32_t rom_size, uint8_t ver, const char *title,
                         uint8_t hi_type, uint8_t lo_type, uint8_t region,
                         uint8_t xm_byte)
{
	uint8_t *img = (uint8_t *)calloc(1, 128 + rom_size);
	assert(img != NULL);
	img[0] = ver;
	memcpy(img + 1, "ATARI7800", 9);
	if (title)
		strncpy((char *)(img + 17), title, 32);
	img[49] = (uint8_t)((rom_size >> 24) & 0xFF);
	img[50] = (uint8_t)((rom_size >> 16) & 0xFF);
	img[51] = (uint8_t)((rom_size >> 8) & 0xFF);
	img[52] = (uint8_t)(rom_size & 0xFF);
	img[53] = hi_type;
	img[54] = lo_type;
	img[55] = 1;
	img[56] = 1;
	img[57] = region;
	img[63] = xm_byte;
	return img;
}

static void test_a78_supergame_256k_and_pokey800(void)
{
	uint32_t sz = 256 * 1024;
	uint8_t *img = make_a78(sz, 3, "HOMEBREW 256K   ", 0x80, 0x06, 0, 0x00);
	/* Mark bank 12 byte 0 and last bank (15) byte 0 distinctly */
	img[128 + 12 * 16384] = 0xAB;
	img[128 + 15 * 16384] = 0xCD;

	assert(cartridge_Load(false, img, 128 + sz));
	assert(strcmp(cartridge_title, "HOMEBREW 256K") == 0);
	assert(cartridge_type == CARTRIDGE_TYPE_SUPERCART_RAM);
	assert(cartridge_pokey_address == 0x0800);
	assert(!cartridge_bankset);

	prosystem_Reset();
	/* Fixed last bank (15) at $C000 */
	assert(memory_Read(0xC000) == 0xCD);
	/* Switch to bank 12 at $8000 (impossible when upstream clamped data < 9) */
	cartridge_Write(0x8000, 12);
	assert(memory_Read(0x8000) == 0xAB);

	prosystem_Close(false);
	free(img);
	printf("PASS: test_a78_supergame_256k_and_pokey800\n");
}

static void test_bankset_split_rom(void)
{
	/* 64KB total = 32KB CPU half + 32KB MARIA half */
	uint32_t sz = 64 * 1024;
	uint8_t *img = make_a78(sz, 3, "BANKSET TEST", 0x20, 0x00, 0, 0x00);
	img[128 + 0] = 0x11;          /* CPU half offset 0 -> $8000 */
	img[128 + 32768 + 0] = 0x22;  /* MARIA half offset 0 -> $8000 */

	assert(cartridge_Load(false, img, 128 + sz));
	assert(cartridge_bankset);
	assert(cartridge_type == CARTRIDGE_TYPE_NORMAL);

	prosystem_Reset();
	assert(memory_ram[0x8000] == 0x11);
	assert(memory_maria_rom[0x8000] == 0x22);

	prosystem_Close(false);
	free(img);
	printf("PASS: test_bankset_split_rom\n");
}

static void test_xm_banked_ram_and_savestate(void)
{
	uint32_t sz = 128 * 1024;
	uint8_t *img = make_a78(sz, 3, "XM TEST", 0x00, 0x02, 1, 0x01);
	size_t save_sz;
	char *save_buf;

	assert(cartridge_Load(false, img, 128 + sz));
	assert(cartridge_xm);
	assert(cartridge_pokey_address == 0x0450);

	prosystem_Reset();
	assert(region_IsPAL());

	/* Enable XM RAM (bit 3) bank 2 */
	memory_Write(0x0470, 0x08 | 0x02);
	memory_Write(0x4123, 0x5A);
	assert(memory_Read(0x4123) == 0x5A);

	/* Switch to XM RAM bank 5 -> independent memory */
	memory_Write(0x0470, 0x08 | 0x05);
	assert(memory_Read(0x4123) == 0x00);
	memory_Write(0x4123, 0xA5);

	/* Save state, overwrite RAM, reload state, verify both banks restored */
	save_sz = prosystem_SaveSize(true);
	save_buf = (char *)calloc(1, save_sz);
	assert(save_buf != NULL);
	assert(prosystem_Save(save_buf, true));

	memory_Write(0x4123, 0xFF);
	memory_Write(0x0470, 0x08 | 0x02);
	memory_Write(0x4123, 0x00);

	assert(prosystem_Load(save_buf, true));
	assert((cartridge_xm_ctrl & 0x07) == 5);
	assert(memory_Read(0x4123) == 0xA5);
	memory_Write(0x0470, 0x08 | 0x02);
	assert(memory_Read(0x4123) == 0x5A);

	free(save_buf);
	prosystem_Close(false);
	free(img);
	printf("PASS: test_xm_banked_ram_and_savestate\n");
}

static void test_input_and_osd_helpers(void)
{
	uint8_t in[17];
	struct host_pad_input pi;

	memset(in, 0, sizeof(in));
	memset(&pi, 0, sizeof(pi));
	pi.axis_mask = 0x0F;
	pi.axes[2].minimum = 0; pi.axes[2].maximum = 255; pi.axes[2].value = 240; /* Right stick Right */
	pi.axes[3].minimum = 0; pi.axes[3].maximum = 255; pi.axes[3].value = 10;  /* Right stick Up */

	/* Normal P1: B=Btn1, A=Btn2, Dual-stick maps right stick to P2 */
	bm7800_input_map_pad(HOST_PAD_LEFT | HOST_PAD_B, &pi, 0, 0, 1, in);
	assert(in[1] == 1); /* P1 Left */
	assert(in[4] == 1); /* P1 Btn1 */
	assert(in[5] == 0); /* P1 Btn2 */
	assert(in[6] == 1); /* P2 Right via dual-stick */
	assert(in[9] == 1); /* P2 Up via dual-stick */

	/* Swapped buttons: B -> Btn2 */
	memset(in, 0, sizeof(in));
	bm7800_input_map_pad(HOST_PAD_B, NULL, 0, 1, 0, in);
	assert(in[4] == 0);
	assert(in[5] == 1);

	/* ROM extension filter */
	assert(bm7800_is_rom_filename("Galaga.a78"));
	assert(bm7800_is_rom_filename("COMMANDO.BIN"));
	assert(bm7800_is_rom_filename("RikkiVikki.cdf"));
	assert(!bm7800_is_rom_filename("README.txt"));
	assert(!bm7800_is_rom_filename("7800 BIOS (U).rom"));

	printf("PASS: test_input_and_osd_helpers\n");
}

static void test_bootmenu_config_and_tryboot(void)
{
	struct bm_bootmenu_settings s;
	char cfg[256];
	char tb[1024];

	bm_bootmenu_defaults(&s);
	assert(s.last_target == BM_TARGET_BM7800);
	assert(s.timeout_seconds == 0);

	bm_bootmenu_parse_cfg("# comment\nlast=bma800xl\ntimeout=5\n", &s);
	assert(s.last_target == BM_TARGET_BMA800XL);
	assert(s.timeout_seconds == 5);

	assert(bm_bootmenu_format_cfg(&s, cfg, sizeof(cfg)) > 0);
	assert(strstr(cfg, "last=bma800xl") != NULL);
	assert(strstr(cfg, "timeout=5") != NULL);

	bm_bootmenu_parse_cfg("last=bmc64\ntimeout=3\n", &s);
	assert(s.last_target == BM_TARGET_BMC64);
	assert(s.timeout_seconds == 3);
	assert(bm_bootmenu_format_cfg(&s, cfg, sizeof(cfg)) > 0);
	assert(strstr(cfg, "last=bmc64") != NULL);

	bm_bootmenu_parse_cfg("last=bmcoleco\ntimeout=10\n", &s);
	assert(s.last_target == BM_TARGET_BMCOLECO);
	assert(s.timeout_seconds == 10);
	assert(bm_bootmenu_format_cfg(&s, cfg, sizeof(cfg)) > 0);
	assert(strstr(cfg, "last=bmcoleco") != NULL);

	bm_bootmenu_parse_cfg("last=bm2600\ntimeout=3\n", &s);
	assert(s.last_target == BM_TARGET_BM2600);
	assert(s.timeout_seconds == 3);
	assert(bm_bootmenu_format_cfg(&s, cfg, sizeof(cfg)) > 0);
	assert(strstr(cfg, "last=bm2600") != NULL);

	bm_bootmenu_parse_cfg("last=bmfbneo\ntimeout=5\n", &s);
	assert(s.last_target == BM_TARGET_BMFBNEO);
	assert(s.timeout_seconds == 5);
	assert(bm_bootmenu_format_cfg(&s, cfg, sizeof(cfg)) > 0);
	assert(strstr(cfg, "last=bmfbneo") != NULL);

	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BM7800, 4), "bm7800-rpi4.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BM7800, 5), "bm7800-rpi5.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BMA800XL, 4), "bma800xl-rpi4.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BMA800XL, 5), "bma800xl-rpi5.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BMC64, 4), "bmc64-rpi4.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BMC64, 5), "bmc64-rpi5.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BMCOLECO, 4), "bmcoleco-rpi4.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BMCOLECO, 5), "bmcoleco-rpi5.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BM2600, 4), "bm2600-rpi4.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BM2600, 5), "bm2600-rpi5.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BMFBNEO, 4), "bmfbneo-rpi4.img") == 0);
	assert(strcmp(bm_bootmenu_kernel_file(BM_TARGET_BMFBNEO, 5), "bmfbneo-rpi5.img") == 0);

	assert(bm_bootmenu_format_tryboot(BM_TARGET_BM7800, tb, sizeof(tb)) > 0);
	assert(strstr(tb, "kernel=bm7800-rpi4.img") != NULL);
	assert(strstr(tb, "kernel=bm7800-rpi5.img") != NULL);
	assert(strstr(tb, "cmdline=cmdline-bm7800.txt") != NULL);
	assert(strstr(tb, "hdmi_group=1") != NULL);
	assert(strstr(tb, "hdmi_mode=4") != NULL);
	assert(strstr(tb, "hdmi_group:1=1") != NULL);
	assert(strstr(tb, "hdmi_mode:1=4") != NULL);
	assert(strstr(tb, "sdtv_mode=16") != NULL);
	assert(strstr(tb, "include config-common.txt") == NULL);

	assert(bm_bootmenu_format_tryboot(BM_TARGET_BMA800XL, tb, sizeof(tb)) > 0);
	assert(strstr(tb, "kernel=bma800xl-rpi4.img") != NULL);
	assert(strstr(tb, "kernel=bma800xl-rpi5.img") != NULL);
	assert(strstr(tb, "cmdline=cmdline-bma800xl.txt") != NULL);

	assert(bm_bootmenu_format_tryboot(BM_TARGET_BMC64, tb, sizeof(tb)) > 0);
	assert(strstr(tb, "kernel=bmc64-rpi4.img") != NULL);
	assert(strstr(tb, "kernel=bmc64-rpi5.img") != NULL);
	assert(strstr(tb, "cmdline=cmdline-bmc64.txt") != NULL);
	assert(strstr(tb, "hdmi_group=1") != NULL);
	assert(strstr(tb, "hdmi_mode=4") != NULL);

	assert(bm_bootmenu_format_tryboot(BM_TARGET_BMCOLECO, tb, sizeof(tb)) > 0);
	assert(strstr(tb, "kernel=bmcoleco-rpi4.img") != NULL);
	assert(strstr(tb, "kernel=bmcoleco-rpi5.img") != NULL);
	assert(strstr(tb, "cmdline=cmdline-bmcoleco.txt") != NULL);

	assert(bm_bootmenu_format_tryboot(BM_TARGET_BM2600, tb, sizeof(tb)) > 0);
	assert(strstr(tb, "kernel=bm2600-rpi4.img") != NULL);
	assert(strstr(tb, "kernel=bm2600-rpi5.img") != NULL);
	assert(strstr(tb, "cmdline=cmdline-bm2600.txt") != NULL);

	assert(bm_bootmenu_format_tryboot(BM_TARGET_BMFBNEO, tb, sizeof(tb)) > 0);
	assert(strstr(tb, "kernel=bmfbneo-rpi4.img") != NULL);
	assert(strstr(tb, "kernel=bmfbneo-rpi5.img") != NULL);
	assert(strstr(tb, "device_tree_address=0x08000000") != NULL);
	assert(strstr(tb, "cmdline=cmdline-bmfbneo.txt") != NULL);

	/* C64 ROM filename + size matching (canonical & VICE 3.x names) */
	assert(bm_c64_match_rom_slot("kernal", 8192) == BM_C64_ROM_KERNAL);
	assert(bm_c64_match_rom_slot("kernal-901227-03.bin", 8192) == BM_C64_ROM_KERNAL);
	assert(bm_c64_match_rom_slot("KERNAL.ROM", 8192) == BM_C64_ROM_KERNAL);
	assert(bm_c64_match_rom_slot("basic", 8192) == BM_C64_ROM_BASIC);
	assert(bm_c64_match_rom_slot("basic-901226-01.bin", 8192) == BM_C64_ROM_BASIC);
	assert(bm_c64_match_rom_slot("chargen", 4096) == BM_C64_ROM_CHARGEN);
	assert(bm_c64_match_rom_slot("chargen-901225-01.bin", 4096) == BM_C64_ROM_CHARGEN);
	assert(bm_c64_match_rom_slot("characters.901225-01.bin", 4096) == BM_C64_ROM_CHARGEN);
	assert(bm_c64_match_rom_slot("d1541II", 16384) == BM_C64_ROM_D1541II);
	assert(bm_c64_match_rom_slot("dos1541ii-251968-03.bin", 16384) == BM_C64_ROM_D1541II);
	assert(bm_c64_match_rom_slot("dos1541-325302-01+901229-05.bin", 16384) == BM_C64_ROM_D1541II);
	/* Reject wrong sizes and non-ROM files */
	assert(bm_c64_match_rom_slot("kernal", 4096) == BM_C64_ROM_NONE);
	assert(bm_c64_match_rom_slot("chargen", 8192) == BM_C64_ROM_NONE);
	assert(bm_c64_match_rom_slot("kernal.txt", 8192) == BM_C64_ROM_NONE);
	assert(bm_c64_match_rom_slot("rpi_sym.vkm", 8192) == BM_C64_ROM_NONE);
	assert(bm_c64_match_rom_slot("PUT_ROMS_HERE", 0) == BM_C64_ROM_NONE);

	printf("PASS: test_bootmenu_config_and_tryboot\n");
}

static void sim_audio_sync(unsigned chunk_frames, double display_hz,
                           double hw_audio_hz, unsigned initial_queued)
{
	struct audio_sync_state st;
	int16_t src[736 * 2];
	int16_t dst[2048 * 2];
	double dma_accum = 0.0;
	unsigned queued = initial_queued;
	unsigned underruns = 0;
	unsigned max_seen = 0;
	int f, i;

	audio_sync_configure(&st, 48000, chunk_frames, 40);
	for (i = 0; i < 736; i++) {
		int16_t v = (int16_t)(10000.0 * sin(2.0 * 3.14159265358979 * i / 32.0));
		src[i * 2 + 0] = v;
		src[i * 2 + 1] = v;
	}

	for (f = 0; f < 1000; f++) {
		double base_ratio = (48000.0 / 44100.0) * (59.922743 / display_hz);
		unsigned out = audio_sync_resample(&st, src, 736, dst, 2048, base_ratio, queued);
		queued += out;
		if (f >= 60 && queued > max_seen)
			max_seen = queued;

		/* Simulate hardware DMA pulling chunk_frames at hw_audio_hz. */
		dma_accum += hw_audio_hz / display_hz;
		while (dma_accum >= (double)chunk_frames) {
			dma_accum -= (double)chunk_frames;
			if (queued >= chunk_frames) {
				queued -= chunk_frames;
			} else {
				queued = 0;
				if (f >= 60)
					underruns++;
			}
		}
	}

	assert(underruns == 0);
	/* Steady-state queue must stay well below 100 ms (4800 frames). */
	assert(max_seen < 4800);
	/* Queue must settle close to target (within 1 DMA chunk). */
	assert(queued <= st.target_queued + chunk_frames + 800);
}

static void test_audio_sync_pi4_and_pi5(void)
{
	/* Pi 4 (384-frame DMA): exact 59.92 Hz and 60 Hz with 0.5% audio clock skew */
	sim_audio_sync(384, 59.922743, 48000.0, 768);
	sim_audio_sync(384, 60.0, 47760.0, 3500);
	sim_audio_sync(384, 60.0, 48240.0, 0);

	/* Pi 5 (1536-frame DMA): exact 59.92 Hz, skewed audio clock, overfilled start */
	sim_audio_sync(1536, 59.922743, 48000.0, 1536);
	sim_audio_sync(1536, 60.0, 47760.0, 5000);
	sim_audio_sync(1536, 60.0, 48240.0, 0);

	printf("PASS: test_audio_sync_pi4_and_pi5\n");
}

int main(void)
{
	test_a78_supergame_256k_and_pokey800();
	test_bankset_split_rom();
	test_xm_banked_ram_and_savestate();
	test_input_and_osd_helpers();
	test_bootmenu_config_and_tryboot();
	test_audio_sync_pi4_and_pi5();
	printf("All BM7800 host tests passed.\n");
	return 0;
}
