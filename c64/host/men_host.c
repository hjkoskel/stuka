/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* men_host.c -- the reference of game/men.s. Each soldier acts every 4th
 * tick; far from the aircraft he only finishes what he was doing. */

#include "../game/aa64.h"
#include "../game/effects64.h"
#include "../game/flight64.h"
#include "../game/game.h"
#include "../game/ground.h"
#include "../game/math64.h"
#include "../game/men64.h"
#include "../game/mission64.h"
#include "../game/player64.h"
#include "../game/sound64.h"
#include "../game/units64.h"

#define TOP 768                 /* so_y counts from here */
#define FAR 9999
#define NEAR 256
#define RIFLE_RANGE 170
#define RIFLE_ALT 130

u8 so_n;
u8 so_xl[N_MEN], so_xh[N_MEN], so_y[N_MEN], so_st[N_MEN], so_gun[N_MEN], so_off[N_MEN], so_t[N_MEN];
/* the last blasts and bullets; each soldier looks at them once */
#define N_BANGS 6
static s16 ba_x[N_BANGS], ba_y[N_BANGS];
static u8 ba_r[N_BANGS], ba_left[N_BANGS], ba_next, bangs;

static u8 me;                   /* the soldier at work */
static s16 my_x;

void men_clear(void) {
    u8 i;
    for (i = 0; i < N_BANGS; ++i)
        ba_left[i] = 0;
    ba_next = bangs = 0;
}

void __fastcall__ men_blast(u8 r) {
    ba_x[ba_next] = g_x;
    ba_y[ba_next] = g_y;
    ba_r[ba_next] = r;
    ba_left[ba_next] = bangs = 4;
    if (++ba_next == N_BANGS)
        ba_next = 0;
}

/* 1: he is dead */
static u8 bang(void) {
    u8 k = N_BANGS, r, d;
    s16 feet = so_y[me] + (TOP - 2);
    do {
        --k;
        if (!ba_left[k])
            continue;
        nd_x = my_x - ba_x[k];
        nd_y = feet - ba_y[k];
        d = near_dist();
        r = ba_r[k];
        if (d <= (u8)(r + 2)) {
            so_st[me] = MEN_DEAD | (so_st[me] & MEN_LEFT);
            g_x = my_x;
            g_y = feet;
            fx_dust();
            sfx_at(SFX_DIE);
            pl_score += 2;
            ++pl_men;
            return 1;
        }
        if (r >= 8 && d <= (u8)((r << 2) + 20))
            so_st[me] = (so_st[me] & MEN_LEFT) | MEN_PANIC | 0x40;
    } while (k);
    return 0;
}

/* px to the side he looks to: 0 if a river or a steep bank stops him */
static u8 step(u8 px) {
    s16 x = my_x, y;
    u8 off = px >> 1;
    if (so_st[me] & MEN_LEFT) {
        x -= px;
        off = -off;
        y = x - 4;
    } else {
        x += px;
        y = x + 4;
    }
    if (x < 8 || x > (s16)(world_w - 8) || (ground_type(y) & SURF_MASK) == SURF_WATER)
        return 0;
    y = ground_y(x) - (TOP + 1);
    if (y < (s16)so_y[me] - 4)
        return 0;
    so_xl[me] = (u8)x;
    so_xh[me] = (u8)((u16)x >> 8);
    so_y[me] = (u8)y;
    so_off[me] += off;
    return 1;
}

static void turn(u8 left) {
    so_st[me] = (so_st[me] & MEN_STATE) | (left ? MEN_LEFT : 0);
}

static void state(u8 st) {
    so_st[me] = (so_st[me] & MEN_LEFT) | st;
}

