/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * fixmath.h -- integer trigonometry.
 *
 * Angles are in 1/256 degree units (0 .. ANG_FULL-1), measured
 * counter-clockwise from "right", as in Triplane. Screen y points down,
 * so a direction with angle a moves (cos a, -sin a) on screen.
 * Sine and cosine results are Q14 (16384 = 1.0).
 */

#ifndef STUKA_FIXMATH_H
#define STUKA_FIXMATH_H

#include "types.h"

#define ANG_DEG   256
#define ANG(d)    ((s32)(d) * ANG_DEG)
#define ANG_FULL  ANG(360)
#define Q14       16384

extern const s16 sin_tab[361];
extern const s16 atan_tab[257];

s32 ang_norm(s32 a);
s32 ang_diff(s32 a, s32 b);       /* shortest signed a - b */
s32 fx_sin(s32 a);
s32 fx_cos(s32 a);
s32 fx_atan2(s32 y, s32 x);       /* math convention (y up) */
u32 fx_isqrt(u32 v);
s32 fx_dist(s32 dx, s32 dy);      /* integer length of a vector */

#endif
