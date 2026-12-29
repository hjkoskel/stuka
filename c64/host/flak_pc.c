/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* flak_pc.c MISSION -- the PC's side of flak.h; run from the repository root */

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../../src/types.h"
#include "../../src/config.h"
#include "../../src/aa.h"
#include "../../src/fixmath.h"
#include "../../src/game.h"
#include "../../src/infantry.h"
#include "../../src/player.h"
#include "../../src/rng.h"
#include "../../src/units.h"
#include "../../src/weapons.h"
#include "../../src/world.h"
#include "flak.h"

static Soldier men[MAX_SOLDIERS];
static Unit all[MAX_UNITS];

static int only(int w) {
    int i, gun = -1, x = -1;
    memcpy(soldiers, men, sizeof(men));
    memcpy(units, all, sizeof(all));
    for (i = 0; i < MAX_UNITS; i++) {
        if (units[i].active && w < 3 && gun < 0 && !strcmp(unit_types[units[i].type].id, weapons[w]))
            x = units[gun = i].x;
        else
            units[i].active = 0;
    }
    for (i = 0; i < MAX_SOLDIERS; i++) {
        Soldier *s = &soldiers[i];
        if (s->active && w == 3 && s->gun < 0 && (x < 0 || ABS(s->x - x) < 60))
            x = x < 0 ? s->x : x;
        else if (!s->active || w == 3 || s->gun != gun)
            s->active = 0;
    }
    return x;
}

static void begin(unsigned seed) {
    int i;
    rng_seed(seed);
    weapons_clear();
    for (i = 0; i < MAX_SOLDIERS; i++) {
        int on = soldiers[i].active;
        soldiers[i] = men[i];
        soldiers[i].active = on;
        soldiers[i].cooldown = 30 + rng_range(60);
    }
}

static void place(double x, double y, double vx, double vy, int speed, int dive) {
    Flight *f = &player.fl;
    f->x = (s32)(x * 256);
    f->y = (s32)(y * 256);
    f->vx = (s32)(vx * 256);
    f->vy = (s32)(vy * 256);
    f->speed = speed;
    f->angle = dive ? ANG(360 - dive) : 0;
    f->on_ground = 0;
    player.state = 0;
    player.hp_airframe = 30000;
    player.hp_engine = 30000;
    player.hp_gunner = 0;
    player.fuel_leak = player.fire = player.controls_hit = 0;
    player.siren = dive ? (speed - 2200) / 6 : 0;
}

static void step(void) {
    int i, had = player.hits_taken;
    game.tick++;
    infantry_tick();
    aa_tick();
    for (i = 0; i < MAX_PROJ; i++)
        rounds += proj[i].type && proj[i].age == 0;
    weapons_tick();
    hits += player.hits_taken - had;
    damage += 30000 - player.hp_airframe + 30000 - player.hp_engine;
}

int main(int argc, char **argv) {
    if (argc != 2 || !game_load_assets() || !game_start(argv[1], NULL))
        return 1;
    memcpy(men, soldiers, sizeof(men));
    memcpy(all, units, sizeof(all));
    per_tick = 1;
    fly(900);
    return 0;
}
