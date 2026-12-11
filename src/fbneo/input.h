/*
 * input.h - BMFBNeo input mapping (6-button arcade gamepads, keyboard, GPIO, mouse).
 */

#ifndef BMFBNEO_INPUT_H_
#define BMFBNEO_INPUT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum bmfbneo_nav {
	BMFB_NAV_NONE = 0,
	BMFB_NAV_UP,
	BMFB_NAV_DOWN,
	BMFB_NAV_LEFT,
	BMFB_NAV_RIGHT,
	BMFB_NAV_ACCEPT,
	BMFB_NAV_BACK,
	BMFB_NAV_PGUP,
	BMFB_NAV_PGDN
};

void bmfbneo_input_init(void);
void bmfbneo_input_poll_frame(int osd_open);

/* Libretro input query callbacks */
int16_t bmfbneo_input_state(unsigned port, unsigned device, unsigned index,
                            unsigned id);

/* One-shot hotkey requests polled by main loop */
int bmfbneo_input_take_osd_toggle(void);
int bmfbneo_input_take_quick_save(void);
int bmfbneo_input_take_quick_load(void);
int bmfbneo_input_take_reset(void);

/* Inject a virtual coin press (from OSD) */
void bmfbneo_input_inject_coin(int player);

/* OSD navigation poll */
enum bmfbneo_nav bmfbneo_input_poll_nav(void);

#ifdef __cplusplus
}
#endif

#endif /* BMFBNEO_INPUT_H_ */
