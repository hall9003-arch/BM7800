/*
 * bootmenu_config.h - tryboot.txt generator and bootmenu.cfg persistence.
 *
 * Retro Bare-Metal Boot Menu (BM7800 + BMA800XL + BMC64 + BMColeco)
 * for Raspberry Pi 4 and 5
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

#ifndef BM_BOOTMENU_CONFIG_H_
#define BM_BOOTMENU_CONFIG_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum bm_boot_target {
	BM_TARGET_BM7800   = 0,
	BM_TARGET_BMA800XL = 1,
	BM_TARGET_BMC64    = 2,
	BM_TARGET_BMCOLECO = 3,
	BM_TARGET_COUNT    = 4
};

struct bm_bootmenu_settings {
	int last_target;      /* BM_TARGET_BM7800 .. BM_TARGET_BMCOLECO */
	int timeout_seconds;  /* 0 = off, else 3, 5, 10 */
};

/* Initializes default settings. */
void bm_bootmenu_defaults(struct bm_bootmenu_settings *s);

/* Parses key=value lines (e.g. from bootmenu.cfg) into S. */
void bm_bootmenu_parse_cfg(const char *text, struct bm_bootmenu_settings *s);

/* Formats bootmenu.cfg text into OUT. Returns bytes written (excluding NUL). */
int bm_bootmenu_format_cfg(const struct bm_bootmenu_settings *s, char *out, size_t out_size);

/* Formats a complete Raspberry Pi 4 & 5 tryboot.txt for TARGET into OUT.
 * Returns bytes written (excluding NUL), or -1 on error. */
int bm_bootmenu_format_tryboot(enum bm_boot_target target, char *out, size_t out_size);

/* Returns the expected kernel filename on SD:/ for TARGET and RASPI (4 or 5). */
const char *bm_bootmenu_kernel_file(enum bm_boot_target target, int raspi);

/* Returns a short display name for TARGET (e.g. "BM7800", "BMC64"). */
const char *bm_bootmenu_target_name(enum bm_boot_target target);

#ifdef __cplusplus
}
#endif

#endif /* BM_BOOTMENU_CONFIG_H_ */
