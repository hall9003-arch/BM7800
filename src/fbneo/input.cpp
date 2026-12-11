/*
 * input.cpp - BMFBNeo USB gamepad, keyboard, GPIO joystick, and mouse driver.
 *
 * Arcade 6-button layout (libretro RETRO_DEVICE_JOYPAD):
 *   USB Gamepad (P1..P4):
 *     D-Pad          -> Up/Down/Left/Right
 *     A (bottom)     -> Button 1 (RETRO_DEVICE_ID_JOYPAD_B)
 *     B (right)      -> Button 2 (RETRO_DEVICE_ID_JOYPAD_A)
 *     X (left)       -> Button 3 (RETRO_DEVICE_ID_JOYPAD_Y)
 *     Y (top)        -> Button 4 (RETRO_DEVICE_ID_JOYPAD_X)
 *     L              -> Button 5 (RETRO_DEVICE_ID_JOYPAD_L)
 *     R              -> Button 6 (RETRO_DEVICE_ID_JOYPAD_R)
 *     Select         -> Coin     (RETRO_DEVICE_ID_JOYPAD_SELECT)
 *     Start          -> Start    (RETRO_DEVICE_ID_JOYPAD_START)
 *     Home / Sel+St  -> OSD Menu
 *     Select+R / L   -> Quick Save / Quick Load
 *
 *   Keyboard (P1 + Arcade):
 *     Arrows         -> P1 Up/Down/Left/Right
 *     Z/Space/LCtrl  -> P1 Button 1
 *     X/LAlt         -> P1 Button 2
 *     A/LShift       -> P1 Button 3
 *     S              -> P1 Button 4
 *     Q              -> P1 Button 5
 *     W              -> P1 Button 6
 *     5 / RShift     -> P1 Coin
 *     1 / Enter      -> P1 Start
 *     6 / 2          -> P2 Coin / P2 Start
 *     F1 / Esc       -> OSD Menu
 *     F2             -> Service / Test Switch (L2 + R2 / L3)
 *     F3             -> Reset Game
 *     F7 / F8        -> Quick Save / Quick Load
 */

#include "input.h"
#include "bmfbneo.h"
#include "../host.h"
#include "libretro.h"

#include <string.h>

/* USB HID usage codes */
#define HID_A      0x04
#define HID_Q      0x14
#define HID_S      0x16
#define HID_W      0x1A
#define HID_X      0x1B
#define HID_Z      0x1D
#define HID_1      0x1E
#define HID_2      0x1F
#define HID_5      0x22
#define HID_6      0x23
#define HID_ENTER  0x28
#define HID_ESC    0x29
#define HID_BKSP   0x2A
#define HID_SPACE  0x2C
#define HID_F1     0x3A
#define HID_F2     0x3B
#define HID_F3     0x3C
#define HID_F7     0x40
#define HID_F8     0x41
#define HID_PGUP   0x4B
#define HID_PGDN   0x4E
#define HID_RIGHT  0x4F
#define HID_LEFT   0x50
#define HID_DOWN   0x51
#define HID_UP     0x52
#define HID_KP_ENT 0x58

#define MOD_LCTRL  0x01
#define MOD_LSHIFT 0x02
#define MOD_LALT   0x04
#define MOD_RSHIFT 0x20

static uint16_t pad_mask[4];
static int mouse_dx = 0;
static int mouse_dy = 0;
static unsigned mouse_buttons = 0;

static int req_osd_toggle = 0;
static int req_quick_save = 0;
static int req_quick_load = 0;
static int req_reset = 0;

static int coin_inject_frames[4] = { 0, 0, 0, 0 };

/* Edge tracking for hotkeys and OSD navigation */
static int prev_pad[HOST_PADS];
static int prev_gpio[2];
static int prev_combo_osd = 0;
static int prev_combo_save = 0;
static int prev_combo_load = 0;

/* Key-repeat state for OSD navigation */
static enum bmfbneo_nav repeat_nav = BMFB_NAV_NONE;
static double repeat_next_time = 0.0;

void bmfbneo_input_init(void)
{
	memset(pad_mask, 0, sizeof(pad_mask));
	memset(prev_pad, 0, sizeof(prev_pad));
	memset(prev_gpio, 0, sizeof(prev_gpio));
	memset(coin_inject_frames, 0, sizeof(coin_inject_frames));
	mouse_dx = 0;
	mouse_dy = 0;
	mouse_buttons = 0;
	req_osd_toggle = 0;
	req_quick_save = 0;
	req_quick_load = 0;
	req_reset = 0;
	prev_combo_osd = 0;
	prev_combo_save = 0;
	prev_combo_load = 0;
	repeat_nav = BMFB_NAV_NONE;
}

