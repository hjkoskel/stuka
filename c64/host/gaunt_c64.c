/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* gaunt_c64.c MISSION_BIN -- the C64's side of gaunt.h */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../game/aa64.h"
#include "../game/blast.h"
#include "../game/crater.h"
#include "../game/fighters.h"
#include "../game/flight64.h"
#include "../game/game.h"
#include "../game/ground.h"
#include "../game/math64.h"
#include "../game/men64.h"
#include "../game/mission64.h"
#include "../game/player64.h"
#include "../game/rules.h"
#include "../game/units64.h"
#include "../game/vehicles.h"
#include "../game/weapons64.h"
#include "hw_host.h"
#include "gaunt.h"

static u8 was[N_FI], ammo[N_FI], fell[N_FI];

static int begin(unsigned seed) {
    host_load(-1);
    game_init();
    rng_s = (u16)(seed * 40503u | 1);
    memset(was, 0, sizeof(was));
    ms_alarm = 1;
    return world_w;
}

static void place(double x, double y, double vx, int speed) {
    fl_x = (s16)x;
    fl_y = (s16)y;
    fl_vx = (s16)(vx * 256 * per_tick);
    fl_vy = 0;
    fl_speed = (u16)speed;
    fl_ang = vx < 0 ? 0x8000u : 0;
    fl_ud = vx < 0;
    pl_dive = 0;
    fl_ground = pl_dead = 0;
    pl_airframe = pl_engine = 250;
    if (alone)
        pl_gunner = 0;
    if (pl_gunner)
        pl_gunner = 100;
    pl_leak = pl_fire = pl_controls = 0;
    ms_result = RES_NONE;
}

static long full, in_all;                /* ticks with no place for another enemy round */

static void step(void) {
    int i, had = pl_hits;
    for (i = 14; i < 26 && pr_type[i]; i++)
        ;
    full += i == 26;
    in_all++;
    ++g_tick;
    veh_tick();
    weapons_tick();
    fighters_hits();
    if (only != 2) {
        men_tick();
        aa_tick();
    }
    if (only != 1)
        fighters_tick();
    if (units_dying)
        units_tick();
    else if (g_tick & 1)
        blast_tick();
    else
        crater_tick();
    rules_tick();
    hits += (u8)(pl_hits - had);
    damage += 250 - pl_airframe + 250 - pl_engine;
    for (i = 0; i < N_FI; i++) {
        int in = fi_st[i] != FS_FREE && !(fi_flags[i] & FF_GERMAN);
        met += in && !was[i];
        if (in && was[i] && fi_ammo[i] < ammo[i])
            shots += ammo[i] - fi_ammo[i];
        ammo[i] = fi_ammo[i];
        downed += in && fi_st[i] == FS_FALLING && !fell[i];
        rams += in && fi_st[i] == FS_FALLING && !fell[i] && abs(fl_x - (s16)(fi_xl[i] | fi_xh[i] << 8)) < 9 &&
                abs(fl_y - (s16)(fi_yl[i] | fi_yh[i] << 8)) < 7;
        fell[i] = in && fi_st[i] == FS_FALLING;
        alive += in && !fell[i];
        was[i] = (u8)in;
    }
}

int main(int argc, char **argv) {
    if (argc < 2)
        return 1;
    host_mission_path = argv[1];
    per_tick = 1.2;
    gauntlet(argv[2]);
    fprintf(stderr, "no place for a round: %.1f %% of the ticks\n", 100. * full / in_all);
    return 0;
}
