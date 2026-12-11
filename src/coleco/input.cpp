/*
 * input.cpp - keyboard, USB gamepad, mouse spinner, and GPIO input for BMColeco.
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

#include "input.h"
#include "bmcoleco.h"
#include "../host.h"
#include "../usb_hid_keys.h"
#include "GearcolecoCore.h"

#include <string.h>

static const GC_Keys kAllKeys[] = {
	Key_Up, Key_Down, Key_Left, Key_Right,
	Key_Left_Button, Key_Right_Button,
	Key_Blue, Key_Purple,
	Keypad_0, Keypad_1, Keypad_2, Keypad_3, Keypad_4,
	Keypad_5, Keypad_6, Keypad_7, Keypad_8, Keypad_9,
	Keypad_Asterisk, Keypad_Hash
};

enum { kAllKeyCount = (int)(sizeof(kAllKeys) / sizeof(kAllKeys[0])) };

static int prev_pad_combo = 0;
static int prev_pad_home  = 0;
static int prev_pad_qs    = 0;
static int prev_pad_ql    = 0;
static int prev_pad_kpad  = 0;

static enum bmcoleco_nav held_nav = BMC_NAV_NONE;
static double held_since = 0.0;
static double last_repeat = 0.0;

static const double NAV_REPEAT_DELAY = 0.35;
static const double NAV_REPEAT_RATE  = 0.08;

void bmcoleco_input_init(void)
{
	bmcoleco_input_flush();
}

void bmcoleco_input_flush(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed))
		;
	prev_pad_combo = 1;
	prev_pad_home  = 1;
	prev_pad_qs    = 1;
	prev_pad_ql    = 1;
	prev_pad_kpad  = 1;
	held_nav       = BMC_NAV_NONE;
	held_since     = 0.0;
	last_repeat    = 0.0;
}

static void set_key_bit(uint32_t *mask, GC_Keys key)
{
	for (int i = 0; i < kAllKeyCount; i++) {
		if (kAllKeys[i] == key) {
			*mask |= (1u << i);
			return;
		}
	}
}

static void map_pad(int pad, int swap_buttons, uint32_t *mask)
{
	if (pad < 0)
		return;
	if (pad & HOST_PAD_UP)    set_key_bit(mask, Key_Up);
	if (pad & HOST_PAD_DOWN)  set_key_bit(mask, Key_Down);
	if (pad & HOST_PAD_LEFT)  set_key_bit(mask, Key_Left);
	if (pad & HOST_PAD_RIGHT) set_key_bit(mask, Key_Right);

	/* Primary Fire (Left Button) = A (USB Button 0 / Xbox A / PS Cross),
	 * Secondary Fire (Right Button) = B (USB Button 1 / Xbox B / PS Circle). */
	int fire_l = (pad & HOST_PAD_A) != 0;
	int fire_r = (pad & HOST_PAD_B) != 0;
	if (swap_buttons) {
		int tmp = fire_l;
		fire_l = fire_r;
		fire_r = tmp;
	}
	if (fire_l) set_key_bit(mask, Key_Left_Button);
	if (fire_r) set_key_bit(mask, Key_Right_Button);

	/* Quick keypad buttons on gamepad when Select is NOT held for hotkeys. */
	if (!(pad & HOST_PAD_SELECT)) {
		if (pad & HOST_PAD_X)     set_key_bit(mask, Keypad_1);
		if (pad & HOST_PAD_Y)     set_key_bit(mask, Keypad_2);
		if (pad & HOST_PAD_L)     set_key_bit(mask, Keypad_Asterisk);
		if (pad & HOST_PAD_R)     set_key_bit(mask, Keypad_Hash);
		if (pad & HOST_PAD_START) set_key_bit(mask, Keypad_1);
	}
}

static void map_gpio(int gpio, int swap_buttons, uint32_t *mask)
{
	int fire_l = (gpio & HOST_JOY_FIRE) != 0;
	int fire_r = (gpio & HOST_JOY_FIRE2) != 0;
	if (swap_buttons) {
		int tmp = fire_l;
		fire_l = fire_r;
		fire_r = tmp;
	}
	if (gpio & HOST_JOY_UP)    set_key_bit(mask, Key_Up);
	if (gpio & HOST_JOY_DOWN)  set_key_bit(mask, Key_Down);
	if (gpio & HOST_JOY_LEFT)  set_key_bit(mask, Key_Left);
	if (gpio & HOST_JOY_RIGHT) set_key_bit(mask, Key_Right);
	if (fire_l) set_key_bit(mask, Key_Left_Button);
	if (fire_r) set_key_bit(mask, Key_Right_Button);
}

enum bmcoleco_hotkey bmcoleco_input_poll_game(GearcolecoCore *core, int pulse_key)
{
	enum bmcoleco_hotkey hk = BMC_HK_NONE;
	int usage, pressed;
	int p1 = bmc_cfg.swap_ports ? 1 : 0;
	int p2 = bmc_cfg.swap_ports ? 0 : 1;
	uint32_t state[2] = {0, 0};

