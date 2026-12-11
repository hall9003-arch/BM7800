/*
 * osd.c - on-screen menu, cartridge browser, and status overlay for BM7800.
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

#include "osd.h"
#include "bm7800.h"
#include "../host.h"
#include "Region.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

/* ---- Atari 7800 palette indices used by the OSD -------------------------
 * Chosen to be high-contrast and visually consistent across both NTSC and
 * PAL Atari 7800 palettes (row 0 = grays, row 8 = blues, row 2 = golds,
 * row C = greens, row 4 = reds). */
#define COL_BG      0x00 /* black */
#define COL_PANEL   0x01 /* very dark charcoal */
#define COL_BORDER  0x06 /* medium gray */
#define COL_TEXT    0x0E /* bright white */
#define COL_MUTED   0x09 /* light gray */
#define COL_HEADER  0x84 /* Atari blue */
#define COL_SEL_BG  0x86 /* bright blue highlight */
#define COL_ACCENT  0x2A /* Atari gold */
#define COL_OK      0xC8 /* green */
#define COL_WARN    0x46 /* red/magenta */

/* ---- Embedded 8x8 ASCII bitmap font (ASCII 32..126) --------------------- */
static const uint8_t font8x8[95][8] = {
	{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* ' ' */
	{0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00}, /* '!' */
	{0x6C,0x6C,0x48,0x00,0x00,0x00,0x00,0x00}, /* '"' */
	{0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00}, /* '#' */
	{0x18,0x7E,0xC0,0x7C,0x06,0xFC,0x18,0x00}, /* '$' */
	{0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00}, /* '%' */
	{0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, /* '&' */
	{0x30,0x30,0x60,0x00,0x00,0x00,0x00,0x00}, /* ''' */
	{0x18,0x30,0x60,0x60,0x60,0x30,0x18,0x00}, /* '(' */
	{0x60,0x30,0x18,0x18,0x18,0x30,0x60,0x00}, /* ')' */
	{0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, /* '*' */
	{0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00}, /* '+' */
	{0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, /* ',' */
	{0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}, /* '-' */
	{0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, /* '.' */
	{0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00}, /* '/' */
	{0x7C,0xC6,0xCE,0xDE,0xF6,0xE6,0x7C,0x00}, /* '0' */
	{0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}, /* '1' */
	{0x7C,0xC6,0x06,0x1C,0x30,0x60,0xFE,0x00}, /* '2' */
	{0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00}, /* '3' */
	{0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x0C,0x00}, /* '4' */
	{0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00}, /* '5' */
	{0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, /* '6' */
	{0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00}, /* '7' */
	{0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, /* '8' */
	{0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00}, /* '9' */
	{0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, /* ':' */
	{0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30}, /* ';' */
	{0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, /* '<' */
	{0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00}, /* '=' */
	{0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00}, /* '>' */
	{0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00}, /* '?' */
	{0x7C,0xC6,0xDE,0xDE,0xDC,0xC0,0x7C,0x00}, /* '@' */
	{0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, /* 'A' */
	{0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, /* 'B' */
	{0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00}, /* 'C' */
	{0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, /* 'D' */
	{0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00}, /* 'E' */
	{0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, /* 'F' */
	{0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00}, /* 'G' */
	{0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, /* 'H' */
	{0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, /* 'I' */
	{0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, /* 'J' */
	{0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00}, /* 'K' */
	{0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, /* 'L' */
	{0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0x00}, /* 'M' */
	{0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, /* 'N' */
	{0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00}, /* 'O' */
	{0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, /* 'P' */
	{0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x06}, /* 'Q' */
	{0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, /* 'R' */
	{0x7C,0xC6,0xE0,0x78,0x0E,0xC6,0x7C,0x00}, /* 'S' */
	{0x7E,0x5A,0x18,0x18,0x18,0x18,0x3C,0x00}, /* 'T' */
	{0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00}, /* 'U' */
	{0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x10,0x00}, /* 'V' */
	{0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00}, /* 'W' */
	{0xC6,0xC6,0x6C,0x38,0x6C,0xC6,0xC6,0x00}, /* 'X' */
	{0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00}, /* 'Y' */
	{0xFE,0xC6,0x0C,0x18,0x30,0x66,0xFE,0x00}, /* 'Z' */
	{0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00}, /* '[' */
	{0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00}, /* '\' */
	{0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00}, /* ']' */
	{0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, /* '^' */
	{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF}, /* '_' */
	{0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, /* '`' */
	{0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00}, /* 'a' */
	{0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, /* 'b' */
	{0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00}, /* 'c' */
	{0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, /* 'd' */
	{0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00}, /* 'e' */
	{0x38,0x6C,0x60,0xF8,0x60,0x60,0xF0,0x00}, /* 'f' */
	{0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x78}, /* 'g' */
	{0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00}, /* 'h' */
	{0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00}, /* 'i' */
	{0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C}, /* 'j' */
	{0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00}, /* 'k' */
	{0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, /* 'l' */
	{0x00,0x00,0xEC,0xFE,0xD6,0xD6,0xC6,0x00}, /* 'm' */
	{0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, /* 'n' */
	{0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00}, /* 'o' */
	{0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0}, /* 'p' */
	{0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E}, /* 'q' */
	{0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00}, /* 'r' */
	{0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00}, /* 's' */
	{0x30,0x30,0xFC,0x30,0x30,0x36,0x1C,0x00}, /* 't' */
	{0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00}, /* 'u' */
	{0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, /* 'v' */
	{0x00,0x00,0xC6,0xD6,0xD6,0xFE,0x6C,0x00}, /* 'w' */
	{0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, /* 'x' */
	{0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0x7C}, /* 'y' */
	{0x00,0x00,0xFE,0x0C,0x38,0x60,0xFE,0x00}, /* 'z' */
	{0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00}, /* '{' */
	{0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00}, /* '|' */
	{0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00}, /* '}' */
	{0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}  /* '~' */
};

/* ---- Drawing primitives ------------------------------------------------- */

static void draw_rect(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                      int x, int y, int w, int h, uint8_t col)
{
	int ix, iy;
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > vw) w = vw - x;
	if (y + h > vh) h = vh - y;
	if (w <= 0 || h <= 0)
		return;
	for (iy = 0; iy < h; iy++) {
		uint8_t *row = fb + (vy + y + iy) * pitch + (vx + x);
		for (ix = 0; ix < w; ix++)
			row[ix] = col;
	}
}

static void draw_char(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                      int x, int y, char c, uint8_t fg, int bg)
{
	int row, col;
	const uint8_t *glyph;
	if ((unsigned char)c < 32 || (unsigned char)c > 126)
		c = '?';
	glyph = font8x8[(unsigned char)c - 32];
	for (row = 0; row < 8; row++) {
		int py = y + row;
		if (py < 0 || py >= vh)
			continue;
		uint8_t bits = glyph[row];
		uint8_t *dst = fb + (vy + py) * pitch + vx;
		for (col = 0; col < 8; col++) {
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

/* ---- OSD state & pages -------------------------------------------------- */

enum osd_page {
	PAGE_MAIN = 0,
	PAGE_BROWSER,
	PAGE_CONSOLE,
	PAGE_VIDEO,
	PAGE_AUDIO_CTRL,
	PAGE_SYSTEM
};

static int osd_open = 0;
static enum osd_page cur_page = PAGE_MAIN;
static int sel_index = 0;
static char osd_notice[64] = "";

/* ---- File browser state ------------------------------------------------- */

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

static char browser_dir[BROWSER_PATH_MAX] = "/atari7800/roms";
static struct browser_entry browser_entries[BROWSER_MAX_ENTRIES];
static int browser_count = 0;
static int browser_sel = 0;
static int browser_scroll = 0;

int bm7800_is_rom_filename(const char *name)
{
	const char *dot;
	if (!name)
		return 0;
	dot = strrchr(name, '.');
	if (!dot)
		return 0;
	return strcasecmp(dot, ".a78") == 0 ||
	       strcasecmp(dot, ".bin") == 0 ||
	       strcasecmp(dot, ".cdf") == 0;
}

static int any_usb_stick(void)
{
	int i;
	for (i = 0; i < HOST_USB_STICKS; i++)
		if (host_usb_stick(i) != 0)
			return 1;
	return 0;
}

static int is_volume_root(const char *dir)
{
	const char *p = strchr(dir, ':');
	if (p)
		p++;
	else
		p = dir;
	while (*p == '/')
		p++;
	return *p == '\0';
}

static int cmp_entries(const void *a, const void *b)
{
	const struct browser_entry *ea = (const struct browser_entry *)a;
	const struct browser_entry *eb = (const struct browser_entry *)b;
	if (ea->is_dir != eb->is_dir)
		return eb->is_dir - ea->is_dir; /* dirs first */
	return strcasecmp(ea->name, eb->name);
}

static void browser_scan(void)
{
	DIR *dp;
	struct dirent *de;
	int sort_start = 0;

	browser_count = 0;
	browser_sel = 0;
	browser_scroll = 0;

	if (strcmp(browser_dir, DRIVES_SENTINEL) == 0) {
		int i;
		snprintf(browser_entries[browser_count].name, BROWSER_NAME_MAX, "SD:/");
		browser_entries[browser_count].is_dir = 1;
		browser_entries[browser_count].is_drive = 1;
		browser_count++;
		for (i = 0; i < HOST_USB_STICKS; i++) {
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

	dp = opendir(browser_dir);
	if (!dp) {
		/* Fall back from /atari7800/roms -> /roms -> / if subdirectories don't exist yet. */
		if (strcmp(browser_dir, "/atari7800/roms") == 0) {
			strcpy(browser_dir, "/roms");
			dp = opendir(browser_dir);
		}
		if (!dp && strcmp(browser_dir, "/roms") == 0) {
			strcpy(browser_dir, "/");
			dp = opendir(browser_dir);
		}
	}
	if (!dp)
		return;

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

		if (!is_dir && !bm7800_is_rom_filename(de->d_name))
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
	char *slash;
	if (strcmp(browser_dir, DRIVES_SENTINEL) == 0)
		return;
	if (is_volume_root(browser_dir)) {
		if (any_usb_stick()) {
			strcpy(browser_dir, DRIVES_SENTINEL);
			browser_scan();
		}
		return;
	}
	/* Strip trailing slash if any */
	size_t len = strlen(browser_dir);
	while (len > 1 && browser_dir[len - 1] == '/')
		browser_dir[--len] = '\0';
	slash = strrchr(browser_dir, '/');
	if (!slash) {
		strcpy(browser_dir, "/");
	} else if (slash == browser_dir) {
		browser_dir[1] = '\0';
	} else if (slash > browser_dir && slash[-1] == ':') {
		slash[1] = '\0'; /* keep "USB:/" */
	} else {
		*slash = '\0';
	}
	browser_scan();
}

/* ---- Option cycle helpers ----------------------------------------------- */

static void cycle_option_list(const char *key, const char *const *vals, int count, int dir)
{
	const char *cur = host_option(key, vals[0]);
	int idx = 0, i;
	for (i = 0; i < count; i++) {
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

/* ---- Public lifecycle --------------------------------------------------- */

void bm7800_osd_init(void)
{
	osd_open = 0;
	cur_page = PAGE_MAIN;
	sel_index = 0;
	osd_notice[0] = '\0';
}

int bm7800_osd_is_open(void)
{
	return osd_open;
}

void bm7800_osd_open_menu(void)
{
	osd_open = 1;
	cur_page = PAGE_MAIN;
	sel_index = bm7800_is_cart_loaded() ? 0 : 1;
	osd_notice[0] = '\0';
	bm7800_input_flush();
}

void bm7800_osd_open_browser(void)
{
	osd_open = 1;
	cur_page = PAGE_BROWSER;
	osd_notice[0] = '\0';
	browser_scan();
	bm7800_input_flush();
}

void bm7800_osd_close(void)
{
	if (!bm7800_is_cart_loaded())
		return;
	osd_open = 0;
	osd_notice[0] = '\0';
	bm7800_input_flush();
}

/* ---- Menu counts & navigation ------------------------------------------- */

static int page_item_count(enum osd_page page)
{
	switch (page) {
	case PAGE_MAIN:       return 10;
	case PAGE_CONSOLE:    return 5;
	case PAGE_VIDEO:      return 9;
	case PAGE_AUDIO_CTRL: return 7;
	case PAGE_SYSTEM:     return 3;
	default:              return 0;
	}
}

static void handle_browser_nav(enum bm7800_nav nav)
{
	if (nav == BM_NAV_MENU) {
		if (bm7800_is_cart_loaded())
			bm7800_osd_close();
		else {
			cur_page = PAGE_MAIN;
			sel_index = 1;
		}
		return;
	}
	if (nav == BM_NAV_BACK) {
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
	case BM_NAV_UP:
		browser_sel = (browser_sel - 1 + browser_count) % browser_count;
		break;
	case BM_NAV_DOWN:
		browser_sel = (browser_sel + 1) % browser_count;
		break;
	case BM_NAV_PGUP:
	case BM_NAV_LEFT:
		browser_sel -= 10;
		if (browser_sel < 0) browser_sel = 0;
		break;
	case BM_NAV_PGDN:
	case BM_NAV_RIGHT:
		browser_sel += 10;
		if (browser_sel >= browser_count) browser_sel = browser_count - 1;
		break;
	case BM_NAV_OK: {
		const struct browser_entry *e = &browser_entries[browser_sel];
		if (e->is_drive) {
			if (strcmp(e->name, "[Drives]") == 0) {
				strcpy(browser_dir, DRIVES_SENTINEL);
			} else if (strcmp(e->name, "SD:/") == 0) {
				strcpy(browser_dir, "/");
			} else {
				snprintf(browser_dir, sizeof(browser_dir), "%s", e->name);
			}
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
			if (bm7800_load_cart(full)) {
				osd_open = 0;
				bm7800_input_flush();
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

static void handle_menu_action(int dir) /* dir: 0=OK, -1=Left, +1=Right */
{
	osd_notice[0] = '\0';

	switch (cur_page) {
	case PAGE_MAIN:
		switch (sel_index) {
		case 0: /* Resume */
			if (dir == 0 && bm7800_is_cart_loaded())
				bm7800_osd_close();
			break;
		case 1: /* Load Cartridge */
			if (dir == 0) {
				cur_page = PAGE_BROWSER;
				browser_scan();
			}
			break;
		case 2: /* Save State */
			if (dir != 0) {
				bm_cfg.state_slot = (bm_cfg.state_slot + dir + 10) % 10;
			} else if (bm7800_is_cart_loaded()) {
				if (bm7800_save_state(bm_cfg.state_slot))
					snprintf(osd_notice, sizeof(osd_notice), "Saved Slot %d", bm_cfg.state_slot);
				else
					snprintf(osd_notice, sizeof(osd_notice), "Save Failed!");
			}
			break;
		case 3: /* Load State */
			if (dir != 0) {
				bm_cfg.state_slot = (bm_cfg.state_slot + dir + 10) % 10;
			} else if (bm7800_is_cart_loaded()) {
				if (bm7800_load_state(bm_cfg.state_slot)) {
					bm7800_osd_close();
					bm7800_show_toast("State Loaded");
				} else {
					snprintf(osd_notice, sizeof(osd_notice), "No State in Slot %d", bm_cfg.state_slot);
				}
			}
			break;
		case 4: if (dir == 0) { cur_page = PAGE_CONSOLE; sel_index = 0; } break;
		case 5: if (dir == 0) { cur_page = PAGE_VIDEO; sel_index = 0; } break;
		case 6: if (dir == 0) { cur_page = PAGE_AUDIO_CTRL; sel_index = 0; } break;
		case 7: if (dir == 0) { cur_page = PAGE_SYSTEM; sel_index = 0; } break;
		case 8: if (dir == 0) { bm7800_save_config(); host_reboot(); } break;
		case 9: if (dir == 0) { bm7800_save_config(); host_power_off(); } break;
		}
		break;

	case PAGE_CONSOLE:
		switch (sel_index) {
		case 0:
			if (dir == 0 && bm7800_is_cart_loaded()) {
				bm7800_reset_cart();
				bm7800_osd_close();
				bm7800_show_toast("Console Reset");
			}
			break;
		case 1:
			if (dir == 0 && bm7800_is_cart_loaded()) {
				bm7800_pulse_console(14);
				bm7800_osd_close();
			}
			break;
		case 2:
			if (dir == 0 && bm7800_is_cart_loaded()) {
				bm7800_pulse_console(13);
				bm7800_osd_close();
			}
			break;
		case 3:
			bm_cfg.left_diff = !bm_cfg.left_diff;
			break;
		case 4:
			bm_cfg.right_diff = !bm_cfg.right_diff;
			break;
		}
		break;

	case PAGE_VIDEO: {
		int step = dir == 0 ? 1 : dir;
		switch (sel_index) {
		case 0: /* Region */
			bm_cfg.region = (bm_cfg.region + step + 3) % 3;
			region_SetType((uint8_t)bm_cfg.region);
			if (bm7800_is_cart_loaded()) {
				region_Reset();
				bm7800_apply_palette();
				bm7800_apply_video();
			}
			break;
		case 1: /* Palette */
			bm_cfg.palette = !bm_cfg.palette;
			region_SetPalettePreset(bm_cfg.palette);
			region_Reset();
			bm7800_apply_palette();
			break;
		case 2: /* Overscan */
			bm_cfg.border = !bm_cfg.border;
			bm7800_apply_video();
			break;
		case 3: { /* Resolution (Pi 5 KMS) */
			static const char *const res[] = {"auto", "1920x1080", "1280x720"};
			cycle_option_list("resolution", res, 3, step);
			bm7800_apply_video();
			break;
		}
		case 4: { /* VSync */
			static const char *const vs[] = {"auto", "on", "off"};
			cycle_option_list("vsync", vs, 3, step);
			bm7800_apply_video();
			break;
		}
		case 5: /* CRT Shader (reboot) */
			toggle_option_bool("crt_shader", 0);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		case 6: /* Smooth Scaling (reboot) */
			toggle_option_bool("smooth", 0);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		case 7: /* CRT Curvature (reboot) */
			toggle_option_bool("crt_curvature", 0);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		case 8: { /* Video Driver (reboot) */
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
		case 0: /* Low-Pass Filter */
			bm_cfg.low_pass = !bm_cfg.low_pass;
			break;
		case 1: { /* Audio Output (reboot) */
			static const char *const ao[] = {"auto", "hdmi", "headphones"};
			cycle_option_list("audio_out", ao, 3, step);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		}
		case 2: { /* Volume (reboot) */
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
		case 3: bm_cfg.dual_stick = !bm_cfg.dual_stick; break;
		case 4: bm_cfg.swap_buttons = !bm_cfg.swap_buttons; break;
		case 5: bm_cfg.swap_ports = !bm_cfg.swap_ports; break;
		case 6:
			toggle_option_bool("gpio_joysticks", 0);
			snprintf(osd_notice, sizeof(osd_notice), "Save & Reboot to apply");
			break;
		}
		break;
	}

	case PAGE_SYSTEM: {
		int step = dir == 0 ? 1 : dir;
		switch (sel_index) {
		case 0:
			bm_cfg.use_bios = !bm_cfg.use_bios;
			snprintf(osd_notice, sizeof(osd_notice), "Applies on next cart load");
			break;
		case 1: {
			int dst = (host_log_destination() + step + 3) % 3;
			if (host_set_log_destination(dst)) {
				const char *names[3] = {"off", "uart", "file"};
				host_option_set("enable_logging", names[dst]);
			} else {
				snprintf(osd_notice, sizeof(osd_notice), "Cannot open /bm7800.log");
			}
			break;
		}
		case 2:
			if (dir == 0) {
				if (bm7800_save_config())
					snprintf(osd_notice, sizeof(osd_notice), "Saved SD:/bm7800.cfg");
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

void bm7800_osd_handle_nav(enum bm7800_nav nav)
{
	int count;
	if (!osd_open || nav == BM_NAV_NONE)
		return;

	if (cur_page == PAGE_BROWSER) {
		handle_browser_nav(nav);
		return;
	}

	count = page_item_count(cur_page);
	switch (nav) {
	case BM_NAV_UP:
		sel_index = (sel_index - 1 + count) % count;
		break;
	case BM_NAV_DOWN:
		sel_index = (sel_index + 1) % count;
		break;
	case BM_NAV_LEFT:
		handle_menu_action(-1);
		break;
	case BM_NAV_RIGHT:
		handle_menu_action(1);
		break;
	case BM_NAV_OK:
		handle_menu_action(0);
		break;
	case BM_NAV_BACK:
		if (cur_page != PAGE_MAIN) {
			cur_page = PAGE_MAIN;
			sel_index = 0;
			osd_notice[0] = '\0';
		} else if (bm7800_is_cart_loaded()) {
			bm7800_osd_close();
		}
		break;
	case BM_NAV_MENU:
		if (bm7800_is_cart_loaded())
			bm7800_osd_close();
		break;
	default:
		break;
	}
}

/* ---- Rendering ---------------------------------------------------------- */

static void draw_menu_row(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                          int row_idx, int selected, const char *label, const char *val)
{
	int y = 32 + row_idx * 12;
	uint8_t bg = selected ? COL_SEL_BG : COL_PANEL;
	uint8_t fg = selected ? COL_TEXT : COL_MUTED;

	draw_rect(fb, pitch, vx, vy, vw, vh, 12, y - 2, vw - 24, 11, bg);
	draw_str(fb, pitch, vx, vy, vw, vh, 16, y, label, fg, -1, 24);
	if (val && *val) {
		int len = (int)strlen(val);
		if (len > 14) len = 14;
		draw_str(fb, pitch, vx, vy, vw, vh, vw - 16 - len * 8, y, val,
		         selected ? COL_ACCENT : COL_TEXT, -1, 14);
	}
}

void bm7800_osd_render(uint8_t *fb, int pitch, int view_x, int view_y, int view_w, int view_h)
{
	const char *title = "BM7800 - ATARI 7800";
	char buf[48];
	int i;

	/* Background & border */
	draw_rect(fb, pitch, view_x, view_y, view_w, view_h, 0, 0, view_w, view_h, COL_BG);
	draw_rect(fb, pitch, view_x, view_y, view_w, view_h, 6, 6, view_w - 12, view_h - 12, COL_PANEL);
	/* Top header bar */
	draw_rect(fb, pitch, view_x, view_y, view_w, view_h, 6, 6, view_w - 12, 18, COL_HEADER);

	switch (cur_page) {
	case PAGE_MAIN:       title = "BM7800  ATARI 7800 MENU"; break;
	case PAGE_BROWSER:    title = "SELECT CARTRIDGE"; break;
	case PAGE_CONSOLE:    title = "CONSOLE & SWITCHES"; break;
	case PAGE_VIDEO:      title = "VIDEO & CRT SETTINGS"; break;
	case PAGE_AUDIO_CTRL: title = "AUDIO & CONTROLS"; break;
	case PAGE_SYSTEM:     title = "SYSTEM & ABOUT"; break;
	}
	draw_str(fb, pitch, view_x, view_y, view_w, view_h, 14, 11, title, COL_TEXT, -1, 36);

	if (cur_page == PAGE_BROWSER) {
		snprintf(buf, sizeof(buf), "Dir: %.31s",
		         strcmp(browser_dir, DRIVES_SENTINEL) == 0 ? "Drives" : browser_dir);
		draw_str(fb, pitch, view_x, view_y, view_w, view_h, 14, 28, buf, COL_ACCENT, -1, 37);

		if (browser_count == 0) {
			draw_str(fb, pitch, view_x, view_y, view_w, view_h, 16, 56,
			         "No .a78 / .bin / .cdf ROMs found.", COL_MUTED, -1, 36);
			draw_str(fb, pitch, view_x, view_y, view_w, view_h, 16, 70,
			         "Copy ROMs to SD:/atari7800/roms/ or", COL_MUTED, -1, 36);
			draw_str(fb, pitch, view_x, view_y, view_w, view_h, 16, 82,
			         "a USB drive and press Back/Menu.", COL_MUTED, -1, 36);
		} else {
			for (i = 0; i < BROWSER_VISIBLE && (browser_scroll + i) < browser_count; i++) {
				int idx = browser_scroll + i;
				int y = 40 + i * 9;
				int sel = (idx == browser_sel);
				const struct browser_entry *e = &browser_entries[idx];
				if (sel)
					draw_rect(fb, pitch, view_x, view_y, view_w, view_h, 10, y - 1, view_w - 20, 9, COL_SEL_BG);
				if (e->is_dir && !e->is_drive)
					snprintf(buf, sizeof(buf), "[%s]", e->name);
				else
					snprintf(buf, sizeof(buf), "%s", e->name);
				draw_str(fb, pitch, view_x, view_y, view_w, view_h, 14, y, buf,
				         sel ? COL_TEXT : (e->is_dir ? COL_ACCENT : COL_MUTED), -1, 36);
			}
		}
	} else if (cur_page == PAGE_MAIN) {
		char slot_buf[16];
		snprintf(slot_buf, sizeof(slot_buf), "< Slot %d >", bm_cfg.state_slot);
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 0, sel_index == 0,
		              "Resume Game", bm7800_is_cart_loaded() ? "" : "(none)");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 1, sel_index == 1, "Load Cartridge...", ">");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 2, sel_index == 2, "Save State", slot_buf);
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 3, sel_index == 3, "Load State", slot_buf);
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 4, sel_index == 4, "Console & Switches", ">");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 5, sel_index == 5, "Video & CRT Settings", ">");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 6, sel_index == 6, "Audio & Controls", ">");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 7, sel_index == 7, "System & About", ">");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 8, sel_index == 8, "Reboot Pi", "");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 9, sel_index == 9, "Shut Down Pi", "");
	} else if (cur_page == PAGE_CONSOLE) {
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 0, sel_index == 0, "Reset Console", "");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 1, sel_index == 1, "Toggle Pause", "");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 2, sel_index == 2, "Press Select", "");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 3, sel_index == 3,
		              "Left Difficulty", bm_cfg.left_diff ? "B (Beginner)" : "A (Advanced)");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 4, sel_index == 4,
		              "Right Difficulty", bm_cfg.right_diff ? "B (Beginner)" : "A (Advanced)");
	} else if (cur_page == PAGE_VIDEO) {
		static const char *const reg_names[3] = {"NTSC", "PAL", "Auto"};
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 0, sel_index == 0,
		              "TV Region", reg_names[bm_cfg.region % 3]);
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 1, sel_index == 1,
		              "Palette", bm_cfg.palette ? "Warm CRT" : "ProSystem");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 2, sel_index == 2,
		              "Overscan", bm_cfg.border ? "Full" : "Normal");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 3, sel_index == 3,
		              "Pi 5 Resolution", host_display_resolution_choice() ? host_option("resolution", "auto") : "(Pi 5 KMS)");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 4, sel_index == 4,
		              "VSync Lock", host_option("vsync", "auto"));
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 5, sel_index == 5,
		              "CRT Shader (boot)", option_bool("crt_shader", 0) ? "On" : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 6, sel_index == 6,
		              "Smooth Scale (boot)", option_bool("smooth", 0) ? "On" : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 7, sel_index == 7,
		              "CRT Curve (boot)", option_bool("crt_curvature", 0) ? "On" : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 8, sel_index == 8,
		              "Video Driver (boot)", host_option("video_driver", "kms"));
	} else if (cur_page == PAGE_AUDIO_CTRL) {
		char vbuf[16];
		snprintf(vbuf, sizeof(vbuf), "%d%%", host_option_int("volume", 100));
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 0, sel_index == 0,
		              "Audio Low-Pass", bm_cfg.low_pass ? "On" : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 1, sel_index == 1,
		              "Audio Out (boot)", host_option("audio_out", "auto"));
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 2, sel_index == 2,
		              "Volume (boot)", vbuf);
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 3, sel_index == 3,
		              "Dual-Stick (P1->P2)", bm_cfg.dual_stick ? "On" : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 4, sel_index == 4,
		              "Swap Fire 1 & 2", bm_cfg.swap_buttons ? "On" : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 5, sel_index == 5,
		              "Swap P1 & P2 Ports", bm_cfg.swap_ports ? "On" : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 6, sel_index == 6,
		              "GPIO Joysticks (boot)", option_bool("gpio_joysticks", 0) ? "On" : "Off");
	} else if (cur_page == PAGE_SYSTEM) {
		static const char *const log_names[3] = {"Off", "UART", "SD File"};
		int ld = host_log_destination();
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 0, sel_index == 0,
		              "Use 7800 BIOS", bm_cfg.use_bios ? "On" : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 1, sel_index == 1,
		              "Logging", (ld >= 0 && ld < 3) ? log_names[ld] : "Off");
		draw_menu_row(fb, pitch, view_x, view_y, view_w, view_h, 2, sel_index == 2,
		              "Save Settings to SD", "");

		/* Live hardware & cartridge status panel */
		snprintf(buf, sizeof(buf), "BM7800 %s (%s)", BM7800_VERSION, BM7800_GIT);
		draw_str(fb, pitch, view_x, view_y, view_w, view_h, 16, 86, buf, COL_ACCENT, -1, 36);
		snprintf(buf, sizeof(buf), "Board: %.29s", host_model_name());
		draw_str(fb, pitch, view_x, view_y, view_w, view_h, 16, 100, buf, COL_TEXT, -1, 36);
		snprintf(buf, sizeof(buf), "Video: %.2f Hz (%s)",
		         bm7800_display_hz(), bm7800_vsync_locked() ? "VSync lock" : "Timer");
		draw_str(fb, pitch, view_x, view_y, view_w, view_h, 16, 114, buf, COL_TEXT, -1, 36);
		snprintf(buf, sizeof(buf), "Cart: %.30s", bm7800_cart_name());
		draw_str(fb, pitch, view_x, view_y, view_w, view_h, 16, 130, buf, COL_MUTED, -1, 36);
		snprintf(buf, sizeof(buf), "Type: %.30s", bm7800_cart_info());
		draw_str(fb, pitch, view_x, view_y, view_w, view_h, 16, 142, buf, COL_MUTED, -1, 36);
	}

	/* Footer notice / help bar */
	if (osd_notice[0] != '\0') {
		draw_rect(fb, pitch, view_x, view_y, view_w, view_h, 8, view_h - 28, view_w - 16, 11, COL_BG);
		draw_str(fb, pitch, view_x, view_y, view_w, view_h, 14, view_h - 26, osd_notice, COL_OK, -1, 36);
	}
	draw_str(fb, pitch, view_x, view_y, view_w, view_h, 12, view_h - 15,
	         "Enter/A:OK  Bksp/B:Back  F1/Home:Menu", COL_BORDER, -1, 37);
}

void bm7800_osd_draw_toast(uint8_t *fb, int pitch, int view_x, int view_y,
                           int view_w, int view_h, const char *text)
{
	int len, bw, bx, by;
	if (!text || !*text)
		return;
	len = (int)strlen(text);
	if (len > 36) len = 36;
	bw = len * 8 + 12;
	bx = (view_w - bw) / 2;
	by = view_h - 20;
	draw_rect(fb, pitch, view_x, view_y, view_w, view_h, bx, by, bw, 14, COL_BG);
	draw_rect(fb, pitch, view_x, view_y, view_w, view_h, bx + 1, by + 1, bw - 2, 12, COL_HEADER);
	draw_str(fb, pitch, view_x, view_y, view_w, view_h, bx + 6, by + 3, text, COL_TEXT, -1, len);
}
