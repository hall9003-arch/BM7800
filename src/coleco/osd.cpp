/*
 * osd.cpp - on-screen menu, cartridge browser, and virtual keypad for BMColeco.
 *
 * BMColeco - A bare metal ColecoVision emulator for Raspberry Pi 4 and 5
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

#include "osd.h"
#include "bmcoleco.h"
#include "../host.h"
#include "definitions.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

/* Embedded 8x8 ASCII bitmap font (ASCII 32..126) */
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

static void draw_rect(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                      int x, int y, int w, int h, uint8_t col)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > vw) w = vw - x;
	if (y + h > vh) h = vh - y;
	if (w <= 0 || h <= 0)
		return;
	for (int iy = 0; iy < h; iy++) {
		uint8_t *row = fb + (vy + y + iy) * pitch + (vx + x);
		memset(row, col, (size_t)w);
	}
}

static void draw_char(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                      int x, int y, char c, uint8_t fg, int bg)
{
	if ((unsigned char)c < 32 || (unsigned char)c > 126)
		c = '?';
	const uint8_t *glyph = font8x8[(unsigned char)c - 32];
	for (int row = 0; row < 8; row++) {
		int py = y + row;
		if (py < 0 || py >= vh)
			continue;
		uint8_t bits = glyph[row];
		uint8_t *dst = fb + (vy + py) * pitch + vx;
		for (int col = 0; col < 8; col++) {
			int px = x + col;
			if (px < 0 || px >= vw)
				continue;
			if (bits & (0x80u >> col))
				dst[px] = fg;
			else if (bg >= 0)
				dst[px] = (uint8_t)bg;
		}
	}
}

static void draw_str(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                     int x, int y, const char *s, uint8_t fg, int bg, int max_chars)
{
	int i = 0;
	while (*s && (max_chars <= 0 || i < max_chars)) {
		draw_char(fb, pitch, vx, vy, vw, vh, x + i * 8, y, *s++, fg, bg);
		i++;
	}
}

enum osd_page {
	PAGE_MAIN = 0,
	PAGE_BROWSER,
	PAGE_KEYPAD,
	PAGE_VIDEO,
	PAGE_AUDIO_CTRL,
	PAGE_SYSTEM
};

static int osd_open = 0;
static enum osd_page cur_page = PAGE_MAIN;
static int sel_index = 0;
static char osd_notice[64] = "";

/* Virtual Keypad grid (3 columns x 4 rows) */
static int kpad_col = 0;
static int kpad_row = 0;
static const char *const kpad_labels[4][3] = {
	{" 1 ", " 2 ", " 3 "},
	{" 4 ", " 5 ", " 6 "},
	{" 7 ", " 8 ", " 9 "},
	{" * ", " 0 ", " # "}
};
static const int kpad_keys[4][3] = {
	{Keypad_1, Keypad_2, Keypad_3},
	{Keypad_4, Keypad_5, Keypad_6},
	{Keypad_7, Keypad_8, Keypad_9},
	{Keypad_Asterisk, Keypad_0, Keypad_Hash}
};

/* File browser state */
#define BROWSER_MAX_ENTRIES 512
#define BROWSER_NAME_MAX    96
#define BROWSER_PATH_MAX    256
#define BROWSER_VISIBLE     19
#define DRIVES_SENTINEL     "<drives>"

struct browser_entry {
	char name[BROWSER_NAME_MAX];
	int is_dir;
	int is_drive;
};

static char browser_dir[BROWSER_PATH_MAX] = "/coleco/roms";
static struct browser_entry browser_entries[BROWSER_MAX_ENTRIES];
static int browser_count = 0;
static int browser_sel = 0;
static int browser_scroll = 0;

int bmcoleco_is_rom_filename(const char *name)
{
	if (!name)
		return 0;
	const char *dot = strrchr(name, '.');
	if (!dot)
		return 0;
	return strcasecmp(dot, ".col") == 0 ||
	       strcasecmp(dot, ".cv") == 0 ||
	       strcasecmp(dot, ".rom") == 0 ||
	       strcasecmp(dot, ".bin") == 0 ||
	       strcasecmp(dot, ".zip") == 0;
}

static int any_usb_stick(void)
{
	for (int i = 0; i < HOST_USB_STICKS; i++)
		if (host_usb_stick(i) != 0)
			return 1;
	return 0;
}

static int is_volume_root(const char *dir)
{
	const char *p = strchr(dir, ':');
	p = p ? p + 1 : dir;
	while (*p == '/')
		p++;
	return *p == '\0';
}