void bmfbneo_input_inject_coin(int player)
{
	if (player >= 0 && player < 4)
		coin_inject_frames[player] = 8;
}

static uint16_t map_usb_pad(int st)
{
	uint16_t m = 0;
	if (st < 0)
		return 0;
	if (st & HOST_PAD_UP)     m |= (1u << RETRO_DEVICE_ID_JOYPAD_UP);
	if (st & HOST_PAD_DOWN)   m |= (1u << RETRO_DEVICE_ID_JOYPAD_DOWN);
	if (st & HOST_PAD_LEFT)   m |= (1u << RETRO_DEVICE_ID_JOYPAD_LEFT);
	if (st & HOST_PAD_RIGHT)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT);
	/* 6-button arcade layout: A=Btn1(B), B=Btn2(A), X=Btn3(Y), Y=Btn4(X), L=Btn5, R=Btn6 */
	if (st & HOST_PAD_A)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
	if (st & HOST_PAD_B)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_A);
	if (st & HOST_PAD_X)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_Y);
	if (st & HOST_PAD_Y)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_X);
	if (st & HOST_PAD_L)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_L);
	if (st & HOST_PAD_R)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_R);
	if (st & HOST_PAD_SELECT) m |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (st & HOST_PAD_START)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_START);
	return m;
}

static uint16_t map_gpio_joy(int g)
{
	uint16_t m = 0;
	if (g & HOST_JOY_UP)    m |= (1u << RETRO_DEVICE_ID_JOYPAD_UP);
	if (g & HOST_JOY_DOWN)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_DOWN);
	if (g & HOST_JOY_LEFT)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_LEFT);
	if (g & HOST_JOY_RIGHT) m |= (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT);
	if (g & HOST_JOY_FIRE)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
	if (g & HOST_JOY_FIRE2) m |= (1u << RETRO_DEVICE_ID_JOYPAD_A);
	return m;
}

