/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* rng.h -- deterministic random numbers (xorshift32).
   The simulation uses rng_*; cosmetic-only randomness may use fx_rand_*
   so that visual effects never change the simulation. */

#ifndef STUKA_RNG_H
#define STUKA_RNG_H

#include "types.h"

void rng_seed(u32 seed);
u32  rng_next(void);
u32  rng_state(void);               /* for replay checksums */
s32  rng_range(s32 n);              /* 0 .. n-1 */
s32  rng_between(s32 lo, s32 hi);   /* lo .. hi inclusive */

/* Separate stream for purely visual effects */
s32  fx_rand(s32 n);

#endif
