/*
 * input.cpp - keyboard, USB gamepad, mouse paddle, and GPIO input for BM2600.
 *
 * BM2600 - A bare metal Atari 2600 emulator for Raspberry Pi 4 and 5
 * Powered by Stella (GPL-2.0)
 */

#include "input.h"
#include "bm2600.h"
#include "../host.h"
#include "../usb_hid_keys.h"

#include "Console.hxx"
#include "Control.hxx"
#include "Event.hxx"
#include "OSystem.hxx"
#include "Paddles.hxx"

#include <string.h>

static int prev_pad_combo = 0;
static int prev_pad_home  = 0;
static int prev_pad_qs    = 0;
static int prev_pad_ql    = 0;

static enum bm2600_nav held_nav = BM26_NAV_NONE;
static double held_since  = 0.0;
static double last_repeat = 0.0;

static const double NAV_REPEAT_DELAY = 0.35;
static const double NAV_REPEAT_RATE  = 0.08;

void bm2600_input_init(void)
{
	bm2600_input_flush();
}

void bm2600_input_flush(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed))
		;
	prev_pad_combo = 1;
	prev_pad_home  = 1;
	prev_pad_qs    = 1;
	prev_pad_ql    = 1;
	held_nav       = BM26_NAV_NONE;
	held_since     = 0.0;
	last_repeat    = 0.0;
}

struct joy_state {
	int up, down, left, right;
	int fire, fire5;
};

static void merge_pad_joy(int pad, int is_genesis, struct joy_state *j)
{
	if (pad < 0)
		return;
	if (pad & HOST_PAD_UP)    j->up = 1;
	if (pad & HOST_PAD_DOWN)  j->down = 1;
	if (pad & HOST_PAD_LEFT)  j->left = 1;
	if (pad & HOST_PAD_RIGHT) j->right = 1;

	/* Primary Fire = A (USB Button 0 / Xbox A / PS Cross / 1-button USB joystick).
	 * On Genesis/BoosterGrip pads, B maps to secondary Fire5; on standard
	 * 1-button Atari 2600 games, both A and B trigger primary Fire for convenience. */
	if (pad & HOST_PAD_A)
		j->fire = 1;
	if (pad & HOST_PAD_B) {
		if (is_genesis)
			j->fire5 = 1;
		else
			j->fire = 1;
	}
}

static void merge_gpio_joy(int gpio, int is_genesis, struct joy_state *j)
{
	if (gpio & HOST_JOY_UP)    j->up = 1;
	if (gpio & HOST_JOY_DOWN)  j->down = 1;
	if (gpio & HOST_JOY_LEFT)  j->left = 1;
	if (gpio & HOST_JOY_RIGHT) j->right = 1;
	if (gpio & HOST_JOY_FIRE)  j->fire = 1;
	if (gpio & HOST_JOY_FIRE2) {
		if (is_genesis)
			j->fire5 = 1;
		else
			j->fire = 1;
	}
}

