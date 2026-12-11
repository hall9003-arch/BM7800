/* ----------------------------------------------------------------------------
 *   ___  ___  ___  ___       ___  ____  ___  _  _
 *  /__/ /__/ /  / /__  /__/ /__    /   /_   / |/ /
 * /    / \  /__/ ___/ ___/ ___/   /   /__  /    /  emulator
 *
 * ----------------------------------------------------------------------------
 * Copyright 2005 Greg Stanton
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 * ----------------------------------------------------------------------------
 * Region.h
 * ----------------------------------------------------------------------------
 */
#ifndef REGION_H
#define REGION_H

#define REGION_NTSC 0
#define REGION_PAL 1
#define REGION_AUTO 2

#define REGION_PALETTE_PROSYSTEM 0
#define REGION_PALETTE_WARM_CRT  1

/* Exact Atari 7800 MARIA frame rates:
 * NTSC: 1,789,772.5 Hz / (114 cycles/line * 262 lines) = 59.922743 Hz
 * PAL:  1,773,447.0 Hz / (114 cycles/line * 312 lines) = 49.860759 Hz */
#define REGION_EXACT_FPS_NTSC 59.922743
#define REGION_EXACT_FPS_PAL  49.860759

#include <stdint.h>
#include "boolean.h"

#ifdef __cplusplus
extern "C" {
#endif

extern void region_Reset(void);
extern void region_SetType(uint8_t type);
extern uint8_t region_GetType(void);
extern bool region_IsPAL(void);
extern double region_ExactFps(void);
extern void region_SetPalettePreset(int preset);
extern int region_GetPalettePreset(void);

#ifdef __cplusplus
}
#endif

#endif
