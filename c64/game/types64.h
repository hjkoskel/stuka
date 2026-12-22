/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* types64.h -- integer types for cc65 (int is 16 bits) and the host */

#ifndef STUKA64_TYPES64_H
#define STUKA64_TYPES64_H

#ifndef __CC65__
#define __fastcall__
#endif

typedef signed char    s8;
typedef unsigned char  u8;
typedef signed short   s16;
typedef unsigned short u16;
#ifdef __CC65__
typedef signed long    s32;
typedef unsigned long  u32;
#else
typedef signed int     s32;
typedef unsigned int   u32;
#endif

/* Checked on the host only: cc65 rejects the construct, and its sizes
 * are fixed. */
#ifndef __CC65__
#define CT_ASSERT(name, cond) typedef char ct_assert_##name[(cond) ? 1 : -1]
CT_ASSERT(s16_is_2_bytes, sizeof(s16) == 2);
CT_ASSERT(s32_is_4_bytes, sizeof(s32) == 4);
#endif

#endif
