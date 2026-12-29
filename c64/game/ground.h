/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* ground.h -- the terrain under aircraft, bombs and vehicles */

#ifndef STUKA64_GROUND_H
#define STUKA64_GROUND_H

#include "types64.h"

#define SURF_GRASS  0
#define SURF_RUNWAY 1
#define SURF_ROAD   2
#define SURF_WATER  3
#define SURF_FIELD  4
#define SURF_RAIL   5
#define SURF_WHEAT  6
#define SURF_MASK   7
#define SURF_SCENERY 0x80       /* only the ground itself is solid here */

extern u16 world_w;             /* px */
extern s16 band_y;              /* world y of the first row with terrain */

void ground_start(void);        /* after mission_load() */
s16  __fastcall__ ground_y(s16 x);          /* first solid px */
u8   __fastcall__ ground_type(s16 x);       /* SURF_* */
s8   ground_slope(s16 x);       /* height difference over 8 px */
/* 0 air, 1 solid (or tree), 2 water; arguments in zero page */
#define ground_hit(x, y) (g_x = (x), g_y = (y), ground_hit_at())
u8   ground_hit_at(void);
extern s16 g_x, g_y;
#ifdef __CC65__
#pragma zpsym("g_x")
#pragma zpsym("g_y")
#endif

/* for the asm */
extern u16 at_map, at_chars, at_flags;
extern u8 at_height_lo[4], at_height_hi[4], at_row_lo[16], at_row_hi[16];
extern u8 band_rows;

#endif
