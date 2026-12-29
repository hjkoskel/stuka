/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* aim_host.c -- the reference of game/aim.s */

#include "../game/aim.h"
#include "../game/ground.h"

s16 am_x, am_y, am_vx, am_vy;
u8 am_xf, am_yf, am_g, am_fine;

u8 aim_step(void) {
    int n;
    for (n = 0; n < 4; n++) {
        int k = am_fine ? 1 : 4;
        s32 x = (s32)am_x * 256 + am_xf + (s32)am_vx * k;
        s32 y = (s32)am_y * 256 + am_yf + (s32)am_vy * k + am_g * (k == 4 ? 10 : 1);
        if ((y >> 8) >= band_y && (y >> 8) >= ground_y((s16)(x >> 8))) {
            if (am_fine) {
                am_x = (s16)(x >> 8);
                return AIM_HIT;
            }
            am_fine = 1;
            continue;
        }
        am_x = (s16)(x >> 8);
        am_xf = (u8)x;
        am_y = (s16)(y >> 8);
        am_yf = (u8)y;
        am_vy = (s16)(am_vy + am_g * k);
    }
    return AIM_ON;
}
