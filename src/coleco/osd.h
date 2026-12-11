/*
 * osd.h - on-screen menu, cartridge browser, and virtual keypad for BMColeco.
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

#ifndef BMCOLECO_OSD_H_
#define BMCOLECO_OSD_H_

#include <stdint.h>
#include "input.h"

/* Dedicated OSD palette indices (240..255) that never collide with TMS9918A (0..15)
 * or F18A (0..63). */
#define BMC_COL_BG      240
#define BMC_COL_PANEL   241
#define BMC_COL_BORDER  242
#define BMC_COL_TEXT    243
#define BMC_COL_MUTED   244
#define BMC_COL_HEADER  245
#define BMC_COL_SEL_BG  246
#define BMC_COL_ACCENT  247
#define BMC_COL_OK      248
#define BMC_COL_WARN    249

void bmcoleco_osd_init(void);
int  bmcoleco_osd_is_open(void);
void bmcoleco_osd_open_menu(void);
void bmcoleco_osd_open_browser(void);
void bmcoleco_osd_open_keypad(void);
void bmcoleco_osd_close(void);

void bmcoleco_osd_handle_nav(enum bmcoleco_nav nav);
void bmcoleco_osd_render(uint8_t *fb, int pitch, int view_x, int view_y,
                         int view_w, int view_h);
void bmcoleco_osd_draw_toast(uint8_t *fb, int pitch, int view_x, int view_y,
                             int view_w, int view_h, const char *message);

int  bmcoleco_is_rom_filename(const char *name);

#endif /* BMCOLECO_OSD_H_ */
