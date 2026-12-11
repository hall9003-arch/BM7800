/*
 * input.c - keyboard, USB gamepad, and 2-button GPIO joystick input for BM7800.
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
 *
 * ProSystem 17-byte input layout:
 *   0: P1 Right   1: P1 Left   2: P1 Down   3: P1 Up   4: P1 Btn1   5: P1 Btn2
 *   6: P2 Right   7: P2 Left   8: P2 Down   9: P2 Up  10: P2 Btn1  11: P2 Btn2
 *  12: Console Reset
 *  13: Console Select
 *  14: Console Pause
 *  15: Left Difficulty  (1 = B/Beginner, 0 = A/Advanced)
 *  16: Right Difficulty (1 = B/Beginner, 0 = A/Advanced)
 */

#include "input.h"
#include "bm7800.h"
#include "../host.h"
#include "../usb_hid_keys.h"

#include <string.h>

/* Edge-detection state for gamepad combos and OSD auto-repeat. */
static int prev_pad_combo = 0;
static int prev_pad_home  = 0;
static int prev_pad_qs    = 0;
static int prev_pad_ql    = 0;

/* OSD navigation repeat state */
static enum bm7800_nav held_nav = BM_NAV_NONE;
static double held_since = 0.0;
static double last_repeat = 0.0;

static const double NAV_REPEAT_DELAY = 0.35;
static const double NAV_REPEAT_RATE  = 0.08;

void bm7800_input_init(void)
{
	bm7800_input_flush();
}

void bm7800_input_flush(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed))
		;
	prev_pad_combo = 1;
	prev_pad_home  = 1;
	prev_pad_qs    = 1;
	prev_pad_ql    = 1;
	held_nav       = BM_NAV_NONE;
	held_since     = 0.0;
	last_repeat    = 0.0;
}

static int axis_dir(const struct host_pad_axis *ax)
{
	if (ax->maximum <= ax->minimum)
		return 0;
	int centre = (ax->minimum + ax->maximum) / 2;
	int thresh = (ax->maximum - ax->minimum) / 4;
	if (ax->value < centre - thresh)
		return -1;
	if (ax->value > centre + thresh)
		return 1;
	return 0;
}

void bm7800_input_map_pad(int pad_state, const struct host_pad_input *pad_in,
                          int port, int swap_buttons, int dual_stick,
                          uint8_t out_input[17])
{
	int base;
	int btn1, btn2;

	if (pad_state < 0 || port < 0 || port > 1)
		return;

	base = port * 6;
	if (pad_state & HOST_PAD_RIGHT) out_input[base + 0] = 1;
	if (pad_state & HOST_PAD_LEFT)  out_input[base + 1] = 1;
	if (pad_state & HOST_PAD_DOWN)  out_input[base + 2] = 1;
	if (pad_state & HOST_PAD_UP)    out_input[base + 3] = 1;

	/* Standard 2-button ProLine layout: B/Y = Button 1, A/X = Button 2
	 * (or swapped when swap_buttons=1). */
	btn1 = (pad_state & (HOST_PAD_B | HOST_PAD_Y)) != 0;
	btn2 = (pad_state & (HOST_PAD_A | HOST_PAD_X)) != 0;
	if (swap_buttons) {
		int tmp = btn1;
		btn1 = btn2;
		btn2 = tmp;
	}
	if (btn1) out_input[base + 4] = 1;
	if (btn2) out_input[base + 5] = 1;

	/* Player 1 pad also drives Atari 7800 console switches (when Select isn't
	 * held for a hotkey combo). */
	if (port == 0) {
		int sel = (pad_state & HOST_PAD_SELECT) != 0;
		int st  = (pad_state & HOST_PAD_START) != 0;
		if (sel && !st && !(pad_state & (HOST_PAD_L | HOST_PAD_R)))
			out_input[13] = 1; /* Console Select */
		if (st && !sel)
			out_input[14] = 1; /* Console Pause */
		if (sel && (pad_state & HOST_PAD_X))
			out_input[12] = 1; /* Console Reset */

		/* Dual-stick mode (Robotron: 2084): right stick axes 2/3 -> P2 dirs. */
		if (dual_stick && pad_in != NULL && (pad_in->axis_mask & 0x0C) == 0x0C) {
			int rx = axis_dir(&pad_in->axes[2]);
			int ry = axis_dir(&pad_in->axes[3]);
			if (rx > 0) out_input[6] = 1;
			if (rx < 0) out_input[7] = 1;
			if (ry > 0) out_input[8] = 1;
			if (ry < 0) out_input[9] = 1;
		}
	}
}

