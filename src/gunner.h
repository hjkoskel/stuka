/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* gunner.h -- the Stuka's rear gunner: an MG 15 (or twin MG 81Z) firing
   into a cone above and behind the tail. Below the tail is blind. */

#ifndef STUKA_GUNNER_H
#define STUKA_GUNNER_H

#include "types.h"

#define GUNNER_RANGE 170          /* px */

typedef struct {
    int ammo;
    int rate;                     /* ticks between rounds */
    int damage;
    int cooldown;
    int burst;
    s32 aim;                      /* gun angle, world */
    int target;                   /* fighter index, -1 */
} Gunner;

extern Gunner gunner;

void gunner_reset(void);          /* on rearming */
void gunner_tick(void);
void gunner_draw(int cam_x, int cam_y);
/* is the world point (24.8) inside the gunner's field of fire? */
int  gunner_covers(s32 x, s32 y);
/* degrees above the tail line (negative = below, the blind side) of a
   point, as the gunner sees it; 999 when no gunner can fire */
int  gunner_bearing(s32 x, s32 y);

#endif
