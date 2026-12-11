/*
 * osd.cpp - RGB565 on-screen menu and SD/USB arcade ROM browser for BMFBNeo.
 */

#include "osd.h"
#include "bmfbneo.h"
#include "input.h"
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

#define RGB565(r,g,b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | (((b) & 0xF8) >> 3)))

static const uint16_t COL_BG       = RGB565(12, 16, 30);
static const uint16_t COL_PANEL    = RGB565(20, 26, 46);
static const uint16_t COL_BORDER   = RGB565(90, 130, 210);
static const uint16_t COL_HEADER   = RGB565(180, 48, 36);
static const uint16_t COL_SELECT   = RGB565(220, 140, 24);
static const uint16_t COL_TEXT     = RGB565(240, 244, 255);
static const uint16_t COL_TEXT_SEL = RGB565(12, 14, 24);
static const uint16_t COL_DIM      = RGB565(145, 160, 190);
static const uint16_t COL_ACCENT   = RGB565(100, 220, 255);
static const uint16_t COL_BLACK    = RGB565(0, 0, 0);

enum osd_page {
	PAGE_MAIN = 0,
	PAGE_BROWSER,
	PAGE_ARCADE,
	PAGE_VIDEO,
	PAGE_AUDIO,
	PAGE_SYSTEM
};

#define MAX_ENTRIES  1024
#define NAME_MAX_LEN 96
#define VISIBLE_ROWS 16

struct dir_entry {
	char name[NAME_MAX_LEN];
	int is_dir;
};

static int osd_open = 0;
static enum osd_page cur_page = PAGE_MAIN;
static int cur_sel = 0;
static int browse_scroll = 0;
static int browser_loaded = 0;
static char browse_dir[256] = "/fbneo/roms";
static struct dir_entry entries[MAX_ENTRIES];
static int entry_count = 0;
static char status_banner[80] = "";

static void fill_rect(uint16_t *fb, int pitch, int w, int h,
                      int x, int y, int rw, int rh, uint16_t col)
{
	if (x < 0) { rw += x; x = 0; }
	if (y < 0) { rh += y; y = 0; }
	if (x + rw > w) rw = w - x;
	if (y + rh > h) rh = h - y;
	if (rw <= 0 || rh <= 0) return;
	for (int row = 0; row < rh; row++) {
		uint16_t *p = fb + (size_t)(y + row) * pitch + x;
		for (int col_i = 0; col_i < rw; col_i++)
			p[col_i] = col;
	}
}

static void draw_char(uint16_t *fb, int pitch, int w, int h,
                      int x, int y, char c, uint16_t fg)
{
	if (c < 32 || c > 126) c = '?';
	const uint8_t *g = font8x8[(unsigned char)c - 32];
	for (int r = 0; r < 8; r++) {
		int py = y + r;
		if (py < 0 || py >= h) continue;
		uint8_t bits = g[r];
		uint16_t *line = fb + (size_t)py * pitch;
		for (int col = 0; col < 8; col++) {
			if (bits & (0x80 >> col)) {
				int px = x + col;
				if (px >= 0 && px < w)
					line[px] = fg;
			}
		}
	}
}

static void draw_text(uint16_t *fb, int pitch, int w, int h,
                      int x, int y, const char *s, uint16_t fg, int max_chars)
{
	int n = 0;
	while (*s && (max_chars <= 0 || n < max_chars)) {
		draw_char(fb, pitch, w, h, x + n * 8, y, *s++, fg);
		n++;
	}
}

void bmfbneo_osd_draw_toast(uint16_t *fb, int pitch_pixels, int view_w,
                            int view_h, const char *text)
{
	if (!text || !*text || view_w < 64 || view_h < 32)
		return;
	int max_c = (view_w - 16) / 8;
	if (max_c < 4) return;
	int len = (int)strlen(text);
	if (len > max_c) len = max_c;
	int bw = len * 8 + 10;
	int bh = 14;
	int bx = (view_w - bw) / 2;
	int by = view_h - bh - 6;
	fill_rect(fb, pitch_pixels, view_w, view_h, bx - 1, by - 1, bw + 2, bh + 2, COL_BORDER);
	fill_rect(fb, pitch_pixels, view_w, view_h, bx, by, bw, bh, COL_BLACK);
	draw_text(fb, pitch_pixels, view_w, view_h, bx + 5, by + 3, text, COL_TEXT, len);
}

