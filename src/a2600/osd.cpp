/*
 * osd.cpp - on-screen menu and ROM browser for BM2600 (Atari 2600 / Stella).
 *
 * BM2600 - A bare metal Atari 2600 emulator for Raspberry Pi 4 and 5
 */

#include "osd.h"
#include "bm2600.h"
#include "../host.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static const uint8_t font8x8[95][8] = {
	{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
	{0x6C,0x6C,0x48,0x00,0x00,0x00,0x00,0x00}, {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00},
	{0x18,0x7E,0xC0,0x7C,0x06,0xFC,0x18,0x00}, {0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00},
	{0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, {0x30,0x30,0x60,0x00,0x00,0x00,0x00,0x00},
	{0x18,0x30,0x60,0x60,0x60,0x30,0x18,0x00}, {0x60,0x30,0x18,0x18,0x18,0x30,0x60,0x00},
	{0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, {0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00},
	{0x7C,0xC6,0xCE,0xDE,0xF6,0xE6,0x7C,0x00}, {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
	{0x7C,0xC6,0x06,0x1C,0x30,0x60,0xFE,0x00}, {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00},
	{0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x0C,0x00}, {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00},
	{0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00},
	{0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00},
	{0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30},
	{0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00},
	{0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00}, {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00},
	{0x7C,0xC6,0xDE,0xDE,0xDC,0xC0,0x7C,0x00}, {0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00},
	{0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00},
	{0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00},
	{0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00},
	{0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
	{0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00},
	{0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, {0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0x00},
	{0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
	{0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, {0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x06},
	{0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, {0x7C,0xC6,0xE0,0x78,0x0E,0xC6,0x7C,0x00},
	{0x7E,0x5A,0x18,0x18,0x18,0x18,0x3C,0x00}, {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
	{0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x10,0x00}, {0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00},
	{0xC6,0xC6,0x6C,0x38,0x6C,0xC6,0xC6,0x00}, {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00},
	{0xFE,0xC6,0x0C,0x18,0x30,0x66,0xFE,0x00}, {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
	{0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00}, {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
	{0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
	{0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00},
	{0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00},
	{0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00},
	{0x38,0x6C,0x60,0xF8,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x78},
	{0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00}, {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00},
	{0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C}, {0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00},
	{0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, {0x00,0x00,0xEC,0xFE,0xD6,0xD6,0xC6,0x00},
	{0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00},
	{0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E},
	{0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00},
	{0x30,0x30,0xFC,0x30,0x30,0x36,0x1C,0x00}, {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00},
	{0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0x00,0x00,0xC6,0xD6,0xD6,0xFE,0x6C,0x00},
	{0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, {0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0x7C},
	{0x00,0x00,0xFE,0x0C,0x38,0x60,0xFE,0x00}, {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
	{0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00}, {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
	{0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}
};

enum osd_page {
	PAGE_MAIN = 0,
	PAGE_BROWSER,
	PAGE_OPTIONS,
	PAGE_VIDEO,
	PAGE_AUDIO_CTRL,
	PAGE_SYSTEM
};

#define MAX_ENTRIES  512
#define NAME_MAX_LEN 96
#define PATH_MAX_LEN 256

struct browser_entry {
	char name[NAME_MAX_LEN];
	int  is_dir;
};

static int osd_open = 0;
static enum osd_page cur_page = PAGE_MAIN;
static int sel_index = 0;
static int scroll_top = 0;
static char status_banner[64] = "";

static char browse_dir[PATH_MAX_LEN] = "/atari2600/roms";
static struct browser_entry entries[MAX_ENTRIES];
static int entry_count = 0;
static int browser_dirty = 1;

static int is_supported_rom(const char *name)
{
	const char *dot = strrchr(name, '.');
	if (!dot)
		return 0;
	return strcasecmp(dot, ".a26") == 0 ||
	       strcasecmp(dot, ".bin") == 0 ||
	       strcasecmp(dot, ".rom") == 0 ||
	       strcasecmp(dot, ".zip") == 0;
}

static int entry_cmp(const void *a, const void *b)
{
	const struct browser_entry *ea = (const struct browser_entry *)a;
	const struct browser_entry *eb = (const struct browser_entry *)b;
	if (ea->is_dir != eb->is_dir)
		return eb->is_dir - ea->is_dir;
	return strcasecmp(ea->name, eb->name);
}

static void add_entry(const char *name, int is_dir)
{
	if (entry_count >= MAX_ENTRIES)
		return;
	snprintf(entries[entry_count].name, NAME_MAX_LEN, "%s", name);
	entries[entry_count].is_dir = is_dir;
	entry_count++;
}

static int dir_exists(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static void scan_directory(void)
{
	entry_count = 0;
	browser_dirty = 0;

	if (strcmp(browse_dir, "__VOLUMES__") == 0) {
		add_entry("SD:/atari2600/roms", 2);
		add_entry("SD:/", 2);
		for (int i = 0; i < HOST_USB_STICKS; i++) {
			if (host_usb_stick(i) != 0)
				add_entry(host_usb_root(i), 2);
		}
		sel_index = 0;
		scroll_top = 0;
		return;
	}

	DIR *d = opendir(browse_dir);
	if (!d && strcmp(browse_dir, "/atari2600/roms") == 0) {
		strcpy(browse_dir, "/roms");
		d = opendir(browse_dir);
	}
	if (!d) {
		strcpy(browse_dir, "/");
		d = opendir(browse_dir);
	}

	add_entry("..", 1);
	if (!d)
		return;

	struct dirent *de;
	while ((de = readdir(d)) != NULL && entry_count < MAX_ENTRIES) {
		if (de->d_name[0] == '.')
			continue;
		char full[PATH_MAX_LEN + NAME_MAX_LEN];
		size_t blen = strlen(browse_dir);
		if (blen > 0 && browse_dir[blen - 1] == '/')
			snprintf(full, sizeof(full), "%s%s", browse_dir, de->d_name);
		else
			snprintf(full, sizeof(full), "%s/%s", browse_dir, de->d_name);

		struct stat st;
		int is_dir = (stat(full, &st) == 0 && S_ISDIR(st.st_mode));
		if (is_dir || is_supported_rom(de->d_name))
			add_entry(de->d_name, is_dir);
	}
	closedir(d);

	if (entry_count > 1)
		qsort(&entries[1], (size_t)(entry_count - 1), sizeof(entries[0]), entry_cmp);

	if (sel_index >= entry_count) sel_index = entry_count > 0 ? entry_count - 1 : 0;
	if (scroll_top > sel_index) scroll_top = sel_index;
}

static void navigate_up_dir(void)
{
	if (strcmp(browse_dir, "__VOLUMES__") == 0) {
		cur_page = PAGE_MAIN;
		sel_index = 0;
		return;
	}
	if (strcmp(browse_dir, "/") == 0 ||
	    (strlen(browse_dir) >= 2 && browse_dir[strlen(browse_dir) - 2] == ':' &&
	     browse_dir[strlen(browse_dir) - 1] == '/')) {
		strcpy(browse_dir, "__VOLUMES__");
		browser_dirty = 1;
		sel_index = 0;
		scroll_top = 0;
		return;
	}
	char *slash = strrchr(browse_dir, '/');
	if (!slash || slash == browse_dir) {
		strcpy(browse_dir, "/");
	} else if (slash > browse_dir && *(slash - 1) == ':') {
		*(slash + 1) = '\0';
	} else {
		*slash = '\0';
	}
	browser_dirty = 1;
	sel_index = 0;
	scroll_top = 0;
}

/* ---- Helpers ------------------------------------------------------------ */

static int option_bool(const char *name, int def)
{
	const char *v = host_option(name, def ? "1" : "0");
	return strcmp(v, "1") == 0 || strcmp(v, "on") == 0 ||
	       strcmp(v, "true") == 0 || strcmp(v, "yes") == 0;
}

static void toggle_host_bool(const char *name, int def)
{
	host_option_set(name, option_bool(name, def) ? "0" : "1");
}

static void cycle_option(const char *name, const char *def,
                         const char *const *vals, int count, int dir)
{
	const char *cur = host_option(name, def);
	int idx = 0;
	for (int i = 0; i < count; i++) {
		if (strcasecmp(cur, vals[i]) == 0) {
			idx = i;
			break;
		}
	}
	idx = (idx + dir + count) % count;
	host_option_set(name, vals[idx]);
}

/* ---- Lifecycle ---------------------------------------------------------- */

void bm2600_osd_init(void)
{
	osd_open = 0;
	cur_page = PAGE_MAIN;
	sel_index = 0;
	scroll_top = 0;
	status_banner[0] = '\0';
	if (dir_exists("/atari2600/roms"))
		strcpy(browse_dir, "/atari2600/roms");
	else if (dir_exists("/roms"))
		strcpy(browse_dir, "/roms");
	else
		strcpy(browse_dir, "/");
	browser_dirty = 1;
}

void bm2600_osd_open_menu(void)
{
	osd_open = 1;
	cur_page = PAGE_MAIN;
	sel_index = 0;
	status_banner[0] = '\0';
	bm2600_input_flush();
}

void bm2600_osd_open_browser(void)
{
	osd_open = 1;
	cur_page = PAGE_BROWSER;
	sel_index = 0;
	scroll_top = 0;
	browser_dirty = 1;
	status_banner[0] = '\0';
	bm2600_input_flush();
}

void bm2600_osd_close(void)
{
	osd_open = 0;
	status_banner[0] = '\0';
	bm2600_input_flush();
}

int bm2600_osd_is_open(void) { return osd_open; }

static int page_item_count(enum osd_page page)
{
	switch (page) {
	case PAGE_MAIN:       return 11;
	case PAGE_BROWSER:    return entry_count;
	case PAGE_OPTIONS:    return 5;
	case PAGE_VIDEO:      return host_display_resolution_choice() ? 5 : 4;
	case PAGE_AUDIO_CTRL: return 3;
	case PAGE_SYSTEM:     return 3;
	default:              return 0;
	}
}

static void handle_menu_action(int dir)
{
	status_banner[0] = '\0';

	if (cur_page == PAGE_MAIN) {
		switch (sel_index) {
		case 0: /* Resume Game */
			if (bm2600_is_cart_loaded())
				bm2600_osd_close();
			else
				snprintf(status_banner, sizeof(status_banner), "Load a ROM first!");
			break;
		case 1: /* Browse Games */
			cur_page = PAGE_BROWSER;
			sel_index = 0;
			scroll_top = 0;
			browser_dirty = 1;
			break;
		case 2: /* Console Reset (Start) */
			if (bm2600_is_cart_loaded()) {
				bm2600_pulse_console_reset();
				bm2600_osd_close();
			}
			break;
		case 3: /* Console Select */
			if (bm2600_is_cart_loaded()) {
				bm2600_pulse_console_select();
				bm2600_osd_close();
			}
			break;
		case 4: /* Save State Slot */
			if (dir != 0) {
				bm26_cfg.state_slot = (bm26_cfg.state_slot + dir + 10) % 10;
			} else if (bm2600_is_cart_loaded()) {
				if (bm2600_save_state(bm26_cfg.state_slot))
					snprintf(status_banner, sizeof(status_banner), "Saved slot %d", bm26_cfg.state_slot);
				else
					snprintf(status_banner, sizeof(status_banner), "Save failed!");
			}
			break;
		case 5: /* Load State Slot */
			if (dir != 0) {
				bm26_cfg.state_slot = (bm26_cfg.state_slot + dir + 10) % 10;
			} else if (bm2600_is_cart_loaded()) {
				if (bm2600_load_state(bm26_cfg.state_slot)) {
					bm2600_show_toast("State Loaded");
					bm2600_osd_close();
				} else {
					snprintf(status_banner, sizeof(status_banner), "No state in slot %d", bm26_cfg.state_slot);
				}
			}
			break;
		case 6: /* Atari 2600 Switches & Options */
			cur_page = PAGE_OPTIONS;
			sel_index = 0;
			break;
		case 7: /* Video & Display */
			cur_page = PAGE_VIDEO;
			sel_index = 0;
			break;
		case 8: /* Audio & Controls */
			cur_page = PAGE_AUDIO_CTRL;
			sel_index = 0;
			break;
		case 9: /* Save Settings */
			if (bm2600_save_config())
				snprintf(status_banner, sizeof(status_banner), "Saved SD:/bm2600.cfg");
			else
				snprintf(status_banner, sizeof(status_banner), "Failed to save config!");
			break;
		case 10: /* System & Power */
			cur_page = PAGE_SYSTEM;
			sel_index = 0;
			break;
		default:
			break;
		}
		return;
	}

	if (cur_page == PAGE_BROWSER) {
		if (dir != 0 || sel_index < 0 || sel_index >= entry_count)
			return;
		struct browser_entry *e = &entries[sel_index];
		if (e->is_dir == 2) {
			if (strncmp(e->name, "SD:/", 4) == 0)
				snprintf(browse_dir, sizeof(browse_dir), "%s", e->name + 3);
			else
				snprintf(browse_dir, sizeof(browse_dir), "%s", e->name);
			browser_dirty = 1;
			sel_index = 0;
			scroll_top = 0;
		} else if (e->is_dir == 1) {
			if (strcmp(e->name, "..") == 0) {
				navigate_up_dir();
			} else {
				char next[PATH_MAX_LEN];
				size_t blen = strlen(browse_dir);
				if (blen > 0 && browse_dir[blen - 1] == '/')
					snprintf(next, sizeof(next), "%s%s", browse_dir, e->name);
				else
					snprintf(next, sizeof(next), "%s/%s", browse_dir, e->name);
				snprintf(browse_dir, sizeof(browse_dir), "%s", next);
				browser_dirty = 1;
				sel_index = 0;
				scroll_top = 0;
			}
		} else {
			char full[PATH_MAX_LEN + NAME_MAX_LEN];
			size_t blen = strlen(browse_dir);
			if (blen > 0 && browse_dir[blen - 1] == '/')
				snprintf(full, sizeof(full), "%s%s", browse_dir, e->name);
			else
				snprintf(full, sizeof(full), "%s/%s", browse_dir, e->name);
			if (bm2600_load_cart(full))
				bm2600_osd_close();
			else
				snprintf(status_banner, sizeof(status_banner), "Failed to load ROM!");
		}
		return;
	}

	if (cur_page == PAGE_OPTIONS) {
		switch (sel_index) {
		case 0:
			bm26_cfg.palette = !bm26_cfg.palette;
			bm2600_apply_palette();
			bm2600_apply_osd_palette();
			break;
		case 1:
			bm26_cfg.tv_color = !bm26_cfg.tv_color;
			break;
		case 2:
			bm26_cfg.left_diff_b = !bm26_cfg.left_diff_b;
			break;
		case 3:
			bm26_cfg.right_diff_b = !bm26_cfg.right_diff_b;
			break;
		case 4:
			bm26_cfg.swap_ports = !bm26_cfg.swap_ports;
			break;
		}
		return;
	}

	if (cur_page == PAGE_VIDEO) {
		static const char *const vsync_vals[3] = {"auto", "on", "off"};
		static const char *const res_vals[3]   = {"auto", "1280x720", "1920x1080"};
		switch (sel_index) {
		case 0: toggle_host_bool("crt_shader", 0); break;
		case 1: toggle_host_bool("smooth", 0); break;
		case 2: toggle_host_bool("crt_curvature", 0); break;
		case 3: cycle_option("vsync", "auto", vsync_vals, 3, dir ? dir : 1); break;
		case 4: cycle_option("resolution", "auto", res_vals, 3, dir ? dir : 1); break;
		}
		snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
		return;
	}

	if (cur_page == PAGE_AUDIO_CTRL) {
		static const char *const aud_vals[3] = {"auto", "hdmi", "analog"};
		switch (sel_index) {
		case 0:
			cycle_option("audio_out", "auto", aud_vals, 3, dir ? dir : 1);
			snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
			break;
		case 1: {
			int vol = host_option_int("volume", 100);
			vol += (dir < 0) ? -10 : 10;
			if (vol > 100) vol = 0;
			if (vol < 0) vol = 100;
			char vbuf[16];
			snprintf(vbuf, sizeof(vbuf), "%d", vol);
			host_option_set("volume", vbuf);
			snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
			break;
		}
		case 2:
			toggle_host_bool("gpio_joysticks", 0);
			snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
			break;
		}
		return;
	}

	if (cur_page == PAGE_SYSTEM) {
		switch (sel_index) {
		case 0: {
			int dst = (host_log_destination() + (dir < 0 ? 2 : 1)) % 3;
			host_set_log_destination(dst);
			static const char *const names[3] = {"off", "uart", "file"};
			host_option_set("enable_logging", names[dst]);
			break;
		}
		case 1:
			bm2600_save_config();
			host_reboot();
			break;
		case 2:
			bm2600_save_config();
			host_power_off();
			break;
		}
	}
}

void bm2600_osd_handle_nav(enum bm2600_nav nav)
{
	if (!osd_open)
		return;
	if (cur_page == PAGE_BROWSER && browser_dirty)
		scan_directory();

	int count = page_item_count(cur_page);
	switch (nav) {
	case BM26_NAV_UP:
		if (count > 0)
			sel_index = (sel_index + count - 1) % count;
		break;
	case BM26_NAV_DOWN:
		if (count > 0)
			sel_index = (sel_index + 1) % count;
		break;
	case BM26_NAV_PGUP:
		if (cur_page == PAGE_BROWSER && count > 0) {
			sel_index -= 10;
			if (sel_index < 0) sel_index = 0;
		}
		break;
	case BM26_NAV_PGDN:
		if (cur_page == PAGE_BROWSER && count > 0) {
			sel_index += 10;
			if (sel_index >= count) sel_index = count - 1;
		}
		break;
	case BM26_NAV_LEFT:
		handle_menu_action(-1);
		break;
	case BM26_NAV_RIGHT:
		handle_menu_action(1);
		break;
	case BM26_NAV_OK:
		handle_menu_action(0);
		break;
	case BM26_NAV_BACK:
		if (cur_page == PAGE_BROWSER) {
			navigate_up_dir();
		} else if (cur_page != PAGE_MAIN) {
			cur_page = PAGE_MAIN;
			sel_index = 0;
			status_banner[0] = '\0';
		} else if (bm2600_is_cart_loaded()) {
			bm2600_osd_close();
		}
		break;
	case BM26_NAV_MENU:
		if (bm2600_is_cart_loaded())
			bm2600_osd_close();
		else if (cur_page != PAGE_MAIN) {
			cur_page = PAGE_MAIN;
			sel_index = 0;
		}
		break;
	default:
		break;
	}
}

/* ---- Drawing primitives ------------------------------------------------- */

static void fill_rect(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                      int x, int y, int w, int h, uint8_t col)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > vw) w = vw - x;
	if (y + h > vh) h = vh - y;
	if (w <= 0 || h <= 0)
		return;
	for (int iy = 0; iy < h; iy++)
		memset(fb + (vy + y + iy) * pitch + (vx + x), col, (size_t)w);
}

static void draw_char(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                      int x, int y, char c, uint8_t fg, int bg)
{
	if ((unsigned char)c < 32 || (unsigned char)c > 126)
		c = '?';
	const uint8_t *g = font8x8[(unsigned char)c - 32];
	for (int r = 0; r < 8; r++) {
		int py = y + r;
		if (py < 0 || py >= vh)
			continue;
		uint8_t bits = g[r];
		uint8_t *row = fb + (vy + py) * pitch + vx;
		for (int col = 0; col < 8; col++) {
			int px = x + col;
			if (px < 0 || px >= vw)
				continue;
			if (bits & (0x80u >> col))
				row[px] = fg;
			else if (bg >= 0)
				row[px] = (uint8_t)bg;
		}
	}
}

static void draw_str(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                     int x, int y, const char *s, uint8_t fg, int bg, int max_chars)
{
	int n = 0;
	while (*s && (max_chars <= 0 || n < max_chars)) {
		draw_char(fb, pitch, vx, vy, vw, vh, x + n * 8, y, *s++, fg, bg);
		n++;
	}
}

static void render_header(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                          const char *title)
{
	fill_rect(fb, pitch, vx, vy, vw, vh, 0, 0, vw, vh, BM26_COL_BG);
	fill_rect(fb, pitch, vx, vy, vw, vh, 6, 6, vw - 12, vh - 12, BM26_COL_PANEL);
	fill_rect(fb, pitch, vx, vy, vw, vh, 6, 6, vw - 12, 18, BM26_COL_HEADER);
	draw_str(fb, pitch, vx, vy, vw, vh, 12, 11, title, BM26_COL_TEXT, -1, 36);
}

static void render_footer(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                          const char *hint)
{
	if (status_banner[0] != '\0')
		draw_str(fb, pitch, vx, vy, vw, vh, 12, vh - 24, status_banner, BM26_COL_ACCENT, -1, 37);
	draw_str(fb, pitch, vx, vy, vw, vh, 12, vh - 14, hint, BM26_COL_MUTED, -1, 37);
}

static void render_row(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                       int y, int selected, const char *label, const char *val)
{
	if (selected)
		fill_rect(fb, pitch, vx, vy, vw, vh, 10, y - 2, vw - 20, 12, BM26_COL_SEL_BG);
	draw_str(fb, pitch, vx, vy, vw, vh, 14, y, label,
	         selected ? BM26_COL_ACCENT : BM26_COL_TEXT, -1, 24);
	if (val && val[0]) {
		int len = (int)strlen(val);
		if (len > 15) len = 15;
		draw_str(fb, pitch, vx, vy, vw, vh, vw - 14 - len * 8, y, val,
		         selected ? BM26_COL_TEXT : BM26_COL_MUTED, -1, 15);
	}
}

void bm2600_osd_render(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh)
{
	if (cur_page == PAGE_BROWSER && browser_dirty)
		scan_directory();

	char buf[64];

	if (cur_page == PAGE_MAIN) {
		render_header(fb, pitch, vx, vy, vw, vh, "BM2600  ATARI 2600 (STELLA)");
		snprintf(buf, sizeof(buf), "Cart: %s", bm2600_cart_name());
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 27, buf, BM26_COL_MUTED, -1, 37);

		char sslot[16];
		snprintf(sslot, sizeof(sslot), "< Slot %d >", bm26_cfg.state_slot);
		const char *items[11] = {
			"Resume Game",
			"Browse Games (/atari2600/roms)",
			"Console Reset (Start Game)",
			"Console Select (Game Mode)",
			"Save State",
			"Load State",
			"Switches & Palette",
			"Video & Display",
			"Audio & Controls",
			"Save Settings",
			"System / Reboot / Power Off"
		};
		for (int i = 0; i < 11; i++) {
			const char *val = (i == 4 || i == 5) ? sslot : "";
			render_row(fb, pitch, vx, vy, vw, vh, 42 + i * 14, sel_index == i, items[i], val);
		}
		render_footer(fb, pitch, vx, vy, vw, vh, "Enter/A: Select   F1/Esc: Resume");
		return;
	}

	if (cur_page == PAGE_BROWSER) {
		render_header(fb, pitch, vx, vy, vw, vh, "ATARI 2600 ROM BROWSER");
		const char *dlabel = (strcmp(browse_dir, "__VOLUMES__") == 0) ? "Select Drive:" : browse_dir;
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 27, dlabel, BM26_COL_ACCENT, -1, 37);

		int visible = 13;
		if (sel_index < scroll_top) scroll_top = sel_index;
		if (sel_index >= scroll_top + visible) scroll_top = sel_index - visible + 1;

		if (entry_count == 0) {
			draw_str(fb, pitch, vx, vy, vw, vh, 16, 60, "No .a26 / .bin / .rom / .zip found.", BM26_COL_MUTED, -1, 36);
		} else {
			for (int i = 0; i < visible && scroll_top + i < entry_count; i++) {
				int idx = scroll_top + i;
				int y = 42 + i * 13;
				int sel = (idx == sel_index);
				if (sel)
					fill_rect(fb, pitch, vx, vy, vw, vh, 10, y - 2, vw - 20, 12, BM26_COL_SEL_BG);
				if (entries[idx].is_dir) {
					snprintf(buf, sizeof(buf), "[%s]", entries[idx].name);
					draw_str(fb, pitch, vx, vy, vw, vh, 14, y, buf,
					         sel ? BM26_COL_ACCENT : BM26_COL_OK, -1, 36);
				} else {
					draw_str(fb, pitch, vx, vy, vw, vh, 14, y, entries[idx].name,
					         sel ? BM26_COL_ACCENT : BM26_COL_TEXT, -1, 36);
				}
			}
		}
		render_footer(fb, pitch, vx, vy, vw, vh, "A/Enter: Load  B/Bksp: Up  F1: Menu");
		return;
	}

	if (cur_page == PAGE_OPTIONS) {
		render_header(fb, pitch, vx, vy, vw, vh, "ATARI 2600 SWITCHES & PALETTE");
		int y = 38;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Color Palette", bm26_cfg.palette ? "Z26" : "Standard");
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "TV Type (F4)", bm26_cfg.tv_color ? "Color" : "B&W");
		render_row(fb, pitch, vx, vy, vw, vh, y + 32, sel_index == 2, "Left Diff (F5)", bm26_cfg.left_diff_b ? "B (Novice)" : "A (Pro)");
		render_row(fb, pitch, vx, vy, vw, vh, y + 48, sel_index == 3, "Right Diff (F6)", bm26_cfg.right_diff_b ? "B (Novice)" : "A (Pro)");
		render_row(fb, pitch, vx, vy, vw, vh, y + 64, sel_index == 4, "Swap P1/P2 Ports", bm26_cfg.swap_ports ? "On" : "Off");
		if (bm2600_is_cart_loaded())
			draw_str(fb, pitch, vx, vy, vw, vh, 12, 138, bm2600_cart_info(), BM26_COL_MUTED, -1, 37);
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right/Enter: Change  B: Back");
		return;
	}

	if (cur_page == PAGE_VIDEO) {
		render_header(fb, pitch, vx, vy, vw, vh, "VIDEO & DISPLAY");
		int y = 38;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "CRT Shader*", option_bool("crt_shader", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "Smooth Scaling*", option_bool("smooth", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 32, sel_index == 2, "CRT Curvature*", option_bool("crt_curvature", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 48, sel_index == 3, "VSync Lock*", host_option("vsync", "auto"));
		if (host_display_resolution_choice())
			render_row(fb, pitch, vx, vy, vw, vh, y + 64, sel_index == 4, "Pi 5 Resolution*", host_option("resolution", "auto"));
		snprintf(buf, sizeof(buf), "Out: %.2fHz  2600: %.2fHz (%s)",
		         bm2600_display_hz(), bm2600_target_fps(),
		         bm2600_vsync_locked() ? "LOCK" : "TMR");
		draw_str(fb, pitch, vx, vy, vw, vh, 12, vh - 36, buf, BM26_COL_MUTED, -1, 37);
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right: Change  *Needs Reboot");
		return;
	}

	if (cur_page == PAGE_AUDIO_CTRL) {
		char vbuf[16];
		snprintf(vbuf, sizeof(vbuf), "%d%%", host_option_int("volume", 100));
		render_header(fb, pitch, vx, vy, vw, vh, "AUDIO & CONTROLS");
		int y = 38;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Audio Output*", host_option("audio_out", "auto"));
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "Volume*", vbuf);
		render_row(fb, pitch, vx, vy, vw, vh, y + 32, sel_index == 2, "GPIO Joysticks*", option_bool("gpio_joysticks", 0) ? "On" : "Off");
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 114, "Pad: A/B=Fire Start=Reset Sel=Select", BM26_COL_MUTED, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 128, "Select+Start: Menu  Sel+R/L: Save/Ld", BM26_COL_MUTED, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 142, "Mouse: Paddles  F2=Reset F3=Select", BM26_COL_MUTED, -1, 37);
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right: Change  *Needs Reboot");
		return;
	}

	if (cur_page == PAGE_SYSTEM) {
		static const char *const log_names[3] = {"Off", "UART", "File"};
		int dst = host_log_destination();
		if (dst < 0 || dst > 2) dst = 0;

		render_header(fb, pitch, vx, vy, vw, vh, "SYSTEM & ABOUT");
		int y = 38;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Logging", log_names[dst]);
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "Reboot to Boot Menu", "");
		render_row(fb, pitch, vx, vy, vw, vh, y + 32, sel_index == 2, "Shut Down Raspberry Pi", "");

		draw_str(fb, pitch, vx, vy, vw, vh, 12, 118, "BM2600 v" BM7800_VERSION " (" BM7800_GIT ")", BM26_COL_ACCENT, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 132, "Atari 2600 VCS (Stella Core, GPL-2)", BM26_COL_MUTED, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 146, host_model_name(), BM26_COL_MUTED, -1, 37);
		render_footer(fb, pitch, vx, vy, vw, vh, "Enter/A: Confirm   B/Esc: Back");
	}
}

void bm2600_osd_draw_toast(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                           const char *msg)
{
	if (!msg || !msg[0])
		return;
	int len = (int)strlen(msg);
	if (len > 34) len = 34;
	int box_w = len * 8 + 12;
	int bx = (vw - box_w) / 2;
	int by = vh - 20;
	/* Use TIA palette indices 0x00 (black) and 0x0E (white) so game colors stay intact. */
	fill_rect(fb, pitch, vx, vy, vw, vh, bx, by, box_w, 14, 0x00);
	draw_str(fb, pitch, vx, vy, vw, vh, bx + 6, by + 3, msg, 0x0E, -1, len);
}
