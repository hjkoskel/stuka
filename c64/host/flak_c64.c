/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* flak_c64.c MISSION_BIN -- the C64's side of flak.h */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../game/aa64.h"
#include "../game/flight64.h"
#include "../game/game.h"
#include "../game/math64.h"
#include "../game/men64.h"
#include "../game/mission64.h"
#include "../game/player64.h"
#include "../game/sound64.h"
#include "../game/units64.h"
#include "../game/weapons64.h"
#include "hw_host.h"
#include "flak.h"

static int gun, the_x;

static int absent(int i) {
    return gun >= 0 ? so_gun[i] != gun : so_gun[i] != NONE || abs((so_xl[i] | so_xh[i] << 8) - the_x) >= 60;
}

static int only(int w) {
    int i;
    host_load(-1);
    game_init();
    gun = the_x = -1;
    for (i = 0; i < gn_n; i++)
        if (w < 3 && gun < 0 && un_type[gn_unit[i]] == GUN_FIRST + w)
            the_x = gn_x[gun = i];
    for (i = 0; w == 3 && i < so_n && the_x < 0; i++)
        if (so_gun[i] == NONE)
            the_x = so_xl[i] | so_xh[i] << 8;
    return the_x;
}

static void begin(unsigned seed) {
    int i;
    rng_s = (u16)(seed * 40503u | 1);
    weapons_start();
    men_start();
    aa_start();
    for (i = 0; i < so_n; i++) {
        if (absent(i))
            so_st[i] = MEN_DEAD;
        so_t[i] = 6 + rng_to(13);
    }
}

static void place(double x, double y, double vx, double vy, int speed, int dive) {
    fl_x = (s16)x;
    fl_y = (s16)y;
    fl_vx = (s16)(vx * 256 * per_tick);
    fl_vy = (s16)(vy * 256 * per_tick);
    fl_speed = (u16)speed;
    fl_ang = (u16)(65536 - dive * 65536 / 360);
    pl_dive = (s8)dive;
    fl_ground = pl_dead = 0;
    pl_airframe = pl_engine = 250;
    pl_gunner = pl_leak = pl_fire = pl_controls = 0;
    snd_wail = dive ? (speed - 2200) / 6 * 8 : 0;
}

static void step(void) {
    int i, had = pl_hits;
    ++g_tick;
    men_tick();
    aa_tick();
    for (i = 0; i < N_PROJ; i++)
        rounds += pr_type[i] && pr_age[i] == 0;
    weapons_tick();
    hits += pl_hits - had;
    damage += 250 - pl_airframe + 250 - pl_engine;
}

int main(int argc, char **argv) {
    if (argc != 2)
        return 1;
    host_mission_path = argv[1];
    per_tick = 1.2;
    fly(900);
    return 0;
}
