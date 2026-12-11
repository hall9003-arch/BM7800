/*
 * bmfbneo.h - BMFBNeo bare-metal FinalBurn Neo (Arcade) definitions.
 *
 * BMFBNeo - A bare metal FinalBurn Neo arcade emulator for Raspberry Pi 4 & 5
 * Part of the BM7800 Retro Multi-Boot project.
 */

#ifndef BMFBNEO_H_
#define BMFBNEO_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BMFBNEO_MAX_W 640
#define BMFBNEO_MAX_H 480

#define BMFBNEO_OSD_W 320
#define BMFBNEO_OSD_H 240

/* Vertical / TATE rotation modes */
#define BMFBNEO_TATE_OFF 0 /* Normal horizontal TV: auto-rotate vertical games upright */
#define BMFBNEO_TATE_CW  1 /* TATE monitor rotated 90 deg CW (unrotated raw vertical) */
#define BMFBNEO_TATE_CCW 2 /* TATE monitor rotated 90 deg CCW (180 deg flip) */

/* Neo Geo system mode */
#define BMFBNEO_NEO_MVS     0 /* MVS Arcade (Europe) */
#define BMFBNEO_NEO_AES     1 /* AES Home Console */
#define BMFBNEO_NEO_UNIBIOS 2 /* Universe BIOS */

struct bmfbneo_config {
	int tate_mode;
	int neogeo_mode;
	int diag_input; /* 0 = None, 1 = Hold Start */
	int swap_ports;
	int state_slot;
};

extern struct bmfbneo_config bmfb_cfg;

int bmfbneo_main(int argc, char **argv);

int bmfbneo_load_rom(const char *path);
void bmfbneo_reset(void);
int bmfbneo_save_state(int slot);
int bmfbneo_load_state(int slot);
int bmfbneo_is_loaded(void);
const char *bmfbneo_get_rom_name(void);
void bmfbneo_get_status(char *buf, int len);
void bmfbneo_show_toast(const char *msg);
void bmfbneo_mark_options_dirty(void);
void bmfbneo_set_osd_mode(int active);
void bmfbneo_config_save(void);

#ifdef __cplusplus
}
#endif

#endif /* BMFBNEO_H_ */
