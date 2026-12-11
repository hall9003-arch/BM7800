/*
 * input.h - keyboard, USB gamepad, and 2-button GPIO joystick input for BM7800.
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

#ifndef BM7800_PORT_INPUT_H_
#define BM7800_PORT_INPUT_H_

#include <stdint.h>
#include "../host.h"

#ifdef __cplusplus
extern "C" {
#endif

/* OSD navigation actions returned by bm7800_input_poll_nav(). */
enum bm7800_nav {
	BM_NAV_NONE = 0,
	BM_NAV_UP,
	BM_NAV_DOWN,
	BM_NAV_LEFT,
	BM_NAV_RIGHT,
	BM_NAV_OK,
	BM_NAV_BACK,
	BM_NAV_MENU,
	BM_NAV_PGUP,
	BM_NAV_PGDN
};

/* Hotkey actions triggered during live gameplay. */
enum bm7800_hotkey {
	BM_HK_NONE = 0,
	BM_HK_MENU,
	BM_HK_QUICK_SAVE,
	BM_HK_QUICK_LOAD,
	BM_HK_HARD_RESET,
	BM_HK_TOGGLE_LEFT_DIFF,
	BM_HK_TOGGLE_RIGHT_DIFF,
	BM_HK_POWER_OFF
};

void bm7800_input_init(void);

/* Reads all connected keyboards, USB gamepads, and GPIO joysticks to fill
 * ProSystem's 17-byte input array. Returns any triggered hotkey action. */
enum bm7800_hotkey bm7800_input_poll_game(uint8_t out_input[17]);

/* Reads debounced/auto-repeating navigation input for the OSD menu/browser. */
enum bm7800_nav bm7800_input_poll_nav(void);

/* Clears held edge-detection state when transitioning between game and OSD. */
void bm7800_input_flush(void);

/* Maps raw gamepad state + config flags into P1/P2/console bits (testable on PC). */
void bm7800_input_map_pad(int pad_state, const struct host_pad_input *pad_in,
                          int port, int swap_buttons, int dual_stick,
                          uint8_t out_input[17]);

#ifdef __cplusplus
}
#endif

#endif /* BM7800_PORT_INPUT_H_ */