	/* Discrete keyboard hotkeys. */
	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_F1:
		case K_ESCAPE:
			hk = BMC_HK_MENU;
			break;
		case K_F2:
			hk = BMC_HK_KEYPAD_POPUP;
			break;
		case K_F7:
			hk = BMC_HK_QUICK_SAVE;
			break;
		case K_F8:
			hk = BMC_HK_QUICK_LOAD;
			break;
		case K_F12:
			hk = BMC_HK_HARD_RESET;
			break;
		case K_POWER:
			hk = BMC_HK_POWER_OFF;
			break;
		default:
			break;
		}
	}

	/* Keyboard Player 1: Arrows + Z/LCtrl/Space (Left Fire) + X/LAlt (Right Fire)
	 * + top-row 0-9/- (=*) / = (=#) and Numpad 0-9 / * / / (=#). */
	if (host_key_down(K_UP))    set_key_bit(&state[p1], Key_Up);
	if (host_key_down(K_DOWN))  set_key_bit(&state[p1], Key_Down);
	if (host_key_down(K_LEFT))  set_key_bit(&state[p1], Key_Left);
	if (host_key_down(K_RIGHT)) set_key_bit(&state[p1], Key_Right);
	if (host_key_down(K_LETTER('z')) || host_key_down(K_LCTRL) || host_key_down(K_SPACE))
		set_key_bit(&state[p1], Key_Left_Button);
	if (host_key_down(K_LETTER('x')) || host_key_down(K_LALT))
		set_key_bit(&state[p1], Key_Right_Button);

	if (host_key_down(K_1)     || host_key_down(K_KP_1)) set_key_bit(&state[p1], Keypad_1);
	if (host_key_down(K_1 + 1) || host_key_down(K_KP_2)) set_key_bit(&state[p1], Keypad_2);
	if (host_key_down(K_1 + 2) || host_key_down(K_KP_3)) set_key_bit(&state[p1], Keypad_3);
	if (host_key_down(K_1 + 3) || host_key_down(K_KP_4)) set_key_bit(&state[p1], Keypad_4);
	if (host_key_down(K_1 + 4) || host_key_down(K_KP_5)) set_key_bit(&state[p1], Keypad_5);
	if (host_key_down(K_1 + 5) || host_key_down(K_KP_6)) set_key_bit(&state[p1], Keypad_6);
	if (host_key_down(K_1 + 6) || host_key_down(K_KP_7)) set_key_bit(&state[p1], Keypad_7);
	if (host_key_down(K_1 + 7) || host_key_down(K_KP_8)) set_key_bit(&state[p1], Keypad_8);
	if (host_key_down(K_1 + 8) || host_key_down(K_KP_9)) set_key_bit(&state[p1], Keypad_9);
	if (host_key_down(K_0)     || host_key_down(K_KP_0)) set_key_bit(&state[p1], Keypad_0);
	if (host_key_down(K_MINUS) || host_key_down(K_KP_MULTIPLY)) set_key_bit(&state[p1], Keypad_Asterisk);
	if (host_key_down(K_EQUAL) || host_key_down(K_KP_DIVIDE))   set_key_bit(&state[p1], Keypad_Hash);

	/* Keyboard Player 2: WASD + F/G. */
	if (host_key_down(K_LETTER('w'))) set_key_bit(&state[p2], Key_Up);
	if (host_key_down(K_LETTER('s'))) set_key_bit(&state[p2], Key_Down);
	if (host_key_down(K_LETTER('a'))) set_key_bit(&state[p2], Key_Left);
	if (host_key_down(K_LETTER('d'))) set_key_bit(&state[p2], Key_Right);
	if (host_key_down(K_LETTER('f'))) set_key_bit(&state[p2], Key_Left_Button);
	if (host_key_down(K_LETTER('g'))) set_key_bit(&state[p2], Key_Right_Button);

	/* USB Gamepads. */
	int pad0 = host_pad_state(0);
	int pad1 = host_pad_state(1);

	if (pad0 >= 0) {
		int combo = (pad0 & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START);
		int home  = (pad0 & HOST_PAD_HOME) != 0;
		int qs    = (pad0 & (HOST_PAD_SELECT | HOST_PAD_R)) == (HOST_PAD_SELECT | HOST_PAD_R);
		int ql    = (pad0 & (HOST_PAD_SELECT | HOST_PAD_L)) == (HOST_PAD_SELECT | HOST_PAD_L);
		int kpad  = (pad0 & (HOST_PAD_SELECT | HOST_PAD_Y)) == (HOST_PAD_SELECT | HOST_PAD_Y);

		if ((combo && !prev_pad_combo) || (home && !prev_pad_home))
			hk = BMC_HK_MENU;
		else if (kpad && !prev_pad_kpad)
			hk = BMC_HK_KEYPAD_POPUP;
		else if (qs && !prev_pad_qs)
			hk = BMC_HK_QUICK_SAVE;
		else if (ql && !prev_pad_ql)
			hk = BMC_HK_QUICK_LOAD;

		prev_pad_combo = combo;
		prev_pad_home  = home;
		prev_pad_qs    = qs;
		prev_pad_ql    = ql;
		prev_pad_kpad  = kpad;

		map_pad(pad0, bmc_cfg.swap_buttons, &state[p1]);
	} else {
		prev_pad_combo = 0;
		prev_pad_home  = 0;
		prev_pad_qs    = 0;
		prev_pad_ql    = 0;
		prev_pad_kpad  = 0;
	}

	if (pad1 >= 0)
		map_pad(pad1, bmc_cfg.swap_buttons, &state[p2]);

	/* GPIO 2-button joysticks. */
	map_gpio(host_gpio_joystick(0), bmc_cfg.swap_buttons, &state[p1]);
	map_gpio(host_gpio_joystick(1), bmc_cfg.swap_buttons, &state[p2]);

	/* Virtual keypad pulse from OSD. */
	if (pulse_key > 0)
		set_key_bit(&state[p1], (GC_Keys)pulse_key);

	/* Apply combined controller state to GearcolecoCore. */
	if (core) {
		for (int c = 0; c < 2; c++) {
			GC_Controllers ctrl = (c == 0) ? Controller_1 : Controller_2;
			for (int i = 0; i < kAllKeyCount; i++) {
				if (state[c] & (1u << i))
					core->KeyPressed(ctrl, kAllKeys[i]);
				else
					core->KeyReleased(ctrl, kAllKeys[i]);
			}
		}

		/* USB Mouse -> Roller Controller / Turbo Spinner. */
		int dx = 0, dy = 0;
		unsigned mbtn = host_mouse(&dx, &dy);
		if (dx != 0)
			core->Spinner1(dx);
		if (dy != 0)
			core->Spinner2(dy);
		if (mbtn & HOST_MOUSE_LEFT)
			core->KeyPressed(Controller_1, Key_Left_Button);
		if (mbtn & HOST_MOUSE_RIGHT)
			core->KeyPressed(Controller_1, Key_Right_Button);
	}

	return hk;
}

