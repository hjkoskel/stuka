/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* aa64.h -- anti-aircraft guns and everything else that shoots at the
 * player from the ground (src/aa.c on the PC) */

#ifndef STUKA64_AA64_H
#define STUKA64_AA64_H

#include "types64.h"

#define N_AA 8
extern u8 opt_aa;               /* 0: nobody shoots (tests) */
extern u8 gn_n;
extern u8 gn_unit[N_AA], gn_first[N_AA];        /* its unit, its first soldier */
extern s16 gn_x[N_AA], gn_y[N_AA];              /* the mount */
extern u8 gn_aim[N_AA];         /* 0 right, 64 up, 128 left */
extern u8 gn_cool[N_AA], gn_burst[N_AA];
extern u8 gn_kind[N_AA], gn_crew[N_AA], gn_time[N_AA]; /* 0-2 as in aa_*[]; how many men */

void aa_start(void);            /* after units_start() and men_start() */

/* game/aa.s; reference: host/aa_host.c */
void aa_tick(void);             /* a quarter of them */
void aa_draw(void);             /* the barrels */
void rifle_fire(void);          /* from g_x, g_y */
void __fastcall__ enemy_shot(u8 k);     /* the shot of hit_i[k] has hit */

#endif
