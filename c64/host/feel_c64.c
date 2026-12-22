/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* feel_c64.c -- the C64 side of tools/feelcheck.py */
#include <stdio.h>
#include <string.h>
#include "../game/flight64.h"
#include "../game/ground.h"
#include "../game/math64.h"
#include "../game/mission64.h"
#define HZ 25
#define GROUND 900
u8 mission_mem[MISSION_SIZE];
u8 disp_peek(u16 addr);
u8 disp_peek(u16 addr) { (void)addr; return 0; }
static const char *const ids[] = { "ju87b2", "ju87g1", "ju87d5", "bf109e7", "bf109f4", "bf109g6", "bf109k4",
    "fw190a4", "fw190a8", "fw190f8", "fw190d9", "me262a1", "me262a2" };
static void w16(int at, int v) { mission_mem[at] = (u8)v; mission_mem[at + 1] = (u8)(v >> 8); }
static void ground_init(void) {     /* one column: a flat runway */
    mission_mem[MF_NCOLS] = 1;
    mission_mem[MF_BAND_TOP] = 112;
    mission_mem[MF_BAND_ROWS] = 1;
    w16(MF_WIDTH, 1875);
    w16(MF_MAP, 64);
    w16(MF_CHARS, 2000);
    w16(MF_COLS, 2100);
    w16(MF_HEIGHTS, 2200);
    w16(MF_FLAGS, 2300);
    memset(mission_mem + 2200, GROUND - 896, 4);
    mission_mem[2300] = SURF_RUNWAY;
    ground_start();
}
static const char *plane_id(int p) { return ids[p]; }
static void start_ground(int p) {
    fd = plane_data[p];
    flight_on_ground(200, 0);
}
static void start_air(int p, int alt, int deg, int v) {
    fd = plane_data[p];
    flight_in_air(4000, GROUND - alt, (u16)(deg * 65536L / 360), v);
}
static int step(int pitch, int wheel) { return flight_step((s8)pitch, (u8)wheel); }
static void set_throttle(int t) { fl_throttle = t; flight_load(); }
static void set_brakes(int b) { fl_brakes = (u8)b; }
static void hold_level(void) { fl_ang = 0; fl_x = 4000; fl_y = 500; }
static int get_x(void) { return fl_x; }
static double get_y(void) { return fl_y + fl_yf / 256.0; }
static int get_speed(void) { return fl_speed; }
static int get_dive(void) { return flight_dive(); }
static double get_g(void) { return fl_g / 256.0; }
static int get_blackout(void) { return fl_blackout; }
static int facing_back(void) { return (u16)(fl_ang + 0x4000) >= 0x8000u; }
#include "feel.h"