static int is_arcade_rom_ext(const char *name)
{
	const char *dot = strrchr(name, '.');
	if (!dot) return 0;
	return strcasecmp(dot, ".zip") == 0 || strcasecmp(dot, ".7z") == 0;
}

static int is_bios_only_zip(const char *name)
{
	static const char *const bios_zips[] = {
		"neogeo.zip", "pgm.zip", "qsound.zip", "qsound_hle.zip",
		"skns.zip", "decocass.zip", "isgsm.zip", "midssio.zip",
		"namcoc69.zip", "namcoc70.zip", "namcoc75.zip", "nmk004.zip",
		"ym2608.zip", "cchip.zip", "bubsys.zip", "hng64.zip",
		NULL
	};
	for (int i = 0; bios_zips[i]; i++) {
		if (strcasecmp(name, bios_zips[i]) == 0)
			return 1;
	}
	return 0;
}

static int entry_cmp(const void *a, const void *b)
{
	const struct dir_entry *ea = (const struct dir_entry *)a;
	const struct dir_entry *eb = (const struct dir_entry *)b;
	if (strcmp(ea->name, "..") == 0) return -1;
	if (strcmp(eb->name, "..") == 0) return 1;
	if (ea->is_dir != eb->is_dir)
		return ea->is_dir ? -1 : 1;
	return strcasecmp(ea->name, eb->name);
}

static void add_entry(const char *name, int is_dir)
{
	if (entry_count >= MAX_ENTRIES)
		return;
	snprintf(entries[entry_count].name, NAME_MAX_LEN, "%.95s", name);
	entries[entry_count].is_dir = is_dir;
	entry_count++;
}

static void scan_directory(void)
{
	entry_count = 0;
	cur_sel = 0;
	browse_scroll = 0;

	/* Allow switching to USB drives from root or /fbneo/roms */
	if (strcmp(browse_dir, "/") != 0 && strcmp(browse_dir, "SD:/") != 0)
		add_entry("..", 1);

	DIR *d = opendir(browse_dir);
	if (!d) {
		if (strcmp(browse_dir, "/fbneo/roms") == 0) {
			strcpy(browse_dir, "/");
			d = opendir(browse_dir);
		}
		if (!d)
			return;
	}

	struct dirent *de;
	while ((de = readdir(d)) != NULL && entry_count < MAX_ENTRIES) {
		if (de->d_name[0] == '.')
			continue;
		char full[512];
		size_t dl = strlen(browse_dir);
		if (dl > 0 && browse_dir[dl - 1] == '/')
			snprintf(full, sizeof(full), "%.255s%.255s", browse_dir, de->d_name);
		else
			snprintf(full, sizeof(full), "%.255s/%.255s", browse_dir, de->d_name);

		struct stat st;
		int is_dir = 0;
		if (stat(full, &st) == 0 && S_ISDIR(st.st_mode))
			is_dir = 1;

		if (is_dir) {
			add_entry(de->d_name, 1);
		} else if (is_arcade_rom_ext(de->d_name) && !is_bios_only_zip(de->d_name)) {
			add_entry(de->d_name, 0);
		}
	}
	closedir(d);

	/* Append mounted USB sticks when at root */
	if (strcmp(browse_dir, "/") == 0) {
		for (int i = 0; i < HOST_USB_STICKS; i++) {
			if (host_usb_stick(i)) {
				const char *r = host_usb_root(i);
				if (r) add_entry(r, 1);
			}
		}
	}

	if (entry_count > 1)
		qsort(entries, (size_t)entry_count, sizeof(entries[0]), entry_cmp);
	browser_loaded = 1;
}

void bmfbneo_osd_init(void)
{
	osd_open = 0;
	cur_page = PAGE_MAIN;
	cur_sel = 0;
	browser_loaded = 0;
	strcpy(browse_dir, "/fbneo/roms");
	status_banner[0] = '\0';
}

