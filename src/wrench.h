/* Model Swap Framework: the wrench (from Wrench Swap 0.2.1). The framework owns loading, the
 * pause page, the save data and the settings; this file owns the wrench's chain, its look and the
 * pick being put back at level starts. */
#ifndef MODEL_SWAP_WRENCH_H
#define MODEL_SWAP_WRENCH_H

#include <stdint.h>
#include "openrac/openrac_mod.h"

/* disc: 0 NTSC-U v1.01, 1 NTSC-U v2.00, 2 PAL. `save` is called when the wrench's data changed. */
void wrench_init(const openrac_api* api, openrac_mod* mod, int disc, void (*save)(void));
void wrench_frame(void);
void wrench_set_cheat(int on);  /* this save's Wrench Cheat (model_swap.c) */
int wrench_available(void);     /* highest version offered now: 0 (8000) to 2 (12000) */
int wrench_shown(void);         /* the version the menu shows */
void wrench_choose(int v);      /* picked in the menu; applied when play resumes */
int wrench_damage_shown(void);   /* the version whose damage the menu shows */
void wrench_damage_choose(int v); /* picked in the menu; applied when play resumes */
#define WRENCH_SAVE_BYTES 5
void wrench_save_bytes(uint8_t out[WRENCH_SAVE_BYTES]);
void wrench_load_bytes(const uint8_t* in, int have); /* have 0: none, 1: 4 bytes (0.1.0), 2: all */

#endif
