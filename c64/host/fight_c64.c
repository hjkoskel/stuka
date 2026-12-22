/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* fight_c64.c MISSION_BIN... -- the C64's side of fight.h */

#include <stdio.h>
#include <string.h>
#include "../game/aa64.h"
#include "../game/crater.h"
#include "../game/fighters.h"
#include "../game/flight64.h"
#include "../game/game.h"
#include "../game/ground.h"
#include "../game/math64.h"
#include "../game/mission64.h"
#include "../game/player64.h"
#include "../game/rules.h"
#include "../game/units64.h"
#include "../game/weapons64.h"
#include "hw_host.h"
#include "tables.h"
#include "fight.h"

static u8 was[N_FI], ammo[N_FI];

static int type_of(const char *name) {
    static const char *const names[] = { "i16", "yak1", "la5", "la7", "yak3", "il2", "", "", "bf109g6" };
    int k;
    for (k = 0; k < M8(MF_FTYPES); k++)
        if (!strcmp(names[M8(M16(MF_FTYPE_AT) + k * FT_SIZE)], name))
            return k;
    return -1;
}

static int begin(const Fight *f, unsigned seed) {
    int t = type_of(f->type), e = f->escorts ? type_of("bf109g6") : 0;
    int i, y, alt;
    if (t < 0 || e < 0)
        return 0;
    if (f == &strike) {
        units_start();
        crater_start();
    }
    rng_s = (u16)(seed * 40503u | 1);
    weapons_start();
    M8(MF_ESCORT) = (u8)(e | f->escorts << 2);
    fighters_start();
    opt_aa = 1;
    ms_alarm = 0;
    memset(was, 0, sizeof(was));
    pl_gunner = f->gunner ? 100 : 0;
    rg_ammo = fd.rear_n;
    /* a mission file has room for 510 px */
    alt = wave_alt > 510 ? 510 : wave_alt;
    fighters_wave((u16)(t | f->n << 2 | (alt / 2) << 8));
    for (i = 0; i < N_FI; i++) {
        y = (fi_yl[i] | fi_yh[i] << 8) - (wave_alt - alt);
        if (fi_st[i] != FS_FREE) {
            fi_yl[i] = (u8)y;
            fi_yh[i] = (u8)(y >> 8);
        }
    }
    return 1;
}

static void place(double x, double y, double vx) {
    fl_x = (s16)x;
    fl_y = (s16)y;
    fl_vx = (s16)(vx * 256 * per_tick);
    fl_vy = 0;
    fl_speed = (u16)(vx * 1024);
    fl_ang = 0;
    pl_dive = 0;
    fl_ud = fl_ground = pl_dead = 0;
    pl_airframe = pl_engine = 250;
    if (pl_gunner)
        pl_gunner = 100;
    pl_leak = pl_fire = pl_controls = 0;
}

static void step(void) {
    static u8 hp[N_FI];
    int i, had = pl_hits;
    ++g_tick;
    weapons_tick();
    fighters_hits();
    fighters_tick();
    if (units_dying)
        units_tick();
    hits += pl_hits - had;
    damage += 250 - pl_airframe + 250 - pl_engine;
    for (i = 0; i < 14; i++)
        rear_shots += pr_type[i] == PR_BULLET && pr_age[i] == 0;
    for (i = 0; i < N_FI; i++) {
        int german = fi_flags[i] & FF_GERMAN;
        if (!german && was[i] && fi_st[i] != FS_FREE && fi_ammo[i] < ammo[i])
            shots += ammo[i] - fi_ammo[i];
        ammo[i] = fi_ammo[i];
        if (fi_st[i] != FS_FREE && was[i] == 1 && fi_hp[i] < hp[i])
            rear_damage += hp[i] - fi_hp[i];
        hp[i] = fi_hp[i];
        alive += fi_st[i] != FS_FREE && fi_st[i] != FS_FALLING ? per_tick : 0;
        if (fi_st[i] == FS_FALLING && was[i] == 1) {
            if (german)
                lost++;
            else
                downed++;
        }
        was[i] = fi_st[i] == FS_FREE ? 0 : fi_st[i] == FS_FALLING ? 2 : 1;
    }
}

static int units_left(void) {
    int i, n = 0;
    for (i = 0; i < un_n; i++)
        n += (un_flags[i] & (UF_ALIVE | UF_SOVIET)) == UF_ALIVE;
    return n;
}

static int il2_left(void) {
    return fi_n;
}

int main(int argc, char **argv) {
    int i;
    per_tick = 1.2;
    for (i = 1; i < argc; i++) {
        host_mission_path = argv[i];
        host_load(0);
        game_init();
        fight(900);
        strikes();
    }
    return 0;
}
