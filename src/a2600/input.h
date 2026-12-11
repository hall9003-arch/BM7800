/*
 * input.h - keyboard, USB gamepad, mouse paddle, and GPIO input for BM2600.
 */

#ifndef BM2600_INPUT_H_
#define BM2600_INPUT_H_

class Console;
class OSystem;

enum bm2600_nav {
	BM26_NAV_NONE = 0,
	BM26_NAV_UP,
	BM26_NAV_DOWN,
	BM26_NAV_LEFT,
	BM26_NAV_RIGHT,
	BM26_NAV_OK,
	BM26_NAV_BACK,
	BM26_NAV_MENU,
	BM26_NAV_PGUP,
	BM26_NAV_PGDN
};

enum bm2600_hotkey {
	BM26_HK_NONE = 0,
	BM26_HK_MENU,
	BM26_HK_QUICK_SAVE,
	BM26_HK_QUICK_LOAD,
	BM26_HK_HARD_RESET,
	BM26_HK_TOGGLE_COLOR,
	BM26_HK_TOGGLE_LEFT_DIFF,
	BM26_HK_TOGGLE_RIGHT_DIFF,
	BM26_HK_POWER_OFF
};

void bm2600_input_init(void);
void bm2600_input_flush(void);

/* Polls all input devices, updates Stella Event state (joysticks, paddles,
 * console switches), and returns any triggered hotkey. */
enum bm2600_hotkey bm2600_input_poll_game(OSystem *osystem, Console *console,
                                          int pulse_reset, int pulse_select);

/* Polls debounced/auto-repeating navigation input for the OSD menu/browser. */
enum bm2600_nav bm2600_input_poll_nav(void);

#endif /* BM2600_INPUT_H_ */
