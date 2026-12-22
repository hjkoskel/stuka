/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * flight64.h -- the flight model: the PC's flight.c at 25 Hz in 16 bits.
 * One aircraft at a time, in globals; fighters will be copied in and out.
 * Speed keeps the PC's units (six per km/h).
 */

#ifndef STUKA64_FLIGHT64_H
#define STUKA64_FLIGHT64_H

#include "types64.h"
#include "tables.h"

#define FL_LANDED   0x01
#define FL_TOOKOFF  0x02
#define FL_CRASH    0x04
#define FL_WATER    0x08
#define FL_EDGE     0x10
#define FL_STALLED  0x20

#define GEAR_H 4                /* pivot height above the ground */

extern PlaneData fd;            /* the type's data, from its file */
extern s16 fl_x, fl_y;          /* world px */
extern u8 fl_xf, fl_yf;         /* fractions */
extern u16 fl_ang;
extern u16 fl_spd8;             /* speed * 8 */
extern u16 fl_speed;
extern s16 fl_vx, fl_vy;        /* 1/256 px per tick */
extern u16 fl_throttle;         /* 0-256 */
extern u16 fl_fuel, fl_extra;   /* extra: ordnance and ammunition */
extern u16 fl_power;            /* engine condition, 0-256 */
extern u16 fl_turn;             /* control condition, 0-256 */
extern s16 fl_g;                /* 256 = 1 g */
extern u16 fl_blackout;         /* 0-256 */
extern u8 fl_ud;                /* belly up relative to the angle */
extern u8 fl_brakes, fl_ground, fl_stalled, fl_roll;

/* these two only from assembly: parameters in AX and Y, in X and A */
void flight_on_ground(s16 x, u8 facing_left);
/* only on the host so far: for tests */
void flight_in_air(s16 x, s16 y, u16 ang, u16 speed);
void flight_load(void);         /* after fl_fuel, fl_extra, fl_turn, fl_power
                                   or fl_throttle changed outside */
u8   flight_step(s8 pitch, u8 wheel_brake);     /* pitch 1 pull, -1 push */
void flight_flip(void);
s8   flight_dive(void);         /* degrees below the horizon */
s16  flight_alt(void);          /* px above the ground */
u8   flight_heading(void);      /* 0-31 */

/* all of it: game/flight.s; reference: host/flight_host.c, ground_host.c */
extern u16 fl_mass, fl_thrust_k, fl_friction;
extern u8 c_wheel, c_tail, c_other, c_nose;                 /* 0, 1 solid, 2 water */
s16  __fastcall__ flight_accel(s16 delta);          /* step of fl_spd8 */
void __fastcall__ flight_forces(s16 delta);         /* and moves it */
void flight_move(void);
void flight_contacts(void);

#endif
