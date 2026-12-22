/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * effects64.h -- explosions and fires (sprites 2-5), smoke, dust
 * (src/effects.c on the PC). They never change the simulation.
 */

#ifndef STUKA64_EFFECTS64_H
#define STUKA64_EFFECTS64_H

#include "types64.h"

extern const u8 fx_frames[512];         /* 6 of an explosion, 2 of a fire */
extern const u8 fx_smoke[32];
extern const u8 fx_flag[128];            /* the cross, the flag */

void fx_start(void);                    /* graphics into video memory */

/* The flag at the end of the home runway: two sprites, if the fighters and
   the explosions leave two. Its picture in characters is below them. */
#define FLAG_AT 0xF780u                 /* sprite pointers 222, 223 */
extern s16 flag_x, flag_y;              /* the middle of the sprites */

/* at g_x, g_y; game/effects.s, reference: host/effects_host.c */
void __fastcall__ fx_boom(u8 big);      /* 0 or 1 */
void __fastcall__ fx_fire(u8 life4);    /* burns for 4 * life4 ticks */
void fx_dust(void);                     /* a bullet hits the ground */
void __fastcall__ fx_puff(u8 ticks);    /* smoke in the air, up to 31 */
void __fastcall__ fx_shake(u8 ticks);
void fx_tick(void);
s8   fx_shake_dy(void);                 /* the view's offset this tick */

#define N_BOOMS 4
#define N_FIRES 8
extern u8 fx_busy;                      /* ticks until all explosions and dust are over */
/* the border: ticks to go (bits 0-1), red after a hit or white after a blast (bit 2) */
extern u8 fx_light;
extern u8 fx_shaking;
extern u8 fx_burning;                   /* the longest fire, in 4 ticks */
extern u8 bo_xl[N_BOOMS], bo_xh[N_BOOMS], bo_yl[N_BOOMS], bo_yh[N_BOOMS];
extern u8 bo_age[N_BOOMS], bo_big[N_BOOMS];     /* age 0: free */
extern u8 fr_xl[N_FIRES], fr_xh[N_FIRES], fr_yl[N_FIRES], fr_yh[N_FIRES], fr_life[N_FIRES];
void boom_age(void);
void fire_age(void);
void fx_draw(void);                     /* after view_draw(), ov_begin() */

/* game/dust.s; reference: host/units_host.c */
void dust_start(void);
void dust_new(void);
void dust_age(void);
void dust_draw(void);                   /* and the puffs */
void __fastcall__ puff_new(u8 ticks);   /* at g_x, g_y; at most 31 */

#endif