static int cmp_entries(const void *a, const void *b)
{
	const struct browser_entry *ea = (const struct browser_entry *)a;
	const struct browser_entry *eb = (const struct browser_entry *)b;
	if (ea->is_dir != eb->is_dir)
		return eb->is_dir - ea->is_dir;
	return strcasecmp(ea->name, eb->name);
}

static void browser_scan(void)
{
	int sort_start = 0;
	browser_count = 0;
	browser_sel = 0;
	browser_scroll = 0;

	if (strcmp(browser_dir, DRIVES_SENTINEL) == 0) {
		snprintf(browser_entries[browser_count].name, BROWSER_NAME_MAX, "SD:/");
		browser_entries[browser_count].is_dir = 1;
		browser_entries[browser_count].is_drive = 1;
		browser_count++;
		for (int i = 0; i < HOST_USB_STICKS; i++) {
			if (host_usb_stick(i) != 0 && browser_count < BROWSER_MAX_ENTRIES) {
				snprintf(browser_entries[browser_count].name, BROWSER_NAME_MAX,
				         "%s", host_usb_root(i));
				browser_entries[browser_count].is_dir = 1;
				browser_entries[browser_count].is_drive = 1;
				browser_count++;
			}
		}
		return;
	}

	if (any_usb_stick()) {
		snprintf(browser_entries[browser_count].name, BROWSER_NAME_MAX, "[Drives]");
		browser_entries[browser_count].is_dir = 1;
		browser_entries[browser_count].is_drive = 1;
		browser_count++;
		sort_start++;
	}

	if (!is_volume_root(browser_dir)) {
		snprintf(browser_entries[browser_count].name, BROWSER_NAME_MAX, "..");
		browser_entries[browser_count].is_dir = 1;
		browser_entries[browser_count].is_drive = 0;
		browser_count++;
		sort_start++;
	}

	DIR *dp = opendir(browser_dir);
	if (!dp && strcmp(browser_dir, "/coleco/roms") == 0) {
		strcpy(browser_dir, "/coleco");
		dp = opendir(browser_dir);
	}
	if (!dp && strcmp(browser_dir, "/coleco") == 0) {
		strcpy(browser_dir, "/");
		dp = opendir(browser_dir);
	}
	if (!dp)
		return;

	struct dirent *de;
	while ((de = readdir(dp)) != NULL && browser_count < BROWSER_MAX_ENTRIES) {
		char full[BROWSER_PATH_MAX + 260];
		struct stat st;
		int is_dir = 0;

		if (de->d_name[0] == '.')
			continue;

		if (browser_dir[strlen(browser_dir) - 1] == '/')
			snprintf(full, sizeof(full), "%s%s", browser_dir, de->d_name);
		else
			snprintf(full, sizeof(full), "%s/%s", browser_dir, de->d_name);

		if (stat(full, &st) == 0 && S_ISDIR(st.st_mode))
			is_dir = 1;

		if (!is_dir && !bmcoleco_is_rom_filename(de->d_name))
			continue;

		snprintf(browser_entries[browser_count].name, BROWSER_NAME_MAX, "%.*s",
		         BROWSER_NAME_MAX - 1, de->d_name);
		browser_entries[browser_count].is_dir = is_dir;
		browser_entries[browser_count].is_drive = 0;
		browser_count++;
	}
	closedir(dp);

	if (browser_count > sort_start + 1) {
		qsort(&browser_entries[sort_start],
		      (size_t)(browser_count - sort_start),
		      sizeof(struct browser_entry), cmp_entries);
	}
}

static void browser_go_parent(void)
{
	if (strcmp(browser_dir, DRIVES_SENTINEL) == 0)
		return;
	if (is_volume_root(browser_dir)) {
		if (any_usb_stick()) {
			strcpy(browser_dir, DRIVES_SENTINEL);
			browser_scan();
		}
		return;
	}
	size_t len = strlen(browser_dir);
	while (len > 1 && browser_dir[len - 1] == '/')
		browser_dir[--len] = '\0';
	char *slash = strrchr(browser_dir, '/');
	if (!slash) {
		strcpy(browser_dir, "/");
	} else if (slash == browser_dir) {
		browser_dir[1] = '\0';
	} else if (slash > browser_dir && slash[-1] == ':') {
		slash[1] = '\0';
	} else {
		*slash = '\0';
	}
	browser_scan();
}