void bmfbneo_osd_open(void)
{
	osd_open = 1;
	cur_page = PAGE_MAIN;
	cur_sel = 0;
	status_banner[0] = '\0';
	bmfbneo_set_osd_mode(1);
}

void bmfbneo_osd_close(void)
{
	if (!bmfbneo_is_loaded())
		return;
	osd_open = 0;
	bmfbneo_set_osd_mode(0);
}

int bmfbneo_osd_is_open(void)
{
	return osd_open;
}

static int main_item_count(void)
{
	return bmfbneo_is_loaded() ? 10 : 5;
}

static void handle_main_action(enum bmfbneo_nav nav)
{
	int loaded = bmfbneo_is_loaded();
	int count = main_item_count();

	if (nav == BMFB_NAV_UP) {
		cur_sel = (cur_sel + count - 1) % count;
		return;
	}
	if (nav == BMFB_NAV_DOWN) {
		cur_sel = (cur_sel + 1) % count;
		return;
	}
	if (nav == BMFB_NAV_BACK) {
		if (loaded) bmfbneo_osd_close();
		return;
	}

	if (!loaded) {
		if (nav != BMFB_NAV_ACCEPT) return;
		switch (cur_sel) {
		case 0: cur_page = PAGE_BROWSER; scan_directory(); break;
		case 1: cur_page = PAGE_ARCADE;  cur_sel = 0; break;
		case 2: cur_page = PAGE_VIDEO;   cur_sel = 0; break;
		case 3: cur_page = PAGE_AUDIO;   cur_sel = 0; break;
		case 4: cur_page = PAGE_SYSTEM;  cur_sel = 0; break;
		}
		return;
	}

	/* Loaded main menu:
	 * 0: Resume Game
	 * 1: Load Arcade ROM...
	 * 2: Insert Coin (P1)
	 * 3: Save State (Slot N)
	 * 4: Load State (Slot N)
	 * 5: Reset Game
	 * 6: Arcade Options
	 * 7: Video & CRT
	 * 8: Audio
	 * 9: System
	 */
	if (cur_sel == 3 || cur_sel == 4) {
		if (nav == BMFB_NAV_LEFT) {
			bmfb_cfg.state_slot = (bmfb_cfg.state_slot + 9) % 10;
			return;
		}
		if (nav == BMFB_NAV_RIGHT) {
			bmfb_cfg.state_slot = (bmfb_cfg.state_slot + 1) % 10;
			return;
		}
	}
	if (nav != BMFB_NAV_ACCEPT) return;

	switch (cur_sel) {
	case 0: bmfbneo_osd_close(); break;
	case 1: cur_page = PAGE_BROWSER; scan_directory(); break;
	case 2:
		bmfbneo_input_inject_coin(0);
		bmfbneo_osd_close();
		bmfbneo_show_toast("Coin Inserted (P1)");
		break;
	case 3:
		if (bmfbneo_save_state(bmfb_cfg.state_slot)) {
			snprintf(status_banner, sizeof(status_banner),
			         "Saved state slot %d", bmfb_cfg.state_slot);
		} else {
			snprintf(status_banner, sizeof(status_banner),
			         "Save state failed");
		}
		break;
	case 4:
		if (bmfbneo_load_state(bmfb_cfg.state_slot)) {
			bmfbneo_osd_close();
			bmfbneo_show_toast("State Loaded");
		} else {
			snprintf(status_banner, sizeof(status_banner),
			         "No state in slot %d", bmfb_cfg.state_slot);
		}
		break;
	case 5:
		bmfbneo_reset();
		bmfbneo_osd_close();
		break;
	case 6: cur_page = PAGE_ARCADE; cur_sel = 0; break;
	case 7: cur_page = PAGE_VIDEO;  cur_sel = 0; break;
	case 8: cur_page = PAGE_AUDIO;  cur_sel = 0; break;
	case 9: cur_page = PAGE_SYSTEM; cur_sel = 0; break;
	}
}

