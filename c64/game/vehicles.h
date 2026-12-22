/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * vehicles.h -- tanks, trucks, boats and trains (src/units.c on the PC).
 * They are the first ve_n units of units64.h: position, size, flags and
 * hit points are there, routes and speeds here.
 *
 * Each is up to 8 characters of the overlay pool (overlay.h). They stay
 * the same, in both screens, until the vehicle has moved 2 px or the
 * ground under it changes; only one gets a new picture per tick, so in a
 * crowd some lag a few px behind.
 *
 * C64: game/vehicles.s. Host reference: host/vehicles_host.c.
 */

#ifndef STUKA64_VEHICLES_H
#define STUKA64_VEHICLES_H

#include "types64.h"

#define N_VEH 24

extern u8 ve_n;
extern u8 ve_xf[N_VEH];         /* fraction of x */
extern u8 ve_step[N_VEH];       /* 1/256 px per tick, 0 = stands */
extern u8 ve_speed[N_VEH], ve_kind[N_VEH];
extern u8 ve_mode[N_VEH];       /* 0 none, 1 to the end of the route, 2 patrol */
extern u8 ve_lead[N_VEH];       /* train cars: the locomotive, or NONE */
extern u8 ve_ofl[N_VEH], ve_ofh[N_VEH];     /* and the distance from it */
extern u8 ve_r0l[N_VEH], ve_r0h[N_VEH], ve_r1l[N_VEH], ve_r1h[N_VEH];
extern u8 ve_drop[N_VEH];       /* its height - 1 */
extern u8 ve_al[N_VEH], ve_ah[N_VEH];       /* its two pictures */

void veh_clear(void);           /* a new mission: nothing is drawn yet */
void veh_tick(void);
void veh_draw(void);            /* after ov_begin(), before all other overlays */
void __fastcall__ veh_dirty(u16 col);       /* a char column of the terrain changed */

#endif
