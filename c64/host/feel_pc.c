/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* feel_pc.c -- the PC side of tools/feelcheck.py */
#include <stdio.h>
#include <string.h>
#include "../../src/types.h"
#include "../../src/config.h"
#include "../../src/fixmath.h"
#include "../../src/palette.h"
#include "../../src/flight.h"
#include "../../src/world.h"
#define HZ 30
#define GROUND 900
static Flight f;
static void ground_init(void) {
    static TerrainDef t;
    planes_load("../data/planes.txt");
    palette_init();
    t.width = 15000; t.seed = 1; t.nkeys = 1; t.keys[0].y = GROUND;
    t.nsegs = 1; t.segs[0].x1 = 15000; t.segs[0].type = SURF_RUNWAY;
    world_build(&t);
}
static const char *plane_id(int p) { return player_planes[p]; }
static void start_ground(int p) { flight_init_ground(&f, plane_def(player_planes[p]), 200, 0); }
static void start_air(int p, int alt, int deg, int v) {
    flight_init_air(&f, plane_def(player_planes[p]), 4000, GROUND - alt, ANG(deg), v);
}
static int step(int pitch, int wheel) { return flight_step(&f, pitch, wheel); }
static void set_throttle(int t) { f.throttle = t; }
static void set_brakes(int b) { f.brakes = b; }
static void hold_level(void) { f.angle = 0; f.x = TO_FX(4000); f.y = TO_FX(500); }
static int get_x(void) { return FX_INT(f.x); }
static double get_y(void) { return f.y / 256.0; }
static int get_speed(void) { return f.speed; }
static int get_dive(void) { return flight_dive_angle(&f); }
static double get_g(void) { return f.g_load / 256.0; }
static int get_blackout(void) { return f.blackout; }
static int facing_back(void) { return fx_cos(f.angle) < 0; }
#include "feel.h"
