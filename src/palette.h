/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* palette.h -- the master 256 colour palette, palette effects and
   the material table used for terrain collision. */

#ifndef STUKA_PALETTE_H
#define STUKA_PALETTE_H

#include "types.h"

/* UI colours 1..15 */
#define C_BLACK      1
#define C_DGREY      2
#define C_GREY       3
#define C_LGREY      4
#define C_WHITE      5
#define C_RED        6
#define C_AMBER      7
#define C_GREEN      8
#define C_PANEL      9
#define C_PANEL_HI   10
#define C_DRED       11
#define C_YELLOW     12
#define C_BLUE       13
#define C_CYAN       14
#define C_DGREEN     15

/* ranges */
#define PAL_SKY       16   /* 32 shades, top -> horizon */
#define PAL_SKY_N     32
#define PAL_CLOUD     48   /* 8 shades white -> grey */
#define PAL_SMOKE     56   /* 8 shades grey -> black */
#define PAL_GRASS     64   /* 8 */
#define PAL_SOIL      72   /* 8 */
#define PAL_DSOIL     80   /* 8 dark soil / rock */
#define PAL_RUNWAY    88   /* 4 */
#define PAL_ROAD      92   /* 4 */
#define PAL_WATER     96   /* 8, cycled */
#define PAL_HILLS     104  /* 8 far parallax */
#define PAL_TREE      112  /* 8 */
#define PAL_SCORCH    120  /* 8 crater / burnt */
#define PAL_LW        128  /* Luftwaffe aircraft colours (16) */
#define PAL_SOV       144  /* Soviet olive (8) */
#define PAL_WOOD      152  /* 8 */
#define PAL_CONCRETE  160  /* 8 */
#define PAL_REDS      168  /* 8 */
#define PAL_METAL     176  /* 8 */
#define PAL_WHEAT     184  /* 8 standing wheat: decoration, not solid */
#define PAL_FIRE      192  /* 32: white-yellow -> orange -> red -> dark */
#define PAL_FIRE_N    32
#define PAL_FLAK      224  /* 8 */
#define PAL_TRACER    232  /* 4 */

/* materials */
#define MAT_AIR   0
#define MAT_SOLID 1
#define MAT_WATER 2

extern u8 master_pal[256][3];
extern u8 current_pal[256][3];
extern u8 material[256];

void palette_init(void);
#define LIGHT_DAY  0
#define LIGHT_DAWN 1
#define LIGHT_DUSK 2

void palette_season(int season);   /* 0 summer, 1 autumn, 2 winter, 3 steppe */
void palette_light(int light);     /* after palette_season: LIGHT_* */
/* blackout 0..256 (fade to black), flash 0..256 (fade to white), hurt
   0..256 (a red tint as hits land) */
void palette_update(int tick, int blackout, int flash, int hurt);

#endif
