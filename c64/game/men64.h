/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* men64.h -- soldiers: riflemen and gun crews (src/infantry.c on the PC) */

#ifndef STUKA64_MEN64_H
#define STUKA64_MEN64_H

#include "types64.h"

#define N_MEN 48
#define MEN_IDLE  0             /* so_st, low bits */
#define MEN_WALK  1
#define MEN_AIM   2
#define MEN_PANIC 3
#define MEN_DEAD  4
#define MEN_STATE 7
#define MEN_LEFT  0x80          /* he looks to the left */

extern u8 so_n;
extern u8 so_xl[N_MEN], so_xh[N_MEN];   /* world px, even */
extern u8 so_y[N_MEN];          /* his feet, below world y 768 */
extern u8 so_st[N_MEN];
extern u8 so_gun[N_MEN];        /* the gun he serves, or NONE */
extern u8 so_off[N_MEN];        /* signed: 2 px steps away from his post */
extern u8 so_t[N_MEN];          /* until the next shot, or of panic; 4 ticks each */
extern u16 pl_men;              /* killed */

void men_start(void);           /* after units_start() */

/* game/men.s; references: host/men_host.c, host/units_host.c */
void men_clear(void);           /* forgets the last blasts */
void men_tick(void);            /* a quarter of them */
void __fastcall__ men_blast(u8 r);      /* at g_x, g_y; r < 8: a bullet, frightens nobody */
u8   men_ready(u8 gun);         /* how many serve it now */
void men_draw(void);

#endif
