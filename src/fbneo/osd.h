/*
 * osd.h - BMFBNeo RGB565 on-screen menu and SD/USB arcade ROM browser.
 */

#ifndef BMFBNEO_OSD_H_
#define BMFBNEO_OSD_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void bmfbneo_osd_init(void);
void bmfbneo_osd_open(void);
void bmfbneo_osd_close(void);
int bmfbneo_osd_is_open(void);

/* Runs one OSD frame (polls nav input and draws into RGB565 buffer). */
void bmfbneo_osd_frame(uint16_t *fb, int pitch_pixels);

/* Draws a bottom-centered RGB565 toast banner onto any game resolution. */
void bmfbneo_osd_draw_toast(uint16_t *fb, int pitch_pixels, int view_w,
                            int view_h, const char *text);

#ifdef __cplusplus
}
#endif

#endif /* BMFBNEO_OSD_H_ */