static void map_gpio_port(int gpio_bits, int port, uint8_t out_input[17])
{
	int base = port * 6;
	if (gpio_bits & HOST_JOY_RIGHT) out_input[base + 0] = 1;
	if (gpio_bits & HOST_JOY_LEFT)  out_input[base + 1] = 1;
	if (gpio_bits & HOST_JOY_DOWN)  out_input[base + 2] = 1;
	if (gpio_bits & HOST_JOY_UP)    out_input[base + 3] = 1;
	if (gpio_bits & HOST_JOY_FIRE)  out_input[base + 4] = 1;
	if (gpio_bits & HOST_JOY_FIRE2) out_input[base + 5] = 1;
}

enum bm7800_hotkey bm7800_input_poll_game(uint8_t out_input[17])
{
	enum bm7800_hotkey hk = BM_HK_NONE;
	int usage, pressed;
	int p1_slot = bm_cfg.swap_ports ? 1 : 0;
	int p2_slot = bm_cfg.swap_ports ? 0 : 1;
	int pad0, pad1;

	memset(out_input, 0, 17);

	/* Latch difficulty switch positions (B=1, A=0). */
	out_input[15] = (uint8_t)(bm_cfg.left_diff ? 1 : 0);
	out_input[16] = (uint8_t)(bm_cfg.right_diff ? 1 : 0);

	/* Process discrete keyboard events for hotkeys. */
	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_F1:
		case K_ESCAPE:
			hk = BM_HK_MENU;
			break;
		case K_F5:
			hk = BM_HK_TOGGLE_LEFT_DIFF;
			break;
		case K_F6:
			hk = BM_HK_TOGGLE_RIGHT_DIFF;
			break;
		case K_F7:
			hk = BM_HK_QUICK_SAVE;
			break;
		case K_F8:
			hk = BM_HK_QUICK_LOAD;
			break;
		case K_F12:
			hk = BM_HK_HARD_RESET;
			break;
		case K_POWER:
			hk = BM_HK_POWER_OFF;
			break;
		default:
			break;
		}
	}

	/* Keyboard P1 (Arrows + Z/LCtrl/Space = Btn1, X/LAlt = Btn2). */
	{
		int b1 = p1_slot * 6;
		if (host_key_down(K_RIGHT)) out_input[b1 + 0] = 1;
		if (host_key_down(K_LEFT))  out_input[b1 + 1] = 1;
		if (host_key_down(K_DOWN))  out_input[b1 + 2] = 1;
		if (host_key_down(K_UP))    out_input[b1 + 3] = 1;
		if (host_key_down(K_LETTER('z')) || host_key_down(K_LCTRL) || host_key_down(K_SPACE))
			out_input[b1 + 4] = 1;
		if (host_key_down(K_LETTER('x')) || host_key_down(K_LALT))
			out_input[b1 + 5] = 1;
	}

	/* Keyboard P2 (WASD + F = Btn1, G = Btn2). */
	{
		int b2 = p2_slot * 6;
		if (host_key_down(K_LETTER('d'))) out_input[b2 + 0] = 1;
		if (host_key_down(K_LETTER('a'))) out_input[b2 + 1] = 1;
		if (host_key_down(K_LETTER('s'))) out_input[b2 + 2] = 1;
		if (host_key_down(K_LETTER('w'))) out_input[b2 + 3] = 1;
		if (host_key_down(K_LETTER('f'))) out_input[b2 + 4] = 1;
		if (host_key_down(K_LETTER('g'))) out_input[b2 + 5] = 1;
	}

	/* Keyboard Atari 7800 console switches. */
	if (host_key_down(K_F2))
		out_input[12] = 1; /* Reset */
	if (host_key_down(K_F3))
		out_input[13] = 1; /* Select */
	if (host_key_down(K_F4) || host_key_down(K_LETTER('p')) || host_key_down(K_PAUSE))
		out_input[14] = 1; /* Pause */

	/* USB Gamepads. */
	pad0 = host_pad_state(0);
	pad1 = host_pad_state(1);

	if (pad0 >= 0) {
		struct host_pad_input pi0;
		const struct host_pad_input *pi0_ptr = host_pad_input(0, &pi0) ? &pi0 : NULL;
		int combo = (pad0 & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START);
		int home  = (pad0 & HOST_PAD_HOME) != 0;
		int qs    = (pad0 & (HOST_PAD_SELECT | HOST_PAD_R)) == (HOST_PAD_SELECT | HOST_PAD_R);
		int ql    = (pad0 & (HOST_PAD_SELECT | HOST_PAD_L)) == (HOST_PAD_SELECT | HOST_PAD_L);

		if ((combo && !prev_pad_combo) || (home && !prev_pad_home))
			hk = BM_HK_MENU;
		else if (qs && !prev_pad_qs)
			hk = BM_HK_QUICK_SAVE;
		else if (ql && !prev_pad_ql)
			hk = BM_HK_QUICK_LOAD;

		prev_pad_combo = combo;
		prev_pad_home  = home;
		prev_pad_qs    = qs;
		prev_pad_ql    = ql;

		bm7800_input_map_pad(pad0, pi0_ptr, p1_slot, bm_cfg.swap_buttons,
		                     bm_cfg.dual_stick, out_input);
	} else {
		prev_pad_combo = 0;
		prev_pad_home  = 0;
		prev_pad_qs    = 0;
		prev_pad_ql    = 0;
	}

	if (pad1 >= 0) {
		struct host_pad_input pi1;
		const struct host_pad_input *pi1_ptr = host_pad_input(1, &pi1) ? &pi1 : NULL;
		bm7800_input_map_pad(pad1, pi1_ptr, p2_slot, bm_cfg.swap_buttons, 0, out_input);
	}

	/* 2-button Atari 7800 ProLine GPIO joysticks. */
	map_gpio_port(host_gpio_joystick(0), p1_slot, out_input);
	map_gpio_port(host_gpio_joystick(1), p2_slot, out_input);

	return hk;
}