void bmfbneo_input_poll_frame(int osd_open)
{
	int usage, pressed;

	if (!osd_open) {
		while (host_key_event(&usage, &pressed)) {
			if (!pressed)
				continue;
			if (usage == HID_F1 || usage == HID_ESC)
				req_osd_toggle = 1;
			else if (usage == HID_F3)
				req_reset = 1;
			else if (usage == HID_F7)
				req_quick_save = 1;
			else if (usage == HID_F8)
				req_quick_load = 1;
		}
	}

	/* Poll USB gamepads for hotkeys and button state */
	int raw_pad[HOST_PADS];
	int any_combo_osd = 0;
	int any_combo_save = 0;
	int any_combo_load = 0;

	for (int i = 0; i < HOST_PADS; i++) {
		raw_pad[i] = host_pad_state(i);
		int st = raw_pad[i];
		if (st >= 0) {
			int rising = st & ~prev_pad[i];
			if (!osd_open && (rising & HOST_PAD_HOME))
				req_osd_toggle = 1;
			if ((st & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START))
				any_combo_osd = 1;
			if ((st & (HOST_PAD_SELECT | HOST_PAD_R)) == (HOST_PAD_SELECT | HOST_PAD_R))
				any_combo_save = 1;
			if ((st & (HOST_PAD_SELECT | HOST_PAD_L)) == (HOST_PAD_SELECT | HOST_PAD_L))
				any_combo_load = 1;
		}
		if (!osd_open)
			prev_pad[i] = st >= 0 ? st : 0;
	}

	if (!osd_open) {
		if (any_combo_osd && !prev_combo_osd)
			req_osd_toggle = 1;
		if (any_combo_save && !prev_combo_save)
			req_quick_save = 1;
		if (any_combo_load && !prev_combo_load)
			req_quick_load = 1;
	}
	prev_combo_osd = any_combo_osd;
	prev_combo_save = any_combo_save;
	prev_combo_load = any_combo_load;

	memset(pad_mask, 0, sizeof(pad_mask));
	if (osd_open) {
		mouse_dx = 0;
		mouse_dy = 0;
		mouse_buttons = 0;
		return;
	}

	/* Map USB pads -> Players 0..3 */
	for (int i = 0; i < HOST_PADS; i++) {
		int p = i;
		if (bmfb_cfg.swap_ports && i < 2)
			p = 1 - i;
		if (raw_pad[i] >= 0) {
			int st = raw_pad[i];
			/* Suppress accidental Select+Start/L/R combo presses from reaching game */
			if ((st & HOST_PAD_SELECT) && (st & (HOST_PAD_START | HOST_PAD_L | HOST_PAD_R)))
				st &= ~(HOST_PAD_SELECT | HOST_PAD_START | HOST_PAD_L | HOST_PAD_R);
			pad_mask[p] |= map_usb_pad(st);
		}
	}

	/* Map GPIO 2-button joysticks -> P1 & P2 */
	for (int g = 0; g < 2; g++) {
		int p = bmfb_cfg.swap_ports ? (1 - g) : g;
		pad_mask[p] |= map_gpio_joy(host_gpio_joystick(g));
	}

	/* Map keyboard -> P1 (+ P2 Coin/Start) */
	int p1 = bmfb_cfg.swap_ports ? 1 : 0;
	int p2 = bmfb_cfg.swap_ports ? 0 : 1;
	unsigned mods = host_key_modifiers();

	if (host_key_down(HID_UP))    pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_UP);
	if (host_key_down(HID_DOWN))  pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_DOWN);
	if (host_key_down(HID_LEFT))  pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_LEFT);
	if (host_key_down(HID_RIGHT)) pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT);

	if (host_key_down(HID_Z) || host_key_down(HID_SPACE) || (mods & MOD_LCTRL))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
	if (host_key_down(HID_X) || (mods & MOD_LALT))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_A);
	if (host_key_down(HID_A) || (mods & MOD_LSHIFT))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_Y);
	if (host_key_down(HID_S))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_X);
	if (host_key_down(HID_Q))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_L);
	if (host_key_down(HID_W))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_R);

	if (host_key_down(HID_5) || (mods & MOD_RSHIFT))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (host_key_down(HID_1) || host_key_down(HID_ENTER) || host_key_down(HID_KP_ENT))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_START);

	if (host_key_down(HID_6))
		pad_mask[p2] |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (host_key_down(HID_2))
		pad_mask[p2] |= (1u << RETRO_DEVICE_ID_JOYPAD_START);

	/* F2 -> Service / Test button (FBNeo maps L2/R2/L3 for service/diag) */
	if (host_key_down(HID_F2))
		pad_mask[0] |= (1u << RETRO_DEVICE_ID_JOYPAD_L3) | (1u << RETRO_DEVICE_ID_JOYPAD_R2);

	/* OSD-injected coin pulse */
	for (int i = 0; i < 4; i++) {
		if (coin_inject_frames[i] > 0) {
			pad_mask[i] |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
			coin_inject_frames[i]--;
		}
	}

	/* Poll USB mouse for trackball / spinner / lightgun games */
	mouse_buttons = host_mouse(&mouse_dx, &mouse_dy);
}

int16_t bmfbneo_input_state(unsigned port, unsigned device, unsigned index,
                            unsigned id)
{
	(void)index;
	unsigned base = device & RETRO_DEVICE_MASK;

	if (base == RETRO_DEVICE_JOYPAD) {
		if (port >= 4)
			return 0;
		if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
			return (int16_t)pad_mask[port];
		if (id < 16)
			return (pad_mask[port] & (1u << id)) ? 1 : 0;
		return 0;
	}

	if (base == RETRO_DEVICE_MOUSE && port == 0) {
		switch (id) {
		case RETRO_DEVICE_ID_MOUSE_X:      return (int16_t)mouse_dx;
		case RETRO_DEVICE_ID_MOUSE_Y:      return (int16_t)mouse_dy;
		case RETRO_DEVICE_ID_MOUSE_LEFT:   return (mouse_buttons & 1u) ? 1 : 0;
		case RETRO_DEVICE_ID_MOUSE_RIGHT:  return (mouse_buttons & 2u) ? 1 : 0;
		case RETRO_DEVICE_ID_MOUSE_MIDDLE: return (mouse_buttons & 4u) ? 1 : 0;
		default: return 0;
		}
	}

	if (base == RETRO_DEVICE_ANALOG && port < 4) {
		/* Synthesize digital-to-analog for games expecting left stick */
		if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT) {
			uint16_t m = pad_mask[port];
			if (id == RETRO_DEVICE_ID_ANALOG_X) {
				if (m & (1u << RETRO_DEVICE_ID_JOYPAD_LEFT))  return -32767;
				if (m & (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT)) return  32767;
			} else if (id == RETRO_DEVICE_ID_ANALOG_Y) {
				if (m & (1u << RETRO_DEVICE_ID_JOYPAD_UP))   return -32767;
				if (m & (1u << RETRO_DEVICE_ID_JOYPAD_DOWN)) return  32767;
			}
		}
		return 0;
	}

	return 0;
}

