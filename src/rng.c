/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include "rng.h"

static u32 state = 0x12345678u;
static u32 fx_state = 0x9e3779b9u;

static u32 xorshift(u32 *s) {
    u32 x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

void rng_seed(u32 seed) {
    state = seed ? seed : 0x12345678u;
}

u32 rng_state(void) {
    return state;
}

u32 rng_next(void) {
    return xorshift(&state);
}

s32 rng_range(s32 n) {
    if (n <= 0)
        return 0;
    return (s32)(rng_next() % (u32)n);
}

s32 rng_between(s32 lo, s32 hi) {
    return lo + rng_range(hi - lo + 1);
}

s32 fx_rand(s32 n) {
    if (n <= 0)
        return 0;
    return (s32)(xorshift(&fx_state) % (u32)n);
}