static enum bm7800_nav poll_pad_gpio_nav_level(void)
{
	int pad = host_pad_state(0);
	int gpio = host_gpio_joystick(0);

	if (pad >= 0) {
		int combo = (pad & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START);
		if (combo || (pad & HOST_PAD_HOME)) return BM_NAV_MENU;
		if (pad & HOST_PAD_UP)    return BM_NAV_UP;
		if (pad & HOST_PAD_DOWN)  return BM_NAV_DOWN;
		if (pad & HOST_PAD_LEFT)  return BM_NAV_LEFT;
		if (pad & HOST_PAD_RIGHT) return BM_NAV_RIGHT;
		if (pad & HOST_PAD_A)     return BM_NAV_OK;
		if (pad & HOST_PAD_B)     return BM_NAV_BACK;
		if (pad & HOST_PAD_L)     return BM_NAV_PGUP;
		if (pad & HOST_PAD_R)     return BM_NAV_PGDN;
	}

	if (gpio & HOST_JOY_UP)    return BM_NAV_UP;
	if (gpio & HOST_JOY_DOWN)  return BM_NAV_DOWN;
	if (gpio & HOST_JOY_LEFT)  return BM_NAV_LEFT;
	if (gpio & HOST_JOY_RIGHT) return BM_NAV_RIGHT;
	if (gpio & HOST_JOY_FIRE)  return BM_NAV_OK;
	if (gpio & HOST_JOY_FIRE2) return BM_NAV_BACK;

	return BM_NAV_NONE;
}

enum bm7800_nav bm7800_input_poll_nav(void)
{
	int usage, pressed;
	enum bm7800_nav level;
	double now;

	/* Keyboard events take priority and fire cleanly on key-down. */
	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_UP:       return BM_NAV_UP;
		case K_DOWN:     return BM_NAV_DOWN;
		case K_LEFT:     return BM_NAV_LEFT;
		case K_RIGHT:    return BM_NAV_RIGHT;
		case K_RETURN:
		case K_KP_ENTER:
		case K_SPACE:
		case K_LETTER('z'):
			return BM_NAV_OK;
		case K_BACKSPACE:
		case K_LETTER('x'):
			return BM_NAV_BACK;
		case K_F1:
		case K_ESCAPE:
			return BM_NAV_MENU;
		case K_PAGEUP:   return BM_NAV_PGUP;
		case K_PAGEDOWN: return BM_NAV_PGDN;
		case K_POWER:
			host_power_off();
			break;
		default:
			break;
		}
	}

	/* Gamepad / GPIO navigation with edge detection and repeat for directions. */
	level = poll_pad_gpio_nav_level();
	now = host_time();

	if (level == BM_NAV_NONE) {
		held_nav = BM_NAV_NONE;
		return BM_NAV_NONE;
	}

	if (level != held_nav) {
		held_nav = level;
		held_since = now;
		last_repeat = now;
		return level;
	}

	/* Only auto-repeat directional / paging navigation. */
	if (level == BM_NAV_UP || level == BM_NAV_DOWN ||
	    level == BM_NAV_LEFT || level == BM_NAV_RIGHT ||
	    level == BM_NAV_PGUP || level == BM_NAV_PGDN) {
		if (now - held_since >= NAV_REPEAT_DELAY &&
		    now - last_repeat >= NAV_REPEAT_RATE) {
			last_repeat = now;
			return level;
		}
	}

	return BM_NAV_NONE;
}