static void cycle_option_list(const char *key, const char *const *vals, int count, int dir)
{
	const char *cur = host_option(key, vals[0]);
	int idx = 0;
	for (int i = 0; i < count; i++) {
		if (strcmp(cur, vals[i]) == 0) {
			idx = i;
			break;
		}
	}
	idx = (idx + dir + count) % count;
	host_option_set(key, vals[idx]);
}

static int option_bool(const char *key, int def)
{
	const char *v = host_option(key, def ? "1" : "0");
	return strcmp(v, "1") == 0 || strcmp(v, "on") == 0 ||
	       strcmp(v, "true") == 0 || strcmp(v, "yes") == 0;
}

static void toggle_option_bool(const char *key, int def)
{
	host_option_set(key, option_bool(key, def) ? "0" : "1");
}

void bmcoleco_osd_init(void)
{
	osd_open = 0;
	cur_page = PAGE_MAIN;
	sel_index = 0;
	osd_notice[0] = '\0';
}

int bmcoleco_osd_is_open(void)
{
	return osd_open;
}

void bmcoleco_osd_open_menu(void)
{
	osd_open = 1;
	cur_page = PAGE_MAIN;
	sel_index = bmcoleco_is_cart_loaded() ? 0 : 1;
	osd_notice[0] = '\0';
	bmcoleco_input_flush();
}

void bmcoleco_osd_open_browser(void)
{
	osd_open = 1;
	cur_page = PAGE_BROWSER;
	osd_notice[0] = '\0';
	browser_scan();
	bmcoleco_input_flush();
}

void bmcoleco_osd_open_keypad(void)
{
	if (!bmcoleco_is_cart_loaded()) {
		bmcoleco_osd_open_menu();
		return;
	}
	osd_open = 1;
	cur_page = PAGE_KEYPAD;
	osd_notice[0] = '\0';
	bmcoleco_input_flush();
}

void bmcoleco_osd_close(void)
{
	if (!bmcoleco_is_cart_loaded())
		return;
	osd_open = 0;
	osd_notice[0] = '\0';
	bmcoleco_input_flush();
}

static int page_item_count(enum osd_page page)
{
	switch (page) {
	case PAGE_MAIN:       return 11;
	case PAGE_VIDEO:      return 10;
	case PAGE_AUDIO_CTRL: return 5;
	case PAGE_SYSTEM:     return 2;
	default:              return 0;
	}
}

static void handle_keypad_nav(enum bmcoleco_nav nav)
{
	switch (nav) {
	case BMC_NAV_UP:    kpad_row = (kpad_row + 3) % 4; break;
	case BMC_NAV_DOWN:  kpad_row = (kpad_row + 1) % 4; break;
	case BMC_NAV_LEFT:  kpad_col = (kpad_col + 2) % 3; break;
	case BMC_NAV_RIGHT: kpad_col = (kpad_col + 1) % 3; break;
	case BMC_NAV_OK:
		bmcoleco_pulse_keypad(kpad_keys[kpad_row][kpad_col]);
		bmcoleco_osd_close();
		break;
	case BMC_NAV_BACK:
		cur_page = PAGE_MAIN;
		sel_index = 2;
		break;
	case BMC_NAV_MENU:
		bmcoleco_osd_close();
		break;
	default:
		break;
	}
}

