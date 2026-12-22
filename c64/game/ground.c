/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* ground.c -- addresses for the lookups in game/ground.s */

#include "display.h"
#include "ground.h"
#include "mission64.h"

u16 world_w;
s16 band_y;
u16 at_map, at_chars, at_flags;
u8 at_height_lo[4], at_height_hi[4];
u8 at_row_lo[16], at_row_hi[16];
u8 band_rows;

#ifdef __CC65__
#pragma code-name (push, "START")
#pragma rodata-name (push, "START")
#endif
void ground_start(void) {
    u8 i, n = M8(MF_NCOLS);
    u16 a;
    world_w = M16(MF_WIDTH) << 3;
    band_y = M8(MF_BAND_TOP) << 3;
    band_rows = M8(MF_BAND_ROWS);
    at_map = MISSION_AT + M16(MF_MAP);
    at_chars = FIELD_CHR;       /* the shown ones: craters change them */
    at_flags = MISSION_AT + M16(MF_FLAGS);
    a = MISSION_AT + M16(MF_HEIGHTS);
    for (i = 0; i < 4; ++i) {
        at_height_lo[i] = (u8)a;
        at_height_hi[i] = (u8)(a >> 8);
        a += n;
    }
    a = MISSION_AT + M16(MF_COLS);
    for (i = 0; i < 16; ++i) {
        at_row_lo[i] = (u8)a;
        at_row_hi[i] = (u8)(a >> 8);
        a += n;
    }
}
#ifdef __CC65__
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif

s8 ground_slope(s16 x) {
    return (s8)(ground_y(x + 4) - ground_y(x - 4));
}