static void handle_browser_action(enum bmfbneo_nav nav)
{
	if (nav == BMFB_NAV_BACK) {
		cur_page = PAGE_MAIN;
		cur_sel = 0;
		return;
	}
	if (entry_count == 0)
		return;
	if (nav == BMFB_NAV_UP) {
		cur_sel = (cur_sel + entry_count - 1) % entry_count;
	} else if (nav == BMFB_NAV_DOWN) {
		cur_sel = (cur_sel + 1) % entry_count;
	} else if (nav == BMFB_NAV_PGUP || nav == BMFB_NAV_LEFT) {
		cur_sel -= VISIBLE_ROWS;
		if (cur_sel < 0) cur_sel = 0;
	} else if (nav == BMFB_NAV_PGDN || nav == BMFB_NAV_RIGHT) {
		cur_sel += VISIBLE_ROWS;
		if (cur_sel >= entry_count) cur_sel = entry_count - 1;
	} else if (nav == BMFB_NAV_ACCEPT) {
		const struct dir_entry *e = &entries[cur_sel];
		if (e->is_dir) {
			if (strcmp(e->name, "..") == 0) {
				char *slash = strrchr(browse_dir, '/');
				if (slash && slash > browse_dir) {
					*slash = '\0';
				} else {
					strcpy(browse_dir, "/");
				}
			} else if (strchr(e->name, ':') != NULL) {
				snprintf(browse_dir, sizeof(browse_dir), "%.255s", e->name);
			} else {
				char next[512];
				size_t dl = strlen(browse_dir);
				if (dl > 0 && browse_dir[dl - 1] == '/')
					snprintf(next, sizeof(next), "%.255s%.95s", browse_dir, e->name);
				else
					snprintf(next, sizeof(next), "%.255s/%.95s", browse_dir, e->name);
				snprintf(browse_dir, sizeof(browse_dir), "%.255s", next);
			}
			scan_directory();
			return;
		} else {
			char full[512];
			size_t dl = strlen(browse_dir);
			if (dl > 0 && browse_dir[dl - 1] == '/')
				snprintf(full, sizeof(full), "%.255s%.95s", browse_dir, e->name);
			else
				snprintf(full, sizeof(full), "%.255s/%.95s", browse_dir, e->name);

			if (bmfbneo_load_rom(full)) {
				osd_open = 0;
				bmfbneo_set_osd_mode(0);
			} else {
				snprintf(status_banner, sizeof(status_banner),
				         "Failed to load (missing BIOS/parent?)");
			}
			return;
		}
	}

	if (cur_sel < browse_scroll)
		browse_scroll = cur_sel;
	if (cur_sel >= browse_scroll + VISIBLE_ROWS)
		browse_scroll = cur_sel - VISIBLE_ROWS + 1;
}

static void handle_arcade_action(enum bmfbneo_nav nav)
{
	const int count = 5;
	if (nav == BMFB_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFB_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFB_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }
	int delta = (nav == BMFB_NAV_LEFT) ? -1 : (nav == BMFB_NAV_RIGHT || nav == BMFB_NAV_ACCEPT) ? 1 : 0;
	if (!delta) return;

	switch (cur_sel) {
	case 0:
		bmfb_cfg.tate_mode = (bmfb_cfg.tate_mode + 3 + delta) % 3;
		bmfbneo_mark_options_dirty();
		break;
	case 1:
		bmfb_cfg.neogeo_mode = (bmfb_cfg.neogeo_mode + 3 + delta) % 3;
		bmfbneo_mark_options_dirty();
		snprintf(status_banner, sizeof(status_banner), "Neo Geo mode applies on reload/reset");
		break;
	case 2:
		bmfb_cfg.diag_input = !bmfb_cfg.diag_input;
		bmfbneo_mark_options_dirty();
		break;
	case 3:
		bmfb_cfg.swap_ports = !bmfb_cfg.swap_ports;
		break;
	case 4:
		if (nav == BMFB_NAV_ACCEPT) { cur_page = PAGE_MAIN; cur_sel = 0; }
		break;
	}
}

