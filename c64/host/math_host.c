/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* math_host.c -- the reference of game/math.s */

#include "../game/math64.h"
#include "../data/tables.h"

u16 m_a, m_b, m_ang;

/* like the asm: each partial product is cut on its own */
u16 mul16_8(void) { return (u16)(((u32)m_a * m_b) >> 8); }
u8 div_small(void) { return (u8)(m_a / m_b); }
u16 div_frac(void) { return (u16)((u32)m_a * 256 / m_b); }

static s16 sine(u16 ang) {
    unsigned i = (ang >> 6) & 255;
    u16 v;
    if (ang & 0x4000)
        i = 256 - i;
    v = i == 256 ? m_a : (u16)(((u32)m_a * sin_quarter[i]) >> 8);
    return (s16)((ang & 0x8000) ? -(s32)v : v);
}
u16 rng_s;

u8 rng(void) {
    rng_s ^= (u16)(rng_s << 7);
    rng_s ^= rng_s >> 9;
    rng_s ^= (u16)(rng_s << 8);
    return (u8)(rng_s >> 8);
}

u8 rng_to(u8 n) {
    m_a = rng();
    m_b = n;
    return (u8)mul16_8();
}

s16 m_sin(void) { return sine(m_ang); }
s16 m_cos(void) { return sine((u16)(m_ang + 0x4000)); }
