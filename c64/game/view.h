/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * view.h -- the scrolled playfield: 304 x 160 world pixels, 21 matrix rows
 * of 39 columns, double buffered, with sky bands and the cloud/ground
 * colour split. C64: game/view.s and game/irq.s. Host: host/view_host.c.
 */

#ifndef STUKA64_VIEW_H
#define STUKA64_VIEW_H

#include "types64.h"

#define VIEW_W 304
#define VIEW_H 160
#define VIEW_LINE 55            /* raster line of the view's first line */
#define VIEW_SPR_X 31           /* sprite x of the view's left edge */
#define VIEW_SPR_Y 54           /* sprite y of the view's first line */
#define HUD_ROW 21              /* matrix rows 21-23, columns 0-38 */

/* The next frame's registers, taken over by the interrupt with the
 * buffer flip (offsets as in irq.s) */
#define P_SPR_EN   31
#define P_SPR_MSB  32
#define P_SPR_BIG  33           /* sprites of double size */
#define P_SPR_XY   34           /* x, y of sprites 0-7 */
#define P_SPR_MC   50           /* multicoloured ones */
#define P_SPR_COL  51           /* colours of sprites 2-7 */
#define P_SIZE     57
extern u8 pend[P_SIZE];

extern u16 view_x, view_y;      /* the camera: world px, top left */
#ifdef __CC65__
#pragma zpsym("view_x")
#pragma zpsym("view_y")
#endif

/* Colour changes from the top of the world down, made at load time:
 * the sky bands and the cloud/ground split */
#define MAX_TRANS 9
extern u8 trans_n;
extern u8 trans_lo[MAX_TRANS], trans_hi[MAX_TRANS];
extern u8 trans_21[MAX_TRANS], trans_22[MAX_TRANS], trans_23[MAX_TRANS];

void view_start(void);          /* after mission_load() */
void view_tables(void);         /* asm part of view_start() */
void view_on(void);             /* the raster splits run from now on */
void view_draw(void);           /* fills the back buffer, sets pend */
void view_flip(void);           /* show it at the next tick */

/* 0 normal, 1-3 darker, 4 black (blackout) */
extern u8 view_dark;
extern u16 pale_y;              /* from here down the sky is pale */
void view_fade(u8 level);

extern u16 hud_at, hud_value;   /* screen offset, 0-65535 */
extern u8 hud_digits;           /* 1-5 */
extern u8 spr_fx[6];             /* pointers of sprites 2-7 */
extern u8 fx_slots;             /* how many of them, from 2 on, no fighter needs */
void sprites_fx(void);          /* into the back buffer (sprites64.s) */
void hud_num(void);             /* right-aligned, into both buffers */
/* text at column, HUD row; blanks up to hud_digits characters */
#define hud_text(col, row, colour, s) (hud_at = (HUD_ROW + (row)) * 40 + (col), hud_colour = (colour), \
                                       hud_digits = 0, hud_puts(s))
extern u8 hud_colour;
void __fastcall__ hud_puts(const char *s);

#endif
