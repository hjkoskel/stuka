/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

/* types.h -- fixed size integer types and small helpers (C89) */

#ifndef STUKA_TYPES_H
#define STUKA_TYPES_H

typedef signed char    s8;
typedef unsigned char  u8;
typedef signed short   s16;
typedef unsigned short u16;
typedef signed int     s32;
typedef unsigned int   u32;
typedef int            bool_t;

#define TRUE  1
#define FALSE 0

/* Compile-time assertion that works in C89. */
#define CT_ASSERT(name, cond) typedef char ct_assert_##name[(cond) ? 1 : -1]

CT_ASSERT(s8_is_1_byte, sizeof(s8) == 1);
CT_ASSERT(s16_is_2_bytes, sizeof(s16) == 2);
CT_ASSERT(s32_is_4_bytes, sizeof(s32) == 4);

#define ABS(a)          ((a) < 0 ? -(a) : (a))
#define MIN(a, b)       ((a) < (b) ? (a) : (b))
#define MAX(a, b)       ((a) > (b) ? (a) : (b))
#define CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))
#define SIGN(a)         ((a) < 0 ? -1 : ((a) > 0 ? 1 : 0))
#define ARRAY_LEN(a)    ((int)(sizeof(a) / sizeof((a)[0])))

/* 24.8 fixed point world coordinates */
#define FX_SHIFT 8
#define FX_ONE   256
#define TO_FX(i) ((s32)(i) << FX_SHIFT)
#define FX_INT(f) ((f) >> FX_SHIFT)

#endif
