/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * units64.h -- ground units (src/units.c on the PC). Vehicles and train
 * cars come first (vehicles.h); structures, guns and parked aircraft are
 * part of the terrain's characters.
 */

#ifndef STUKA64_UNITS64_H
#define STUKA64_UNITS64_H

#include "types64.h"
#include "tables.h"

#define N_UNITS 64
#define UF_TARGET 0x01
#define UF_SOVIET 0x02
#define UF_LEFT   0x04
#define UF_WRECK  0x10          /* burnt out from the start */
#define UF_ALIVE  0x80

#define UH_RICOCHET 0
#define UH_HIT      1
#define UH_KILL     2

extern u8 un_n;
extern u8 un_type[N_UNITS], un_flags[N_UNITS];
extern u16 un_hp[N_UNITS];
extern u8 un_xl[N_UNITS], un_xh[N_UNITS];       /* top left corner, world px */
extern u8 un_yl[N_UNITS], un_yh[N_UNITS];
extern u8 un_w[N_UNITS], un_h[N_UNITS];
extern u8 un_cl[N_UNITS], un_ch[N_UNITS];       /* structures: first char column */
extern u8 un_cols[N_UNITS];                     /* and how many; others 0 */
#define UN_X(i) ((s16)(un_xl[i] | un_xh[i] << 8))
#define UN_Y(i) ((s16)(un_yl[i] | un_yh[i] << 8))
extern u8 units_hits;           /* Soviet units caught by the last blast */
extern u8 impact_dive;          /* the dive angle of the bomb that lands */

extern u8 units_dying;          /* units_tick() blows one of them up */

void units_start(void);
void units_tick(void);
u8   __fastcall__ units_cover(u16 col); /* a standing structure there? */

/* all in game/units.s; reference: host/units_host.c */
extern u16 un_dmg;                      /* of a blast at its centre */
u8   __fastcall__ unit_hit(u8 i);       /* UH_*; by a round with speed pn_vx, pn_vy, damage
                                           pn_kind, penetration nd_r */
void __fastcall__ unit_damage(u8 i);    /* from above, by m_a */
void __fastcall__ units_blast(u8 radius);       /* at g_x, g_y */
u8   unit_at(void);                     /* what g_x, g_y is in, or NONE */
extern s16 nd_x, nd_y;
extern u8 nd_r, nd_d;
u8   near_dist(void);                   /* length of nd_x, nd_y; at most 255 */
u8   __fastcall__ unit_near(u8 i);      /* the next from i on within nd_r of g_x, g_y, or NONE; nd_d = distance */
#ifdef __CC65__
#pragma zpsym("nd_x")
#pragma zpsym("nd_y")
#pragma zpsym("nd_r")
#pragma zpsym("nd_d")
#endif

#endif