static enum bmcoleco_nav poll_pad_gpio_nav_level(void)
{
	int pad = host_pad_state(0);
	int gpio = host_gpio_joystick(0);

	if (pad >= 0) {
		int combo = (pad & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START);
		if (combo || (pad & HOST_PAD_HOME)) return BMC_NAV_MENU;
		if (pad & HOST_PAD_UP)    return BMC_NAV_UP;
		if (pad & HOST_PAD_DOWN)  return BMC_NAV_DOWN;
		if (pad & HOST_PAD_LEFT)  return BMC_NAV_LEFT;
		if (pad & HOST_PAD_RIGHT) return BMC_NAV_RIGHT;
		if (pad & HOST_PAD_A)     return BMC_NAV_OK;
		if (pad & HOST_PAD_B)     return BMC_NAV_BACK;
		if (pad & HOST_PAD_L)     return BMC_NAV_PGUP;
		if (pad & HOST_PAD_R)     return BMC_NAV_PGDN;
	}

	if (gpio & HOST_JOY_UP)    return BMC_NAV_UP;
	if (gpio & HOST_JOY_DOWN)  return BMC_NAV_DOWN;
	if (gpio & HOST_JOY_LEFT)  return BMC_NAV_LEFT;
	if (gpio & HOST_JOY_RIGHT) return BMC_NAV_RIGHT;
	if (gpio & HOST_JOY_FIRE)  return BMC_NAV_OK;
	if (gpio & HOST_JOY_FIRE2) return BMC_NAV_BACK;

	return BMC_NAV_NONE;
}

enum bmcoleco_nav bmcoleco_input_poll_nav(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_UP:       return BMC_NAV_UP;
		case K_DOWN:     return BMC_NAV_DOWN;
		case K_LEFT:     return BMC_NAV_LEFT;
		case K_RIGHT:    return BMC_NAV_RIGHT;
		case K_RETURN:
		case K_KP_ENTER:
		case K_SPACE:
		case K_LETTER('z'):
			return BMC_NAV_OK;
		case K_BACKSPACE:
		case K_LETTER('x'):
			return BMC_NAV_BACK;
		case K_F1:
		case K_ESCAPE:
			return BMC_NAV_MENU;
		case K_PAGEUP:   return BMC_NAV_PGUP;
		case K_PAGEDOWN: return BMC_NAV_PGDN;
		case K_POWER:
			host_power_off();
			break;
		default:
			break;
		}
	}

	enum bmcoleco_nav level = poll_pad_gpio_nav_level();
	double now = host_time();

	if (level == BMC_NAV_NONE) {
		held_nav = BMC_NAV_NONE;
		return BMC_NAV_NONE;
	}

	if (level != held_nav) {
		held_nav = level;
		held_since = now;
		last_repeat = now;
		return level;
	}

	if (level == BMC_NAV_UP || level == BMC_NAV_DOWN ||
	    level == BMC_NAV_LEFT || level == BMC_NAV_RIGHT ||
	    level == BMC_NAV_PGUP || level == BMC_NAV_PGDN) {
		if (now - held_since >= NAV_REPEAT_DELAY &&
		    now - last_repeat >= NAV_REPEAT_RATE) {
			last_repeat = now;
			return level;
		}
	}

	return BMC_NAV_NONE;
}
