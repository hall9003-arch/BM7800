/*
 * osd.h - on-screen menu and ROM browser for BM2600 (Atari 2600 / Stella).
 */

#ifndef BM2600_OSD_H_
#define BM2600_OSD_H_

#include "input.h"
#include <stdint.h>

/* OSD palette indices (installed in palette slots 240..249 while OSD is open) */
#define BM26_COL_BG     240
#define BM26_COL_PANEL  241
#define BM26_COL_BORDER 242
#define BM26_COL_TEXT   243
#define BM26_COL_MUTED  244
#define BM26_COL_HEADER 245
#define BM26_COL_SEL_BG 246
#define BM26_COL_ACCENT 247
#define BM26_COL_OK     248
#define BM26_COL_WARN   249

void bm2600_osd_init(void);
void bm2600_osd_open_menu(void);
void bm2600_osd_open_browser(void);
void bm2600_osd_close(void);
int  bm2600_osd_is_open(void);

void bm2600_osd_handle_nav(enum bm2600_nav nav);

void bm2600_osd_render(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh);
void bm2600_osd_draw_toast(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                           const char *msg);

#endif /* BM2600_OSD_H_ */
