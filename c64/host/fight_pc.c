/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* fight_pc.c MISSION -- the PC's side of fight.h; run from the repository root */

#include <stdio.h>
#include <string.h>
#include "../../src/types.h"
#include "../../src/config.h"
#include "../../src/fighters.h"
#include "../../src/fixmath.h"
#include "../../src/game.h"
#include "../../src/gunner.h"
#include "../../src/mission.h"
#include "../../src/player.h"
#include "../../src/rng.h"
#include "../../src/units.h"
#include "../../src/weapons.h"
#include "../../src/world.h"
#include "fight.h"

static Unit all[MAX_UNITS];
static int was[MAX_FIGHTERS], ammo[MAX_FIGHTERS];

static int begin(const Fight *f, unsigned seed) {
    char spec[64];
    rng_seed(seed);
    weapons_clear();
    fighters_clear();
    mission.escort[0] = 0;
    mission.alarm = 0;
    memset(was, 0, sizeof(was));
    if (f == &strike)
        memcpy(units, all, sizeof(all));
    player.hp_gunner = f->gunner ? 100 : 0;
    gunner_reset();
    sprintf(spec, "%s %d right %d", f->type, f->n, wave_alt);
    fighters_spawn_wave(spec);
    if (f->escorts) {
        sprintf(spec, "bf109g6 %d", f->escorts);
        fighters_escort_join(spec);
    }
    return 1;
}

static void place(double x, double y, double vx) {
    Flight *f = &player.fl;
    f->x = (s32)(x * 256);
    f->y = (s32)(y * 256);
    f->vx = (s32)(vx * 256);
    f->vy = 0;
    f->speed = (s32)(vx * 1024);
    f->angle = 0;
    f->upside_down = 0;
    f->on_ground = 0;
    player.state = 0;
    player.hp_airframe = 30000;
    player.hp_engine = 30000;
    if (player.hp_gunner > 0)
        player.hp_gunner = 100;
    player.fuel_leak = player.fire = player.controls_hit = 0;
}

static void step(void) {
    static int hp[MAX_FIGHTERS];
    int i, had = player.hits_taken, rear = gunner.ammo;
    game.tick++;
    fighters_tick();
    gunner_tick();
    rear_shots += rear - gunner.ammo;
    weapons_tick();
    hits += player.hits_taken - had;
    damage += 30000 - player.hp_airframe + 30000 - player.hp_engine;
    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *k = &fighters[i];
        int falls = k->active && k->state == FS_FALLING;
        if (k->active && was[i] == 1 && k->hp < hp[i])
            rear_damage += hp[i] - MAX(0, k->hp);
        hp[i] = k->hp;
        alive += k->active && !falls;
        if (k->active && k->side == SIDE_SOVIET && was[i] && k->ammo < ammo[i])
            shots += ammo[i] - k->ammo;
        ammo[i] = k->ammo;
        if (falls && was[i] == 1) {
            if (k->side == SIDE_SOVIET)
                downed++;
            else
                lost++;
        }
        was[i] = !k->active ? 0 : falls ? 2 : 1;
    }
}

static int units_left(void) {
    int i, n = 0;
    for (i = 0; i < MAX_UNITS; i++)
        n += units[i].active && units[i].alive && units[i].side == SIDE_GERMAN;
    return n;
}

static int il2_left(void) {
    return fighters[0].active + fighters[1].active;
}

int main(int argc, char **argv) {
    if (argc != 3 || !game_load_assets() || !game_start(argv[2], NULL))
        return 1;
    per_tick = 1;
    memcpy(all, units, sizeof(all));
    strikes();
    if (!game_start(argv[1], NULL))
        return 1;
    memset(units, 0, sizeof(Unit) * MAX_UNITS);
    fight(900);
    return 0;
}