static void handle_browser_nav(enum bmcoleco_nav nav)
{
	if (nav == BMC_NAV_MENU) {
		if (bmcoleco_is_cart_loaded())
			bmcoleco_osd_close();
		else {
			cur_page = PAGE_MAIN;
			sel_index = 1;
		}
		return;
	}
	if (nav == BMC_NAV_BACK) {
		if (!is_volume_root(browser_dir) && strcmp(browser_dir, DRIVES_SENTINEL) != 0)
			browser_go_parent();
		else {
			cur_page = PAGE_MAIN;
			sel_index = 1;
		}
		return;
	}
	if (browser_count == 0)
		return;

	switch (nav) {
	case BMC_NAV_UP:
		browser_sel = (browser_sel - 1 + browser_count) % browser_count;
		break;
	case BMC_NAV_DOWN:
		browser_sel = (browser_sel + 1) % browser_count;
		break;
	case BMC_NAV_PGUP:
	case BMC_NAV_LEFT:
		browser_sel -= 10;
		if (browser_sel < 0) browser_sel = 0;
		break;
	case BMC_NAV_PGDN:
	case BMC_NAV_RIGHT:
		browser_sel += 10;
		if (browser_sel >= browser_count) browser_sel = browser_count - 1;
		break;
	case BMC_NAV_OK: {
		const struct browser_entry *e = &browser_entries[browser_sel];
		if (e->is_drive) {
			if (strcmp(e->name, "[Drives]") == 0)
				strcpy(browser_dir, DRIVES_SENTINEL);
			else if (strcmp(e->name, "SD:/") == 0)
				strcpy(browser_dir, "/");
			else
				snprintf(browser_dir, sizeof(browser_dir), "%s", e->name);
			browser_scan();
		} else if (e->is_dir) {
			if (strcmp(e->name, "..") == 0) {
				browser_go_parent();
			} else {
				char next[BROWSER_PATH_MAX + BROWSER_NAME_MAX + 2];
				if (browser_dir[strlen(browser_dir) - 1] == '/')
					snprintf(next, sizeof(next), "%s%s", browser_dir, e->name);
				else
					snprintf(next, sizeof(next), "%s/%s", browser_dir, e->name);
				snprintf(browser_dir, sizeof(browser_dir), "%.*s",
				         BROWSER_PATH_MAX - 1, next);
				browser_scan();
			}
		} else {
			char full[BROWSER_PATH_MAX + BROWSER_NAME_MAX];
			if (browser_dir[strlen(browser_dir) - 1] == '/')
				snprintf(full, sizeof(full), "%s%s", browser_dir, e->name);
			else
				snprintf(full, sizeof(full), "%s/%s", browser_dir, e->name);
			if (bmcoleco_load_cart(full)) {
				osd_open = 0;
				bmcoleco_input_flush();
			} else if (!bmcoleco_is_bios_loaded()) {
				snprintf(osd_notice, sizeof(osd_notice), "Missing /coleco/bios/coleco.rom!");
			} else {
				snprintf(osd_notice, sizeof(osd_notice), "Failed to load ROM!");
			}
		}
		break;
	}
	default:
		break;
	}

	if (browser_sel < browser_scroll)
		browser_scroll = browser_sel;
	else if (browser_sel >= browser_scroll + BROWSER_VISIBLE)
		browser_scroll = browser_sel - BROWSER_VISIBLE + 1;
}