int bmfbneo_input_take_osd_toggle(void)
{
	int v = req_osd_toggle;
	req_osd_toggle = 0;
	return v;
}

int bmfbneo_input_take_quick_save(void)
{
	int v = req_quick_save;
	req_quick_save = 0;
	return v;
}

int bmfbneo_input_take_quick_load(void)
{
	int v = req_quick_load;
	req_quick_load = 0;
	return v;
}

int bmfbneo_input_take_reset(void)
{
	int v = req_reset;
	req_reset = 0;
	return v;
}

enum bmfbneo_nav bmfbneo_input_poll_nav(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed)) {
		if (!pressed) {
			if ((usage == HID_UP && repeat_nav == BMFB_NAV_UP) ||
			    (usage == HID_DOWN && repeat_nav == BMFB_NAV_DOWN))
				repeat_nav = BMFB_NAV_NONE;
			continue;
		}
		switch (usage) {
		case HID_UP:
			repeat_nav = BMFB_NAV_UP;
			repeat_next_time = host_time() + 0.35;
			return BMFB_NAV_UP;
		case HID_DOWN:
			repeat_nav = BMFB_NAV_DOWN;
			repeat_next_time = host_time() + 0.35;
			return BMFB_NAV_DOWN;
		case HID_LEFT:  return BMFB_NAV_LEFT;
		case HID_RIGHT: return BMFB_NAV_RIGHT;
		case HID_ENTER:
		case HID_KP_ENT:
		case HID_SPACE:
		case HID_Z:     return BMFB_NAV_ACCEPT;
		case HID_ESC:
		case HID_BKSP:
		case HID_F1:
		case HID_X:     return BMFB_NAV_BACK;
		case HID_PGUP:  return BMFB_NAV_PGUP;
		case HID_PGDN:  return BMFB_NAV_PGDN;
		default: break;
		}
	}

	/* Poll USB gamepads for OSD navigation */
	for (int i = 0; i < HOST_PADS; i++) {
		int st = host_pad_state(i);
		if (st < 0)
			continue;
		int rising = st & ~prev_pad[i];
		prev_pad[i] = st;

		if (rising & HOST_PAD_UP) {
			repeat_nav = BMFB_NAV_UP;
			repeat_next_time = host_time() + 0.35;
			return BMFB_NAV_UP;
		}
		if (rising & HOST_PAD_DOWN) {
			repeat_nav = BMFB_NAV_DOWN;
			repeat_next_time = host_time() + 0.35;
			return BMFB_NAV_DOWN;
		}
		if (rising & HOST_PAD_LEFT)   return BMFB_NAV_LEFT;
		if (rising & HOST_PAD_RIGHT)  return BMFB_NAV_RIGHT;
		if (rising & HOST_PAD_A)      return BMFB_NAV_ACCEPT;
		if (rising & (HOST_PAD_B | HOST_PAD_HOME)) return BMFB_NAV_BACK;
		if (rising & HOST_PAD_L)      return BMFB_NAV_PGUP;
		if (rising & HOST_PAD_R)      return BMFB_NAV_PGDN;

		if (repeat_nav == BMFB_NAV_UP && !(st & HOST_PAD_UP) && !host_key_down(HID_UP))
			repeat_nav = BMFB_NAV_NONE;
		if (repeat_nav == BMFB_NAV_DOWN && !(st & HOST_PAD_DOWN) && !host_key_down(HID_DOWN))
			repeat_nav = BMFB_NAV_NONE;
	}

	/* Poll GPIO Port 1 joystick */
	int g = host_gpio_joystick(0);
	int grising = g & ~prev_gpio[0];
	prev_gpio[0] = g;
	if (grising & HOST_JOY_UP)    return BMFB_NAV_UP;
	if (grising & HOST_JOY_DOWN)  return BMFB_NAV_DOWN;
	if (grising & HOST_JOY_LEFT)  return BMFB_NAV_LEFT;
	if (grising & HOST_JOY_RIGHT) return BMFB_NAV_RIGHT;
	if (grising & HOST_JOY_FIRE)  return BMFB_NAV_ACCEPT;
	if (grising & HOST_JOY_FIRE2) return BMFB_NAV_BACK;

	/* Auto-repeat Up/Down while held */
	if (repeat_nav != BMFB_NAV_NONE && host_time() >= repeat_next_time) {
		repeat_next_time = host_time() + 0.08;
		return repeat_nav;
	}

	return BMFB_NAV_NONE;
}
