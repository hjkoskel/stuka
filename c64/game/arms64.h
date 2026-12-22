/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * arms64.h -- the player's guns and bombs: the trigger, the double tap
 * that releases a bomb (plan 11.1), loads (src/player.c on the PC)
 */

#ifndef STUKA64_ARMS64_H
#define STUKA64_ARMS64_H

#include "types64.h"

#define TAP_TICKS 7             /* 0.28 s between two presses */

extern u16 ar_rounds[2];        /* of the first and the second guns */
extern u8 ar_centre;            /* the bomb under the fuselage, or NONE */
extern u8 ar_wings;             /* bombs under the wings */
extern u8 ar_shown;             /* 0: the HUD must redraw the load */

void arms_rearm(void);          /* full load */
u8   arms_low(void);            /* something to load at home? */
void arms_tick(void);           /* after the flight step */

#endif