static void handle_menu_action(int dir)
{
	osd_notice[0] = '\0';

	switch (cur_page) {
	case PAGE_MAIN:
		switch (sel_index) {
		case 0:
			if (dir == 0 && bmcoleco_is_cart_loaded())
				bmcoleco_osd_close();
			break;
		case 1:
			if (dir == 0) {
				cur_page = PAGE_BROWSER;
				browser_scan();
			}
			break;
		case 2:
			if (dir == 0 && bmcoleco_is_cart_loaded())
				cur_page = PAGE_KEYPAD;
			break;
		case 3:
			if (dir != 0)
				bmc_cfg.state_slot = (bmc_cfg.state_slot + dir + 10) % 10;
			else if (bmcoleco_is_cart_loaded()) {
				if (bmcoleco_save_state(bmc_cfg.state_slot))
					snprintf(osd_notice, sizeof(osd_notice), "Saved Slot %d", bmc_cfg.state_slot);
				else
					snprintf(osd_notice, sizeof(osd_notice), "Save Failed!");
			}
			break;
		case 4:
			if (dir != 0)
				bmc_cfg.state_slot = (bmc_cfg.state_slot + dir + 10) % 10;
			else if (bmcoleco_is_cart_loaded()) {
				if (bmcoleco_load_state(bmc_cfg.state_slot)) {
					bmcoleco_osd_close();
					bmcoleco_show_toast("State Loaded");
				} else {
					snprintf(osd_notice, sizeof(osd_notice), "No State in Slot %d", bmc_cfg.state_slot);
				}
			}
			break;
		case 5:
			if (dir == 0 && bmcoleco_is_cart_loaded()) {
				bmcoleco_reset_cart();
				bmcoleco_osd_close();
				bmcoleco_show_toast("Console Reset");
			}
			break;
		case 6: if (dir == 0) { cur_page = PAGE_VIDEO; sel_index = 0; } break;
		case 7: if (dir == 0) { cur_page = PAGE_AUDIO_CTRL; sel_index = 0; } break;
		case 8: if (dir == 0) { cur_page = PAGE_SYSTEM; sel_index = 0; } break;
		case 9: if (dir == 0) { bmcoleco_save_config(); host_reboot(); } break;
		case 10: if (dir == 0) { bmcoleco_save_config(); host_power_off(); } break;
		}
		break;

	case PAGE_VIDEO: {
		int step = dir == 0 ? 1 : dir;
		switch (sel_index) {
		case 0:
			bmc_cfg.region = (bmc_cfg.region + step + 3) % 3;
			if (bmcoleco_is_cart_loaded()) {
				bmcoleco_reset_cart();
				bmcoleco_apply_video();
			}
			break;
		case 1:
			bmc_cfg.palette = !bmc_cfg.palette;
			bmcoleco_apply_palette();
			break;
		case 2:
			bmc_cfg.overscan = (bmc_cfg.overscan + step + 3) % 3;
			bmcoleco_apply_video();
			break;
		case 3:
			bmc_cfg.no_sprite_limit = !bmc_cfg.no_sprite_limit;
			bmcoleco_apply_video();
			break;
		case 4: {
			static const char *const res[] = {"auto", "1920x1080", "1280x720"};
			cycle_option_list("resolution", res, 3, step);
			bmcoleco_apply_video();
			break;
		}
		case 5: {
			static const char *const vs[] = {"auto", "on", "off"};
			cycle_option_list("vsync", vs, 3, step);
			bmcoleco_apply_video();
			break;
		}
		case 6:
			toggle_option_bool("crt_shader", 0);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		case 7:
			toggle_option_bool("smooth", 0);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		case 8:
			toggle_option_bool("crt_curvature", 0);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		case 9: {
			static const char *const drv[] = {"kms", "hvs", "firmware"};
			cycle_option_list("video_driver", drv, 3, step);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		}
		}
		break;
	}

	case PAGE_AUDIO_CTRL: {
		int step = dir == 0 ? 1 : dir;
		switch (sel_index) {
		case 0: {
			static const char *const ao[] = {"auto", "hdmi", "headphones"};
			cycle_option_list("audio_out", ao, 3, step);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		}
		case 1: {
			int vol = host_option_int("volume", 100);
			char buf[8];
			vol += step * 10;
			if (vol > 100) vol = 0;
			if (vol < 0) vol = 100;
			snprintf(buf, sizeof(buf), "%d", vol);
			host_option_set("volume", buf);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		}
		case 2: bmc_cfg.swap_buttons = !bmc_cfg.swap_buttons; break;
		case 3: bmc_cfg.swap_ports = !bmc_cfg.swap_ports; break;
		case 4:
			toggle_option_bool("gpio_joysticks", 0);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		}
		break;
	}

	case PAGE_SYSTEM: {
		int step = dir == 0 ? 1 : dir;
		switch (sel_index) {
		case 0: {
			int dst = (host_log_destination() + step + 3) % 3;
			if (host_set_log_destination(dst)) {
				static const char *const names[3] = {"off", "uart", "file"};
				host_option_set("enable_logging", names[dst]);
			} else {
				snprintf(osd_notice, sizeof(osd_notice), "Cannot open /bmcoleco.log");
			}
			break;
		}
		case 1:
			if (dir == 0) {
				if (bmcoleco_save_config())
					snprintf(osd_notice, sizeof(osd_notice), "Saved SD:/bmcoleco.cfg");
				else
					snprintf(osd_notice, sizeof(osd_notice), "Failed to save config!");
			}
			break;
		}
		break;
	}

	default:
		break;
	}
}

void bmcoleco_osd_handle_nav(enum bmcoleco_nav nav)
{
	if (!osd_open || nav == BMC_NAV_NONE)
		return;

	if (cur_page == PAGE_BROWSER) {
		handle_browser_nav(nav);
		return;
	}
	if (cur_page == PAGE_KEYPAD) {
		handle_keypad_nav(nav);
		return;
	}

	int count = page_item_count(cur_page);
	switch (nav) {
	case BMC_NAV_UP:    sel_index = (sel_index - 1 + count) % count; break;
	case BMC_NAV_DOWN:  sel_index = (sel_index + 1) % count; break;
	case BMC_NAV_LEFT:  handle_menu_action(-1); break;
	case BMC_NAV_RIGHT: handle_menu_action(1); break;
	case BMC_NAV_OK:    handle_menu_action(0); break;
	case BMC_NAV_BACK:
		if (cur_page != PAGE_MAIN) {
			cur_page = PAGE_MAIN;
			sel_index = 0;
			osd_notice[0] = '\0';
		} else {
			bmcoleco_osd_close();
		}
		break;
	case BMC_NAV_MENU:
		bmcoleco_osd_close();
		break;
	default:
		break;
	}
}

