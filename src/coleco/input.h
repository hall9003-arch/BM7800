/*
 * input.h - keyboard, USB gamepad, mouse spinner, and GPIO input for BMColeco.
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

#ifndef BMCOLECO_INPUT_H_
#define BMCOLECO_INPUT_H_

#include <stdint.h>

class GearcolecoCore;

enum bmcoleco_nav {
	BMC_NAV_NONE = 0,
	BMC_NAV_UP,
	BMC_NAV_DOWN,
	BMC_NAV_LEFT,
	BMC_NAV_RIGHT,
	BMC_NAV_OK,
	BMC_NAV_BACK,
	BMC_NAV_MENU,
	BMC_NAV_PGUP,
	BMC_NAV_PGDN
};

enum bmcoleco_hotkey {
	BMC_HK_NONE = 0,
	BMC_HK_MENU,
	BMC_HK_QUICK_SAVE,
	BMC_HK_QUICK_LOAD,
	BMC_HK_HARD_RESET,
	BMC_HK_KEYPAD_POPUP,
	BMC_HK_POWER_OFF
};

void bmcoleco_input_init(void);
void bmcoleco_input_flush(void);

/* Polls all input devices, updates GearcolecoCore controller & spinner state,
 * and returns any triggered hotkey action. */
enum bmcoleco_hotkey bmcoleco_input_poll_game(GearcolecoCore *core, int pulse_key);

/* Polls debounced/auto-repeating navigation input for the OSD menu/browser. */
enum bmcoleco_nav bmcoleco_input_poll_nav(void);

#endif /* BMCOLECO_INPUT_H_ */
