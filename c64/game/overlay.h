/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * overlay.h -- soft sprites: pixels drawn into the back buffer through
 * characters 176-255, one pool for both screens: a character is free when
 * neither this tick's picture nor the one on the screen uses it. Call
 * between view_draw() and view_flip(); positions are world px in g_x, g_y.
 * C64: game/overlay.s. Host reference: host/overlay_host.c.
 */

#ifndef STUKA64_OVERLAY_H
#define STUKA64_OVERLAY_H

#include "types64.h"

#define OV_CHAR 176
#define OV_CHARS 80
#define SMOKE_CHAR 116          /* 4 characters, thick to thin */

/* the colours of a 2 px wide multicolour pixel */
#define OV_DARK    1            /* $D022: soil, or cloud grey up high */
#define OV_LIGHT   2            /* $D023 */
#define OV_SURFACE 3            /* colour RAM: grass or snow */
extern u8 ov_role;
extern u8 ov_phase;             /* smoke animation, 0-7 */
#ifdef __CC65__
#pragma zpsym("ov_role")
#endif

void ov_start(void);            /* once per mission */
void ov_begin(void);
void ov_dot(void);              /* one pixel; nothing when out of chars */
void ov_dot2(void);             /* 2 px tall when its cell has room */
void __fastcall__ ov_col(u8 n);     /* n + 1 px from g_x, g_y upward */
void ov_smoke(void);            /* a plume rising from g_x, g_y */
void proj_draw(void);           /* all bullets and bombs (game/proj.s) */

#endif