static void render_header(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                          const char *title)
{
	draw_rect(fb, pitch, vx, vy, vw, vh, 0, 0, vw, vh, BMC_COL_BG);
	draw_rect(fb, pitch, vx, vy, vw, vh, 4, 4, vw - 8, vh - 8, BMC_COL_PANEL);
	draw_rect(fb, pitch, vx, vy, vw, vh, 4, 4, vw - 8, 16, BMC_COL_HEADER);
	draw_str(fb, pitch, vx, vy, vw, vh, 10, 8, title, BMC_COL_TEXT, -1, (vw - 20) / 8);
}

static void render_row(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                       int row_y, int selected, const char *label, const char *val)
{
	int max_cols = (vw - 24) / 8;
	if (selected)
		draw_rect(fb, pitch, vx, vy, vw, vh, 8, row_y - 1, vw - 16, 11, BMC_COL_SEL_BG);
	draw_str(fb, pitch, vx, vy, vw, vh, 12, row_y, label,
	         selected ? BMC_COL_ACCENT : BMC_COL_TEXT, -1, max_cols);
	if (val && *val) {
		int vlen = (int)strlen(val);
		int x = vw - 12 - vlen * 8;
		if (x < 140) x = 140;
		draw_str(fb, pitch, vx, vy, vw, vh, x, row_y, val,
		         selected ? BMC_COL_TEXT : BMC_COL_MUTED, -1, (vw - 12 - x) / 8);
	}
}

static void render_footer(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                          const char *hint)
{
	draw_rect(fb, pitch, vx, vy, vw, vh, 8, vh - 20, vw - 16, 1, BMC_COL_BORDER);
	if (osd_notice[0])
		draw_str(fb, pitch, vx, vy, vw, vh, 10, vh - 16, osd_notice, BMC_COL_OK, -1, (vw - 20) / 8);
	else
		draw_str(fb, pitch, vx, vy, vw, vh, 10, vh - 16, hint, BMC_COL_MUTED, -1, (vw - 20) / 8);
}

