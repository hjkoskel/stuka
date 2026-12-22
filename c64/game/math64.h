/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * math64.h -- multiply, divide, sine. Arguments go in zero-page globals.
 * Angles: 65536 per circle, 0 = right, 16384 = up (as on the PC: a
 * direction moves (cos a, -sin a) on screen). C64: game/math.s.
 * Host reference: host/math_host.c, bit for bit the same.
 */

#ifndef STUKA64_MATH64_H
#define STUKA64_MATH64_H

#include "types64.h"

#define DEG(d) ((u16)((s32)(d) * 8192 / 45))

extern u16 m_a, m_b, m_ang;
#ifdef __CC65__
#pragma zpsym("m_a")
#pragma zpsym("m_b")
#pragma zpsym("m_ang")
#endif

u16 mul16_8(void);      /* (m_a * m_b) >> 8, low 16 bits; keeps m_a, m_b */
u8  div_small(void);    /* m_a / m_b, which must be below 256 */
u16 div_frac(void);     /* m_a * 256 / m_b, for m_a <= m_b < 32768 */
s16 m_sin(void);        /* m_a * sin(m_ang), m_a below 32768 */
s16 m_cos(void);

/* random numbers of the simulation: a 16-bit xorshift */
extern u16 rng_s;       /* never 0 */
u8 rng(void);
u8 __fastcall__ rng_to(u8 n);   /* 0 to n - 1; changes m_a, m_b */

#endif