static void handle_video_action(enum bmfbneo_nav nav)
{
	int has_res = host_display_resolution_choice();
	int count = has_res ? 5 : 4;
	if (nav == BMFB_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFB_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFB_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }
	if (nav != BMFB_NAV_LEFT && nav != BMFB_NAV_RIGHT && nav != BMFB_NAV_ACCEPT) return;

	int idx = cur_sel;
	if (idx == 0) {
		int v = host_option_int("crt_shader", 0);
		host_option_set("crt_shader", v ? "0" : "1");
		snprintf(status_banner, sizeof(status_banner), "Save & Reboot to apply CRT change");
	} else if (idx == 1) {
		int v = host_option_int("smooth", 0);
		host_option_set("smooth", v ? "0" : "1");
		snprintf(status_banner, sizeof(status_banner), "Save & Reboot to apply Smooth change");
	} else if (idx == 2) {
		int v = host_option_int("crt_curvature", 0);
		host_option_set("crt_curvature", v ? "0" : "1");
		snprintf(status_banner, sizeof(status_banner), "Save & Reboot to apply Curvature");
	} else if (has_res && idx == 3) {
		const char *cur = host_option("resolution", "auto");
		if (strcmp(cur, "auto") == 0)
			host_option_set("resolution", "1920x1080");
		else if (strcmp(cur, "1920x1080") == 0)
			host_option_set("resolution", "1280x720");
		else
			host_option_set("resolution", "auto");
		snprintf(status_banner, sizeof(status_banner), "Save & Reboot to apply resolution");
	} else if (nav == BMFB_NAV_ACCEPT) {
		cur_page = PAGE_MAIN;
		cur_sel = 0;
	}
}

static void handle_audio_action(enum bmfbneo_nav nav)
{
	const int count = 3;
	if (nav == BMFB_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFB_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFB_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }

	if (cur_sel == 0 && (nav == BMFB_NAV_LEFT || nav == BMFB_NAV_RIGHT)) {
		int vol = host_option_int("volume", 100);
		vol += (nav == BMFB_NAV_RIGHT) ? 10 : -10;
		if (vol < 0) vol = 0;
		if (vol > 100) vol = 100;
		char buf[16];
		snprintf(buf, sizeof(buf), "%d", vol);
		host_option_set("volume", buf);
		snprintf(status_banner, sizeof(status_banner), "Save & Reboot for volume %d%%", vol);
	} else if (cur_sel == 1 && (nav == BMFB_NAV_LEFT || nav == BMFB_NAV_RIGHT || nav == BMFB_NAV_ACCEPT)) {
		const char *cur = host_option("audio_out", "auto");
		if (strcmp(cur, "auto") == 0) host_option_set("audio_out", "hdmi");
		else if (strcmp(cur, "hdmi") == 0) host_option_set("audio_out", "analog");
		else host_option_set("audio_out", "auto");
		snprintf(status_banner, sizeof(status_banner), "Save & Reboot to switch audio out");
	} else if (cur_sel == 2 && nav == BMFB_NAV_ACCEPT) {
		cur_page = PAGE_MAIN;
		cur_sel = 0;
	}
}

static void handle_system_action(enum bmfbneo_nav nav)
{
	const int count = 4;
	if (nav == BMFB_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFB_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFB_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }
	if (nav != BMFB_NAV_ACCEPT) return;

	switch (cur_sel) {
	case 0:
		bmfbneo_config_save();
		snprintf(status_banner, sizeof(status_banner), "Settings saved to SD:/bmfbneo.cfg");
		break;
	case 1:
		host_reboot();
		break;
	case 2:
		host_power_off();
		break;
	case 3:
		cur_page = PAGE_MAIN;
		cur_sel = 0;
		break;
	}
}

