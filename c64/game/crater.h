/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * crater.h -- bomb craters. A hit column of the terrain gets a copy of its
 * own (48 free columns per mission) and its cut characters get copies too
 * (40). A large crater is cut over several ticks, one column per tick,
 * under the explosion. C64: game/crater.s. Host: host/crater_host.c.
 */

#ifndef STUKA64_CRATER_H
#define STUKA64_CRATER_H

#include "types64.h"

#define DYN_CHAR  136           /* characters 136-175 */
#define DYN_CHARS 40

void crater_start(void);
void __fastcall__ crater_add(u8 r);     /* at g_x, g_y; r: 3-15 px */
void crater_tick(void);

/* asm: lowers the ground of char column cr_col to cr_h[] (px below the
 * band's top, one per 2 px; lower values than now are ignored) */
extern u16 cr_col;
extern u8 cr_h[4];
extern u8 cr_first, cr_next, cr_end;    /* the free columns */
extern u8 dc_n, dc_list[DYN_CHARS];     /* the free characters */
void crater_col(void);

#endif