enum bm2600_hotkey bm2600_input_poll_game(OSystem *osystem, Console *console,
                                          int pulse_reset, int pulse_select)
{
	enum bm2600_hotkey hk = BM26_HK_NONE;
	int usage, pressed;
	int p1 = bm26_cfg.swap_ports ? 1 : 0;
	int p2 = bm26_cfg.swap_ports ? 0 : 1;

	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_F1:
		case K_ESCAPE:
			hk = BM26_HK_MENU;
			break;
		case K_F4:
			hk = BM26_HK_TOGGLE_COLOR;
			break;
		case K_F5:
			hk = BM26_HK_TOGGLE_LEFT_DIFF;
			break;
		case K_F6:
			hk = BM26_HK_TOGGLE_RIGHT_DIFF;
			break;
		case K_F7:
			hk = BM26_HK_QUICK_SAVE;
			break;
		case K_F8:
			hk = BM26_HK_QUICK_LOAD;
			break;
		case K_F12:
			hk = BM26_HK_HARD_RESET;
			break;
		case K_POWER:
			hk = BM26_HK_POWER_OFF;
			break;
		default:
			break;
		}
	}

	if (!osystem || !console)
		return hk;

	Controller::Type ltype = console->controller(Controller::Left).type();
	Controller::Type rtype = console->controller(Controller::Right).type();
	int is_gen[2] = {
		(ltype == Controller::Genesis || ltype == Controller::BoosterGrip),
		(rtype == Controller::Genesis || rtype == Controller::BoosterGrip)
	};

	struct joy_state j[2];
	memset(j, 0, sizeof(j));

	/* Keyboard Player 1: Arrows + Z / LCtrl / Space (Fire) + X / LAlt (Fire2). */
	if (host_key_down(K_UP))    j[p1].up = 1;
	if (host_key_down(K_DOWN))  j[p1].down = 1;
	if (host_key_down(K_LEFT))  j[p1].left = 1;
	if (host_key_down(K_RIGHT)) j[p1].right = 1;
	if (host_key_down(K_LETTER('z')) || host_key_down(K_LCTRL) || host_key_down(K_SPACE))
		j[p1].fire = 1;
	if (host_key_down(K_LETTER('x')) || host_key_down(K_LALT)) {
		if (is_gen[p1]) j[p1].fire5 = 1;
		else j[p1].fire = 1;
	}

	/* Keyboard Player 2: WASD + F / G. */
	if (host_key_down(K_LETTER('w'))) j[p2].up = 1;
	if (host_key_down(K_LETTER('s'))) j[p2].down = 1;
	if (host_key_down(K_LETTER('a'))) j[p2].left = 1;
	if (host_key_down(K_LETTER('d'))) j[p2].right = 1;
	if (host_key_down(K_LETTER('f'))) j[p2].fire = 1;
	if (host_key_down(K_LETTER('g'))) {
		if (is_gen[p2]) j[p2].fire5 = 1;
		else j[p2].fire = 1;
	}

	/* Console switches from keyboard & OSD pulses. */
	int con_reset  = pulse_reset  || host_key_down(K_F2);
	int con_select = pulse_select || host_key_down(K_F3);

	/* USB Gamepads. */
	int pad0 = host_pad_state(0);
	int pad1 = host_pad_state(1);

	if (pad0 >= 0) {
		int sel   = (pad0 & HOST_PAD_SELECT) != 0;
		int st    = (pad0 & HOST_PAD_START) != 0;
		int combo = sel && st;
		int home  = (pad0 & HOST_PAD_HOME) != 0;
		int qs    = sel && ((pad0 & HOST_PAD_R) != 0);
		int ql    = sel && ((pad0 & HOST_PAD_L) != 0);

		if ((combo && !prev_pad_combo) || (home && !prev_pad_home))
			hk = BM26_HK_MENU;
		else if (qs && !prev_pad_qs)
			hk = BM26_HK_QUICK_SAVE;
		else if (ql && !prev_pad_ql)
			hk = BM26_HK_QUICK_LOAD;

		prev_pad_combo = combo;
		prev_pad_home  = home;
		prev_pad_qs    = qs;
		prev_pad_ql    = ql;

		if (st && !sel)
			con_reset = 1;
		if (sel && !st && !(pad0 & (HOST_PAD_L | HOST_PAD_R)))
			con_select = 1;

		merge_pad_joy(pad0, is_gen[p1], &j[p1]);
	} else {
		prev_pad_combo = 0;
		prev_pad_home  = 0;
		prev_pad_qs    = 0;
		prev_pad_ql    = 0;
	}

	if (pad1 >= 0)
		merge_pad_joy(pad1, is_gen[p2], &j[p2]);

	/* GPIO 2-button joysticks. */
	merge_gpio_joy(host_gpio_joystick(0), is_gen[p1], &j[p1]);
	merge_gpio_joy(host_gpio_joystick(1), is_gen[p2], &j[p2]);

	/* Apply combined inputs to Stella's Event table. */
	Event &ev = osystem->eventHandler().event();

	ev.set(Event::JoystickZeroUp,    j[0].up);
	ev.set(Event::JoystickZeroDown,  j[0].down);
	ev.set(Event::JoystickZeroLeft,  j[0].left);
	ev.set(Event::JoystickZeroRight, j[0].right);
	ev.set(Event::JoystickZeroFire,  j[0].fire);
	ev.set(Event::JoystickZeroFire5, j[0].fire5);

	ev.set(Event::JoystickOneUp,     j[1].up);
	ev.set(Event::JoystickOneDown,   j[1].down);
	ev.set(Event::JoystickOneLeft,   j[1].left);
	ev.set(Event::JoystickOneRight,  j[1].right);
	ev.set(Event::JoystickOneFire,   j[1].fire);
	ev.set(Event::JoystickOneFire5,  j[1].fire5);

	/* Digital paddle fallback (Left/Right + Fire) when a paddle game is loaded.
	 * Match Stella's Paddles.cxx polarity: Left increases resistance, Right decreases. */
	ev.set(Event::PaddleZeroIncrease, j[0].left);
	ev.set(Event::PaddleZeroDecrease, j[0].right);
	ev.set(Event::PaddleZeroFire,     j[0].fire);
	ev.set(Event::PaddleOneIncrease,  j[1].left);
	ev.set(Event::PaddleOneDecrease,  j[1].right);
	ev.set(Event::PaddleOneFire,      j[1].fire);

	/* USB Mouse -> Paddle 0 (horizontal axis + left click). */
	int dx = 0, dy = 0;
	unsigned mbtn = host_mouse(&dx, &dy);
	ev.set(Event::MouseAxisXValue, dx);
	ev.set(Event::MouseAxisYValue, dy);
	ev.set(Event::MouseButtonLeftValue,  (mbtn & HOST_MOUSE_LEFT) != 0);
	ev.set(Event::MouseButtonRightValue, (mbtn & HOST_MOUSE_RIGHT) != 0);
	if (mbtn & HOST_MOUSE_LEFT)
		ev.set(Event::PaddleZeroFire, 1);

	/* Console switches. */
	ev.set(Event::ConsoleReset,      con_reset);
	ev.set(Event::ConsoleSelect,     con_select);
	ev.set(Event::ConsoleColor,      bm26_cfg.tv_color ? 1 : 0);
	ev.set(Event::ConsoleBlackWhite, bm26_cfg.tv_color ? 0 : 1);
	ev.set(Event::ConsoleLeftDiffB,  bm26_cfg.left_diff_b ? 1 : 0);
	ev.set(Event::ConsoleLeftDiffA,  bm26_cfg.left_diff_b ? 0 : 1);
	ev.set(Event::ConsoleRightDiffB, bm26_cfg.right_diff_b ? 1 : 0);
	ev.set(Event::ConsoleRightDiffA, bm26_cfg.right_diff_b ? 0 : 1);

	return hk;
}

