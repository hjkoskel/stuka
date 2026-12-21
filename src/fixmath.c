/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include "fixmath.h"

s32 ang_norm(s32 a) {
    a %= ANG_FULL;
    if (a < 0)
        a += ANG_FULL;
    return a;
}

s32 ang_diff(s32 a, s32 b) {
    s32 d = ang_norm(a - b);
    if (d > ANG(180))
        d -= ANG_FULL;
    return d;
}

s32 fx_sin(s32 a) {
    s32 i, f;
    a = ang_norm(a);
    i = a >> 8;
    f = a & 255;
    return sin_tab[i] + (((sin_tab[i + 1] - sin_tab[i]) * f) >> 8);
}

s32 fx_cos(s32 a) {
    return fx_sin(a + ANG(90));
}

s32 fx_atan2(s32 y, s32 x) {
    s32 ax = ABS(x), ay = ABS(y), r, a;

    if (ax == 0 && ay == 0)
        return 0;
    /* keep ratio * 256 inside 32 bits */
    while (ax > 0x7fffff || ay > 0x7fffff) {
        ax >>= 1;
        ay >>= 1;
    }
    if (ax >= ay) {
        r = (ay * 256) / ax;
        a = atan_tab[r];
    } else {
        r = (ax * 256) / ay;
        a = ANG(90) - atan_tab[r];
    }
    if (x < 0)
        a = ANG(180) - a;
    if (y < 0)
        a = ANG_FULL - a;
    return ang_norm(a);
}

u32 fx_isqrt(u32 v) {
    u32 res = 0, bit = 1u << 30;
    while (bit > v)
        bit >>= 2;
    while (bit) {
        if (v >= res + bit) {
            v -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

s32 fx_dist(s32 dx, s32 dy) {
    u32 ax = (u32)ABS(dx), ay = (u32)ABS(dy);
    /* Scale down large vectors so the squares fit in 32 bits. */
    int shift = 0;
    while (ax > 32767u || ay > 32767u) {
        ax >>= 1;
        ay >>= 1;
        shift++;
    }
    return (s32)(fx_isqrt(ax * ax + ay * ay) << shift);
}