static void draw_menu_row(uint16_t *fb, int pitch, int row_idx,
                          const char *label, const char *val, int selected)
{
	int y = 34 + row_idx * 14;
	if (selected)
		fill_rect(fb, pitch, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 12, y - 2, 296, 12, COL_SELECT);
	uint16_t fg = selected ? COL_TEXT_SEL : COL_TEXT;
	uint16_t vfg = selected ? COL_TEXT_SEL : COL_ACCENT;
	draw_text(fb, pitch, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 16, y, label, fg, 24);
	if (val && *val) {
		int vlen = (int)strlen(val);
		if (vlen > 14) vlen = 14;
		draw_text(fb, pitch, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 304 - vlen * 8, y, val, vfg, vlen);
	}
}

void bmfbneo_osd_frame(uint16_t *fb, int pitch_pixels)
{
	enum bmfbneo_nav nav = bmfbneo_input_poll_nav();
	if (nav != BMFB_NAV_NONE) {
		switch (cur_page) {
		case PAGE_MAIN:    handle_main_action(nav); break;
		case PAGE_BROWSER: handle_browser_action(nav); break;
		case PAGE_ARCADE:  handle_arcade_action(nav); break;
		case PAGE_VIDEO:   handle_video_action(nav); break;
		case PAGE_AUDIO:   handle_audio_action(nav); break;
		case PAGE_SYSTEM:  handle_system_action(nav); break;
		}
	}

	if (!osd_open)
		return;

	/* Background & Header */
	fill_rect(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 0, 0, BMFBNEO_OSD_W, BMFBNEO_OSD_H, COL_BG);
	fill_rect(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 0, 0, BMFBNEO_OSD_W, 20, COL_HEADER);
	draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 8, 6,
	          "BMFBNeo  -  FinalBurn Neo Arcade", COL_TEXT, 38);

	/* Inner frame */
	fill_rect(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 8, 24, 304, 186, COL_PANEL);

	if (cur_page == PAGE_MAIN) {
		int loaded = bmfbneo_is_loaded();
		if (!loaded) {
			draw_menu_row(fb, pitch_pixels, 0, "Load Arcade ROM...", "/fbneo/roms", cur_sel == 0);
			draw_menu_row(fb, pitch_pixels, 1, "Arcade Options", ">", cur_sel == 1);
			draw_menu_row(fb, pitch_pixels, 2, "Video & CRT", ">", cur_sel == 2);
			draw_menu_row(fb, pitch_pixels, 3, "Audio", ">", cur_sel == 3);
			draw_menu_row(fb, pitch_pixels, 4, "System (Reboot / Power)", ">", cur_sel == 4);

			draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 16, 124,
			          "ROMs: /fbneo/roms (.zip .7z)", COL_DIM, 36);
			draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 16, 136,
			          "BIOS: /fbneo/bios (neogeo.zip...)", COL_DIM, 36);
			draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 16, 152,
			          "Pad: Select=Coin  Start=Start", COL_DIM, 36);
			draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 16, 164,
			          "OSD: F1/Esc or Home / Sel+Start", COL_DIM, 36);
		} else {
			char slot_s[16];
			snprintf(slot_s, sizeof(slot_s), "< Slot %d >", bmfb_cfg.state_slot);
			draw_menu_row(fb, pitch_pixels, 0, "Resume Game", "", cur_sel == 0);
			draw_menu_row(fb, pitch_pixels, 1, "Load Arcade ROM...", ">", cur_sel == 1);
			draw_menu_row(fb, pitch_pixels, 2, "Insert Coin (P1)", "", cur_sel == 2);
			draw_menu_row(fb, pitch_pixels, 3, "Save State", slot_s, cur_sel == 3);
			draw_menu_row(fb, pitch_pixels, 4, "Load State", slot_s, cur_sel == 4);
			draw_menu_row(fb, pitch_pixels, 5, "Reset Game", "", cur_sel == 5);
			draw_menu_row(fb, pitch_pixels, 6, "Arcade Options", ">", cur_sel == 6);
			draw_menu_row(fb, pitch_pixels, 7, "Video & CRT", ">", cur_sel == 7);
			draw_menu_row(fb, pitch_pixels, 8, "Audio", ">", cur_sel == 8);
			draw_menu_row(fb, pitch_pixels, 9, "System", ">", cur_sel == 9);
		}
	} else if (cur_page == PAGE_BROWSER) {
		draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 14, 27, browse_dir, COL_ACCENT, 36);
		if (entry_count == 0) {
			draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 16, 54,
			          "No .zip / .7z ROMs found.", COL_DIM, 34);
		} else {
			for (int i = 0; i < VISIBLE_ROWS && (browse_scroll + i) < entry_count; i++) {
				int idx = browse_scroll + i;
				int y = 40 + i * 10;
				int sel = (idx == cur_sel);
				if (sel)
					fill_rect(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 12, y - 1, 296, 10, COL_SELECT);
				char line[48];
				if (entries[idx].is_dir)
					snprintf(line, sizeof(line), "[%.34s]", entries[idx].name);
				else
					snprintf(line, sizeof(line), "%.36s", entries[idx].name);
				draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 16, y,
				          line, sel ? COL_TEXT_SEL : (entries[idx].is_dir ? COL_ACCENT : COL_TEXT), 36);
			}
		}
	} else if (cur_page == PAGE_ARCADE) {
		static const char *const tate_names[3] = { "Normal TV", "TATE 90 CW", "TATE 90 CCW" };
		static const char *const neo_names[3]  = { "MVS Arcade", "AES Console", "UniBIOS" };
		draw_menu_row(fb, pitch_pixels, 0, "Vertical Display", tate_names[bmfb_cfg.tate_mode % 3], cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, 1, "Neo Geo Mode",     neo_names[bmfb_cfg.neogeo_mode % 3], cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, 2, "Hold Start Diag",  bmfb_cfg.diag_input ? "On" : "Off", cur_sel == 2);
		draw_menu_row(fb, pitch_pixels, 3, "Swap P1 / P2",     bmfb_cfg.swap_ports ? "On" : "Off", cur_sel == 3);
		draw_menu_row(fb, pitch_pixels, 4, "Back", "", cur_sel == 4);
	} else if (cur_page == PAGE_VIDEO) {
		int has_res = host_display_resolution_choice();
		draw_menu_row(fb, pitch_pixels, 0, "CRT Scanlines", host_option_int("crt_shader", 0) ? "On" : "Off", cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, 1, "Smooth Filter", host_option_int("smooth", 0) ? "On" : "Off", cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, 2, "CRT Curvature", host_option_int("crt_curvature", 0) ? "On" : "Off", cur_sel == 2);
		if (has_res) {
			draw_menu_row(fb, pitch_pixels, 3, "Resolution", host_option("resolution", "auto"), cur_sel == 3);
			draw_menu_row(fb, pitch_pixels, 4, "Back", "", cur_sel == 4);
		} else {
			draw_menu_row(fb, pitch_pixels, 3, "Back", "", cur_sel == 3);
		}
	} else if (cur_page == PAGE_AUDIO) {
		char vol_s[16];
		snprintf(vol_s, sizeof(vol_s), "%d%%", host_option_int("volume", 100));
		draw_menu_row(fb, pitch_pixels, 0, "Volume",       vol_s, cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, 1, "Audio Output", host_option("audio_out", "auto"), cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, 2, "Back", "", cur_sel == 2);
	} else if (cur_page == PAGE_SYSTEM) {
		draw_menu_row(fb, pitch_pixels, 0, "Save Settings",         "", cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, 1, "Reboot to Boot Menu",   "", cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, 2, "Shut Down Raspberry Pi","", cur_sel == 2);
		draw_menu_row(fb, pitch_pixels, 3, "Back",                  "", cur_sel == 3);
	}

	/* Footer / Status */
	fill_rect(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 0, 214, BMFBNEO_OSD_W, 26, COL_BLACK);
	if (status_banner[0]) {
		draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 8, 218, status_banner, COL_SELECT, 38);
	} else {
		char st[64];
		bmfbneo_get_status(st, sizeof(st));
		draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 8, 218, st, COL_DIM, 38);
	}
	draw_text(fb, pitch_pixels, BMFBNEO_OSD_W, BMFBNEO_OSD_H, 8, 229,
	          "A/Enter:OK  B/Esc:Back  L/R:Page", COL_DIM, 38);
}
