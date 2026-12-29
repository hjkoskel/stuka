/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * aim.h -- the aiming aid: a mark on the ground where the next bomb, or
 * the cannon's shell, would hit (hud.c on the PC). The fall is worked out
 * a few steps per tick; until the next result the mark moves along with
 * the aircraft. Off at first; RUN/STOP switches it, until there is a menu.
 */

#ifndef STUKA64_AIM_H
#define STUKA64_AIM_H

#include "types64.h"

extern u8 opt_aim;
extern u8 aim_shown;            /* the mark is aim_away px from the aircraft */
extern s16 aim_away;

void aim_start(void);
void aim_tick(void);
void aim_draw(void);

/* asm (game/aim.s; reference host/aim_host.c): follows the fall for a few
 * steps. A step is 4 units of time; near the ground 1 unit. */
#define AIM_ON  0               /* still falling */
#define AIM_HIT 1               /* am_x is the place */
extern s16 am_x, am_y;          /* px */
extern u8 am_xf, am_yf;
extern s16 am_vx, am_vy;        /* 1/256 px per unit */
extern u8 am_g, am_fine;        /* gravity per unit; 1: near the ground */
u8 aim_step(void);

#endif
