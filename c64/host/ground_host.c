/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* ground_host.c -- the reference of game/ground.s, of ground_start() and
 * ground_slope() in game/setup.s and of the contact test in game/flight.s */

#include "../game/display.h"
#include "../game/flight64.h"
#include "../game/ground.h"
#include "../game/mission64.h"

u16 world_w;
s16 band_y;
u16 at_map, at_chars, at_flags;
u8 at_height_lo[4], at_height_hi[4];
u8 at_row_lo[16], at_row_hi[16];
u8 band_rows;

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

s8 ground_slope(s16 x) {
    return (s8)(ground_y(x + 4) - ground_y(x - 4));
}

#undef M8
#define M8(a) (mission_mem[(a) - MISSION_AT])
#define HEIGHT(i) (at_height_lo[i] | at_height_hi[i] << 8)
#define ROW(i) (at_row_lo[i] | at_row_hi[i] << 8)

s16 g_x, g_y;
u8 c_wheel, c_tail, c_other, c_nose;

static u16 clamp_x(s16 x) {
    if (x < 0)
        return 0;
    if ((u16)x >= world_w)
        return world_w - 1;
    return x;
}

s16 ground_y(s16 x) {
    u16 cx = clamp_x(x);
    u8 col = M8(at_map + (cx >> 3));
    return band_y + M8(HEIGHT(((u8)cx >> 1) & 3) + col);
}

u8 ground_type(s16 x) {
    return M8(at_flags + M8(at_map + (clamp_x(x) >> 3))) & SURF_MASK;
}

u8 ground_hit_at(void) {
    s16 x = g_x, y = g_y;
    u8 col, flags, row, c;
    u16 cx;
    y -= band_y;
    if (y < 0)
        return 0;
    cx = clamp_x(x);
    col = M8(at_map + (cx >> 3));
    flags = M8(at_flags + col);
    if (y < 256 && (u8)y >> 3 < band_rows && !M8(ROW((u8)y >> 3) + col))
        return 0;                       /* plain sky: that is the rule */
    if (y >= 256 || (u8)y >= M8(HEIGHT(((u8)cx >> 1) & 3) + col))
        return (flags & SURF_MASK) == SURF_WATER ? 2 : 1;
    /* above the ground: trees and structures, by the pixels shown.
       Wheat, water and the airfield's own buildings do not collide. */
    if (flags & SURF_SCENERY)
        return 0;
    flags &= SURF_MASK;
    if (flags == SURF_WHEAT || flags == SURF_WATER)
        return 0;
    row = (u8)y >> 3;
    if (row >= band_rows)
        return 0;
    c = M8(ROW(row) + col);
    if (!c)
        return 0;
    c = disp_peek((u16)(at_chars + ((u16)c << 3) + ((u8)y & 7)));
    return ((u8)(c << ((u8)cx & 6)) & 0xC0) != 0;
}

static u8 contact(u8 point) {
    u8 head = flight_heading();
    s8 dy;
    if (fl_ud)
        head = (u8)(32 - head) & 31;
    dy = contact_y[point + head];
    return ground_hit(fl_x + contact_x[point + head], fl_y + (fl_ud ? -dy : dy));
}

void flight_contacts(void) {
    c_wheel = contact(CP_WHEEL);
    c_tail = contact(CP_TAILWHEEL);
    c_nose = contact(CP_NOSE);
    c_other = c_nose | contact(CP_TAIL) | contact(CP_TOP) | contact(CP_CHIN);
}
