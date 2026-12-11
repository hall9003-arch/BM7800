/*
 * osd.h - on-screen menu, cartridge browser, and status overlay for BM7800.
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

#ifndef BM7800_PORT_OSD_H_
#define BM7800_PORT_OSD_H_

#include <stdint.h>
#include "input.h"

#ifdef __cplusplus
extern "C" {
#endif

void bm7800_osd_init(void);
int bm7800_osd_is_open(void);
void bm7800_osd_open_menu(void);
void bm7800_osd_open_browser(void);
void bm7800_osd_close(void);

/* Handles one navigation event while OSD is open. */
void bm7800_osd_handle_nav(enum bm7800_nav nav);

/* Renders the active OSD page into the 8-bit indexed framebuffer (view_w x view_h). */
void bm7800_osd_render(uint8_t *fb, int pitch, int view_x, int view_y, int view_w, int view_h);

/* Draws a short toast banner over live gameplay. */
void bm7800_osd_draw_toast(uint8_t *fb, int pitch, int view_x, int view_y,
                           int view_w, int view_h, const char *text);

/* Helper exposed for unit testing ROM extension filtering. */
int bm7800_is_rom_filename(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* BM7800_PORT_OSD_H_ */