static enum bm2600_nav poll_pad_gpio_nav_level(void)
{
	int pad = host_pad_state(0);
	int gpio = host_gpio_joystick(0);

	if (pad >= 0) {
		int combo = (pad & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START);
		if (combo || (pad & HOST_PAD_HOME)) return BM26_NAV_MENU;
		if (pad & HOST_PAD_UP)    return BM26_NAV_UP;
		if (pad & HOST_PAD_DOWN)  return BM26_NAV_DOWN;
		if (pad & HOST_PAD_LEFT)  return BM26_NAV_LEFT;
		if (pad & HOST_PAD_RIGHT) return BM26_NAV_RIGHT;
		if (pad & HOST_PAD_A)     return BM26_NAV_OK;
		if (pad & HOST_PAD_B)     return BM26_NAV_BACK;
		if (pad & HOST_PAD_L)     return BM26_NAV_PGUP;
		if (pad & HOST_PAD_R)     return BM26_NAV_PGDN;
	}

	if (gpio & HOST_JOY_UP)    return BM26_NAV_UP;
	if (gpio & HOST_JOY_DOWN)  return BM26_NAV_DOWN;
	if (gpio & HOST_JOY_LEFT)  return BM26_NAV_LEFT;
	if (gpio & HOST_JOY_RIGHT) return BM26_NAV_RIGHT;
	if (gpio & HOST_JOY_FIRE)  return BM26_NAV_OK;
	if (gpio & HOST_JOY_FIRE2) return BM26_NAV_BACK;

	return BM26_NAV_NONE;
}

enum bm2600_nav bm2600_input_poll_nav(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_UP:       return BM26_NAV_UP;
		case K_DOWN:     return BM26_NAV_DOWN;
		case K_LEFT:     return BM26_NAV_LEFT;
		case K_RIGHT:    return BM26_NAV_RIGHT;
		case K_RETURN:
		case K_KP_ENTER:
		case K_SPACE:
		case K_LETTER('z'):
			return BM26_NAV_OK;
		case K_BACKSPACE:
		case K_LETTER('x'):
			return BM26_NAV_BACK;
		case K_F1:
		case K_ESCAPE:
			return BM26_NAV_MENU;
		case K_PAGEUP:   return BM26_NAV_PGUP;
		case K_PAGEDOWN: return BM26_NAV_PGDN;
		case K_POWER:
			host_power_off();
			break;
		default:
			break;
		}
	}

	enum bm2600_nav level = poll_pad_gpio_nav_level();
	double now = host_time();

	if (level == BM26_NAV_NONE) {
		held_nav = BM26_NAV_NONE;
		return BM26_NAV_NONE;
	}

	if (level != held_nav) {
		held_nav = level;
		held_since = now;
		last_repeat = now;
		return level;
	}

	if (level == BM26_NAV_UP || level == BM26_NAV_DOWN ||
	    level == BM26_NAV_LEFT || level == BM26_NAV_RIGHT ||
	    level == BM26_NAV_PGUP || level == BM26_NAV_PGDN) {
		if (now - held_since >= NAV_REPEAT_DELAY &&
		    now - last_repeat >= NAV_REPEAT_RATE) {
			last_repeat = now;
			return level;
		}
	}

	return BM26_NAV_NONE;
}
