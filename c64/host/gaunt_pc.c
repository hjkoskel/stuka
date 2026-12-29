/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* gaunt_pc.c MISSION -- the PC's side of gaunt.h; run from the repository root */

#include <stdio.h>
#include <string.h>
#include "../../src/types.h"
#include "../../src/config.h"
#include "../../src/aa.h"
#include "../../src/fighters.h"
#include "../../src/fixmath.h"
#include "../../src/game.h"
#include "../../src/gunner.h"
#include "../../src/infantry.h"
#include "../../src/mission.h"
#include "../../src/player.h"
#include "../../src/rng.h"
#include "../../src/units.h"
#include "../../src/weapons.h"
#include "../../src/world.h"
#include "gaunt.h"

static const char *id;
static int was[MAX_FIGHTERS], ammo[MAX_FIGHTERS], fell[MAX_FIGHTERS];

static int begin(unsigned seed) {
    if (!game_start(id, NULL))
        return 0;
    rng_seed(seed);
    memset(was, 0, sizeof(was));
    mission_alarm();
    return world.w;
}

static void place(double x, double y, double vx, int speed) {
    Flight *f = &player.fl;
    f->x = (s32)(x * 256);
    f->y = (s32)(y * 256);
    f->vx = (s32)(vx * 256);
    f->vy = 0;
    f->speed = speed;
    f->angle = vx < 0 ? ANG(180) : 0;
    f->upside_down = vx < 0;
    f->on_ground = 0;
    player.state = 0;
    player.hp_airframe = 30000;
    player.hp_engine = 30000;
    if (alone)
        player.hp_gunner = 0;
    if (player.hp_gunner > 0)
        player.hp_gunner = 100;
    player.fuel_leak = player.fire = player.controls_hit = 0;
    game.result = RESULT_NONE;
}

static void step(void) {
    int i, had = player.hits_taken;
    game.tick++;
    gunner_tick();
    weapons_tick();
    units_tick();
    if (only != 2) {
        aa_tick();
        infantry_tick();
    }
    if (only != 1)
        fighters_tick();
    mission_tick();
    hits += player.hits_taken - had;
    damage += 30000 - player.hp_airframe + 30000 - player.hp_engine;
    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *k = &fighters[i];
        int in = k->active && k->side == SIDE_SOVIET;
        met += in && !was[i];
        if (in && was[i] && k->ammo < ammo[i])
            shots += ammo[i] - k->ammo;
        ammo[i] = k->ammo;
        downed += in && k->state == FS_FALLING && !fell[i];
        rams += in && k->state == FS_FALLING && !fell[i] &&
                fx_dist(FX_INT(player.fl.x - k->fl.x), FX_INT(player.fl.y - k->fl.y)) < 9;
        fell[i] = in && k->state == FS_FALLING;
        alive += in && !fell[i];
        was[i] = in;
    }
}

int main(int argc, char **argv) {
    if (argc < 2 || !game_load_assets())
        return 1;
    id = argv[1];
    per_tick = 1;
    gauntlet(argv[2]);
    return 0;
}