void bmcoleco_osd_render(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh)
{
	char buf[96];

	if (cur_page == PAGE_BROWSER) {
		char hdr[64];
		snprintf(hdr, sizeof(hdr), "COLECO ROMs: %.22s", browser_dir);
		render_header(fb, pitch, vx, vy, vw, vh, hdr);

		if (!bmcoleco_is_bios_loaded()) {
			draw_str(fb, pitch, vx, vy, vw, vh, 12, 24,
			         "BIOS MISSING: /coleco/bios/coleco.rom", BMC_COL_WARN, -1, 38);
		}

		int list_y = bmcoleco_is_bios_loaded() ? 24 : 36;
		int visible = (vh - list_y - 24) / 10;
		if (visible < 1) visible = 1;
		if (visible > BROWSER_VISIBLE) visible = BROWSER_VISIBLE;

		if (browser_count == 0) {
			draw_str(fb, pitch, vx, vy, vw, vh, 12, list_y + 10,
			         "No .col/.cv/.rom/.bin/.zip found.", BMC_COL_MUTED, -1, 36);
			draw_str(fb, pitch, vx, vy, vw, vh, 12, list_y + 24,
			         "Put games in SD:/coleco/roms/", BMC_COL_MUTED, -1, 36);
		} else {
			for (int i = 0; i < visible && (browser_scroll + i) < browser_count; i++) {
				int idx = browser_scroll + i;
				const struct browser_entry *e = &browser_entries[idx];
				char line[48];
				if (e->is_drive)
					snprintf(line, sizeof(line), "%s", e->name);
				else if (e->is_dir)
					snprintf(line, sizeof(line), "[%s]", e->name);
				else
					snprintf(line, sizeof(line), " %s", e->name);
				render_row(fb, pitch, vx, vy, vw, vh, list_y + i * 10,
				           idx == browser_sel, line, NULL);
			}
		}
		render_footer(fb, pitch, vx, vy, vw, vh, "Enter/A: Load  Bksp/B: Up  F1: Menu");
		return;
	}

	if (cur_page == PAGE_KEYPAD) {
		render_header(fb, pitch, vx, vy, vw, vh, "COLECOVISION KEYPAD (P1)");
		draw_str(fb, pitch, vx, vy, vw, vh, 14, 28,
		         "Select a key to press in-game:", BMC_COL_MUTED, -1, 36);
		int gx = 92;
		int gy = 52;
		for (int r = 0; r < 4; r++) {
			for (int c = 0; c < 3; c++) {
				int bx = gx + c * 48;
				int by = gy + r * 34;
				int sel = (r == kpad_row && c == kpad_col);
				draw_rect(fb, pitch, vx, vy, vw, vh, bx, by, 40, 26,
				          sel ? BMC_COL_SEL_BG : BMC_COL_BG);
				draw_rect(fb, pitch, vx, vy, vw, vh, bx, by, 40, 1,
				          sel ? BMC_COL_ACCENT : BMC_COL_BORDER);
				draw_rect(fb, pitch, vx, vy, vw, vh, bx, by + 25, 40, 1,
				          sel ? BMC_COL_ACCENT : BMC_COL_BORDER);
				draw_str(fb, pitch, vx, vy, vw, vh, bx + 8, by + 9,
				         kpad_labels[r][c], sel ? BMC_COL_ACCENT : BMC_COL_TEXT, -1, 3);
			}
		}
		render_footer(fb, pitch, vx, vy, vw, vh, "Arrows/D-Pad: Move  Enter/A: Press");
		return;
	}

	if (cur_page == PAGE_MAIN) {
		snprintf(buf, sizeof(buf), "BMCOLECO %s - COLECOVISION", BM7800_VERSION);
		render_header(fb, pitch, vx, vy, vw, vh, buf);

		if (bmcoleco_is_cart_loaded()) {
			snprintf(buf, sizeof(buf), "%.20s (%s)", bmcoleco_cart_name(), bmcoleco_cart_info());
			draw_str(fb, pitch, vx, vy, vw, vh, 12, 24, buf, BMC_COL_ACCENT, -1, 37);
		} else if (!bmcoleco_is_bios_loaded()) {
			draw_str(fb, pitch, vx, vy, vw, vh, 12, 24,
			         "BIOS missing: /coleco/bios/coleco.rom", BMC_COL_WARN, -1, 37);
		} else {
			draw_str(fb, pitch, vx, vy, vw, vh, 12, 24,
			         "BIOS Ready - Select a ROM to play", BMC_COL_OK, -1, 37);
		}

		char slot_s[16];
		snprintf(slot_s, sizeof(slot_s), "< Slot %d >", bmc_cfg.state_slot);
		int y = 40;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Resume Game", bmcoleco_is_cart_loaded() ? "" : "(none)");
		render_row(fb, pitch, vx, vy, vw, vh, y + 13, sel_index == 1, "Load Cartridge...", NULL);
		render_row(fb, pitch, vx, vy, vw, vh, y + 26, sel_index == 2, "Virtual Keypad (0-9,*,#)", NULL);
		render_row(fb, pitch, vx, vy, vw, vh, y + 39, sel_index == 3, "Save State", slot_s);
		render_row(fb, pitch, vx, vy, vw, vh, y + 52, sel_index == 4, "Load State", slot_s);
		render_row(fb, pitch, vx, vy, vw, vh, y + 65, sel_index == 5, "Reset Console", NULL);
		render_row(fb, pitch, vx, vy, vw, vh, y + 78, sel_index == 6, "Video & Display...", NULL);
		render_row(fb, pitch, vx, vy, vw, vh, y + 91, sel_index == 7, "Audio & Controls...", NULL);
		render_row(fb, pitch, vx, vy, vw, vh, y +104, sel_index == 8, "System & Save Config...", NULL);
		render_row(fb, pitch, vx, vy, vw, vh, y +117, sel_index == 9, "Reboot (Boot Menu)", NULL);
		render_row(fb, pitch, vx, vy, vw, vh, y +130, sel_index ==10, "Shut Down Raspberry Pi", NULL);

		render_footer(fb, pitch, vx, vy, vw, vh, "Enter/A: Select  F2: Keypad  F1: Close");
		return;
	}

	if (cur_page == PAGE_VIDEO) {
		static const char *const reg_names[3] = {"Auto", "NTSC", "PAL"};
		static const char *const ovs_names[3] = {"None (256)", "Normal (284)", "Wide (320)"};
		render_header(fb, pitch, vx, vy, vw, vh, "VIDEO & DISPLAY");
		int y = 30;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "TV Region", reg_names[bmc_cfg.region % 3]);
		render_row(fb, pitch, vx, vy, vw, vh, y + 14, sel_index == 1, "Palette", bmc_cfg.palette ? "TMS9918A" : "Coleco");
		render_row(fb, pitch, vx, vy, vw, vh, y + 28, sel_index == 2, "Overscan", ovs_names[bmc_cfg.overscan % 3]);
		render_row(fb, pitch, vx, vy, vw, vh, y + 42, sel_index == 3, "No Sprite Limit", bmc_cfg.no_sprite_limit ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 56, sel_index == 4, "Pi 5 Resolution", host_option("resolution", "auto"));
		render_row(fb, pitch, vx, vy, vw, vh, y + 70, sel_index == 5, "VSync Lock", host_option("vsync", "auto"));
		render_row(fb, pitch, vx, vy, vw, vh, y + 84, sel_index == 6, "CRT Shader*", option_bool("crt_shader", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 98, sel_index == 7, "Smooth Scaling*", option_bool("smooth", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y +112, sel_index == 8, "CRT Curvature*", option_bool("crt_curvature", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y +126, sel_index == 9, "Video Driver*", host_option("video_driver", "kms"));

		snprintf(buf, sizeof(buf), "Out: %.2fHz  Target: %.2fHz (%s)",
		         bmcoleco_display_hz(), bmcoleco_target_fps(),
		         bmcoleco_vsync_locked() ? "LOCK" : "TMR");
		draw_str(fb, pitch, vx, vy, vw, vh, 12, vh - 34, buf, BMC_COL_MUTED, -1, 38);
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right: Change  *Needs Reboot");
		return;
	}

	if (cur_page == PAGE_AUDIO_CTRL) {
		char vbuf[16];
		snprintf(vbuf, sizeof(vbuf), "%d%%", host_option_int("volume", 100));
		render_header(fb, pitch, vx, vy, vw, vh, "AUDIO & CONTROLS");
		int y = 34;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Audio Output*", host_option("audio_out", "auto"));
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "Volume*", vbuf);
		render_row(fb, pitch, vx, vy, vw, vh, y + 32, sel_index == 2, "Swap Fire Buttons", bmc_cfg.swap_buttons ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 48, sel_index == 3, "Swap P1/P2 Ports", bmc_cfg.swap_ports ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 64, sel_index == 4, "GPIO Joysticks*", option_bool("gpio_joysticks", 0) ? "On" : "Off");

		draw_str(fb, pitch, vx, vy, vw, vh, 12, 134, "Pad: B/A=Fire  X=1 Y=2 L=* R=#", BMC_COL_MUTED, -1, 38);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 148, "Select+Y: Keypad  Select+Start: Menu", BMC_COL_MUTED, -1, 38);
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right: Change  *Needs Reboot");
		return;
	}

	if (cur_page == PAGE_SYSTEM) {
		static const char *const log_names[3] = {"Off", "UART", "File"};
		int dst = host_log_destination();
		if (dst < 0 || dst > 2) dst = 0;

		render_header(fb, pitch, vx, vy, vw, vh, "SYSTEM & ABOUT");
		int y = 34;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Logging", log_names[dst]);
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "Save Settings to SD", NULL);

		snprintf(buf, sizeof(buf), "BMColeco %s (%s)", BM7800_VERSION, BM7800_GIT);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 86, buf, BMC_COL_ACCENT, -1, 38);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 102, "Core: Gearcoleco (GPLv3)", BMC_COL_MUTED, -1, 38);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 118, "BIOS: SD:/coleco/bios/coleco.rom",
		         bmcoleco_is_bios_loaded() ? BMC_COL_OK : BMC_COL_WARN, -1, 38);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 134, "ROMs: SD:/coleco/roms/", BMC_COL_MUTED, -1, 38);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 150, "States: SD:/coleco/states/", BMC_COL_MUTED, -1, 38);
		render_footer(fb, pitch, vx, vy, vw, vh, "Enter/A: Save  Bksp/B: Back");
		return;
	}
}

void bmcoleco_osd_draw_toast(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                             const char *message)
{
	if (!message || !*message)
		return;
	int len = (int)strlen(message);
	int max_chars = (vw - 24) / 8;
	if (len > max_chars) len = max_chars;
	int bw = len * 8 + 12;
	int bx = (vw - bw) / 2;
	int by = vh - 22;
	draw_rect(fb, pitch, vx, vy, vw, vh, bx, by, bw, 14, BMC_COL_PANEL);
	draw_rect(fb, pitch, vx, vy, vw, vh, bx, by, bw, 1, BMC_COL_ACCENT);
	draw_rect(fb, pitch, vx, vy, vw, vh, bx, by + 13, bw, 1, BMC_COL_ACCENT);
	draw_str(fb, pitch, vx, vy, vw, vh, bx + 6, by + 3, message, BMC_COL_TEXT, -1, len);
}