static void man(void) {
    u8 st = so_st[me] & MEN_STATE, off, gun;
    s16 dx, alt;

    if (st == MEN_DEAD)
        return;
    my_x = so_xl[me] | so_xh[me] << 8;
    if (bangs && bang())
        return;
    dx = pl_dead ? FAR : fl_x - my_x;
    if (dx >= NEAR || dx <= -NEAR) {
        if (st == MEN_IDLE)
            return;
        if (st == MEN_AIM) {
            state(MEN_IDLE);
            return;
        }
        dx = FAR;
    }
    alt = so_y[me] + TOP - fl_y;
    gun = so_gun[me];
    if (gun != NONE && !(un_flags[gn_unit[gun]] & UF_ALIVE)) {
        so_gun[me] = gun = NONE;        /* the gun is gone: a rifleman now */
        so_off[me] = 0;
    }

    /* the siren of a diving Stuka breaks nerves; so did a blast nearby */
    if (st != MEN_PANIC && dx != FAR && pl_dive > 40 && snd_wail > 512 && alt > 0 &&
        rng() < (u8)((u8)(snd_wail >> 5) + (u8)(snd_wail >> 7)))
        so_st[me] |= 0x40;
    if (so_st[me] & 0x40) {
        state(MEN_PANIC);
        so_t[me] = 15 + rng_to(22);
        turn(dx != FAR && dx > 0);
        return;
    }

    off = so_off[me];
    if (st == MEN_PANIC) {
        if (!step((so_t[me] & 1) ? 6 : 4))
            so_st[me] ^= MEN_LEFT;
        if (!--so_t[me]) {
            state(MEN_WALK);
            so_t[me] = 8;
            if (gun == NONE)
                so_off[me] = 0;
        }
        return;
    }
    if (gun != NONE) {                  /* back to the gun, and serve it */
        if (off) {
            turn(!(off & 0x80));
            state(step(off == 1 || off == 255 ? 2 : 4) ? MEN_WALK : MEN_IDLE);
        } else {
            state(dx != FAR && alt > 0 ? MEN_AIM : MEN_IDLE);
            turn(my_x > gn_x[gun]);
        }
        return;
    }
    if (dx < RIFLE_RANGE && dx > -RIFLE_RANGE && alt > 4 && alt < RIFLE_ALT) {
        state(MEN_AIM);
        turn(dx < 0);
        if (!--so_t[me]) {
            g_x = my_x;
            g_y = so_y[me] + (TOP - 4);
            rifle_fire();
            so_t[me] = 8 + rng_to(9);
        }
    } else if (st == MEN_WALK) {
        if (!step(2) || (u8)(off + 15) > 30 || rng() < 10)
            state(MEN_IDLE);
    } else {
        state(MEN_IDLE);
        gun = rng();
        if (gun < 7) {
            off += 5;                   /* more than 10 px away: back */
            state(MEN_WALK);
            turn(off & 0x80 ? 0 : off > 10 ? 1 : gun & 1);
        }
    }
}

void men_tick(void) {
    u8 k;
    for (me = (u8)g_tick & 3; me < so_n; me += 4)
        man();
    if (bangs) {
        bangs = 0;
        for (k = 0; k < N_BANGS; ++k)
            if (ba_left[k] && --ba_left[k])
                bangs = 1;
    }
}

u8 men_ready(u8 gun) {
    u8 i, n = 0;
    for (i = gn_first[gun]; i < so_n && so_gun[i] == gun; ++i)
        if ((so_st[i] & MEN_STATE) < MEN_PANIC && (u8)(so_off[i] + 1) < 3)
            ++n;
    return n;
}

u16 pl_men;

void men_start(void) {
    u16 at = M16(MF_MEN);
    u8 i;
    so_n = M8(MF_NMEN);
    for (i = 0; i < so_n; ++i) {
        so_xl[i] = M8(at);
        so_xh[i] = M8(at + 1);
        so_gun[i] = M8(at + 2);
        so_y[i] = (u8)(ground_y(so_xl[i] | so_xh[i] << 8) - 1 - TOP);
        so_st[i] = rng() & MEN_LEFT;
        so_off[i] = 0;
        so_t[i] = 8 + rng_to(16);
        at += 3;
    }
    men_clear();
}
