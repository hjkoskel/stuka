/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * weapons64.h -- bullets and bombs in flight (src/weapons.c on the PC).
 * The stepper is game/proj.s; its reference is host/proj_host.c.
 */

#ifndef STUKA64_WEAPONS64_H
#define STUKA64_WEAPONS64_H

#include "types64.h"

#define N_PROJ 32
#define PR_BULLET 1
#define PR_BOMB   2
#define PR_ENEMY  3             /* bullets aimed at the player */
#define PR_SHELL  4             /* and shells, which burst after pr_life ticks */
#define PR_SOLID  1             /* what it hit: ground_hit() */
#define PR_WATER  2
#define PR_FUSE   3             /* nothing: a shell's time is up */
#define PR_PLANE  4             /* the player's aircraft */
#define PR_VEH 0x80             /* + the vehicle */

/* one array per field; positions are 16.8, speeds 8.8 px per tick */
extern u8 pr_type[N_PROJ];
extern u8 pr_kind[N_PROJ];      /* bomb type, or a bullet's damage */
extern u8 pr_pen[N_PROJ];       /* penetration at the muzzle */
extern u8 pr_age[N_PROJ];       /* ticks, up to 255 */
extern u8 pr_life[N_PROJ];      /* bullets: burn out after it */
extern u8 pr_crutch[N_PROJ];    /* ticks left on the bomb crutch */
extern u8 pr_xf[N_PROJ], pr_xl[N_PROJ], pr_xh[N_PROJ];
extern u8 pr_yf[N_PROJ], pr_yl[N_PROJ], pr_yh[N_PROJ];
extern u8 pr_vxl[N_PROJ], pr_vxh[N_PROJ], pr_vyl[N_PROJ], pr_vyh[N_PROJ];
#define PR_X(i) ((s16)(pr_xl[i] | pr_xh[i] << 8))
#define PR_Y(i) ((s16)(pr_yl[i] | pr_yh[i] << 8))
#define PR_VX(i) ((s16)(pr_vxl[i] | pr_vxh[i] << 8))
#define PR_VY(i) ((s16)(pr_vyl[i] | pr_vyh[i] << 8))

/* for proj_step(): this tick's gravity, the crutch's swing per tick */
extern u8 pr_grav, pr_grav2;    /* bombs, bullets */
extern s16 pr_cdx, pr_cdy;
#define MAX_HITS 8
extern u8 hit_n, hit_i[MAX_HITS], hit_what[MAX_HITS];
void proj_step(void);           /* moves all; the hits stay for the caller */
u8   __fastcall__ plane_hit(u8 i);      /* aa64.c: is projectile i, within 16 px, in the aircraft? */

/* a new projectile at pn_x, pn_y with speed pn_vx, pn_vy */
extern s16 pn_x, pn_y, pn_vx, pn_vy;
extern u8 pn_kind;
u8   __fastcall__ proj_new(u8 type);    /* its index, or NONE */
#ifdef __CC65__
#pragma zpsym("pn_x")
#pragma zpsym("pn_y")
#pragma zpsym("pn_vx")
#pragma zpsym("pn_vy")
#pragma zpsym("pn_kind")
#endif

void weapons_start(void);
void weapons_tick(void);

#endif
