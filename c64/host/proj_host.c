/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* proj_host.c -- the reference of game/proj.s */

#include "../game/ground.h"
#include "../game/flight64.h"
#include "../game/player64.h"
#include "../game/weapons64.h"
#include "hw_host.h"

u8 pr_type[N_PROJ], pr_kind[N_PROJ], pr_pen[N_PROJ], pr_age[N_PROJ], pr_life[N_PROJ], pr_crutch[N_PROJ];
u8 pr_xf[N_PROJ], pr_xl[N_PROJ], pr_xh[N_PROJ], pr_yf[N_PROJ], pr_yl[N_PROJ], pr_yh[N_PROJ];
u8 pr_vxl[N_PROJ], pr_vxh[N_PROJ], pr_vyl[N_PROJ], pr_vyh[N_PROJ];
u8 pr_grav, pr_grav2;
s16 pr_cdx, pr_cdy;
u8 hit_n, hit_i[MAX_HITS], hit_what[MAX_HITS];

static void add(u8 *f, u8 *l, u8 *h, int v) {
    s32 p = (s16)(*l | *h << 8) * 256 + *f + v;
    *f = (u8)p;
    *l = (u8)(p >> 8);
    *h = (u8)(p >> 16);
}

s16 pn_x, pn_y, pn_vx, pn_vy;
u8 pn_kind;

u8 proj_new(u8 type) {
    static const u8 first[5] = { 0, 0, 26, 14, 14 }, behind[5] = { 0, 14, N_PROJ, 26, 26 };
    int i = first[type], end = behind[type];
    while (pr_type[i])
        if (++i == end)
            return 255;
    pr_type[i] = type;
    pr_kind[i] = pn_kind;
    pr_pen[i] = pr_age[i] = pr_life[i] = pr_crutch[i] = pr_xf[i] = pr_yf[i] = 0;
    pr_xl[i] = (u8)pn_x;
    pr_xh[i] = (u8)(pn_x >> 8);
    pr_yl[i] = (u8)pn_y;
    pr_yh[i] = (u8)(pn_y >> 8);
    pr_vxl[i] = (u8)pn_vx;
    pr_vxh[i] = (u8)(pn_vx >> 8);
    pr_vyl[i] = (u8)pn_vy;
    pr_vyh[i] = (u8)(pn_vy >> 8);
    return (u8)i;
}

static int within(int i, int half) {
    int dx = PR_X(i) - fl_x + half, dy = PR_Y(i) - fl_y + half;
    return !pl_dead && dx >= 0 && dx < 2 * half && dy >= 0 && dy < 2 * half;
}

static void hit(int i, u8 what) {
    if (hit_n == MAX_HITS) {
        pr_type[i] = 0;
    } else {
        hit_what[hit_n] = what;
        hit_i[hit_n++] = (u8)i;
    }
}

void proj_step(void) {
    int i, k;
    hit_n = 0;
    for (i = N_PROJ - 1; i >= 0; i--) {
        int vx = PR_VX(i), vy = PR_VY(i);
        u8 what = 0;
        if (!pr_type[i])
            continue;
        if (pr_age[i] < 255)
            pr_age[i]++;
        if (pr_type[i] != PR_BOMB) {
            if (pr_age[i] > pr_life[i]) {
                if (pr_type[i] == PR_SHELL)
                    hit(i, PR_FUSE);
                else
                    pr_type[i] = 0;
                continue;
            }
        } else if (pr_crutch[i]) {
            pr_crutch[i]--;
            add(&pr_xf[i], &pr_xl[i], &pr_xh[i], pr_cdx);
            add(&pr_yf[i], &pr_yl[i], &pr_yh[i], pr_cdy);
        }
        {
        int close = pr_type[i] >= PR_ENEMY && within(i, 40);
        int low = (PR_Y(i) * 256 + pr_yf[i] + vy) >> 8 >= band_y;
        if (!close && (!low || pr_type[i] >= PR_ENEMY)) {
            add(&pr_xf[i], &pr_xl[i], &pr_xh[i], vx);
            add(&pr_yf[i], &pr_yl[i], &pr_yh[i], vy);
            if (low)
                what = ground_hit(PR_X(i), PR_Y(i));
        } else {
            /* steps of less than 4 px, or a quarter tick */
            int m = (vx < 0 ? ~vx : vx) >> 8 | (vy < 0 ? ~vy : vy) >> 8, b = m < 4 ? 0 : m < 8 ? 1 : 2;
            for (k = 1 << b; k && !what; k--) {
                add(&pr_xf[i], &pr_xl[i], &pr_xh[i], vx >> b);
                add(&pr_yf[i], &pr_yl[i], &pr_yh[i], vy >> b);
                if (pr_type[i] < PR_ENEMY || k == 1)    /* theirs: only at the end */
                    what = ground_hit(PR_X(i), PR_Y(i));
                if (what)
                    break;
                if (pr_type[i] < PR_ENEMY)
                    what = veh_test_host(PR_X(i), PR_Y(i));
                else if (within(i, 16) && plane_hit((u8)i))
                    what = PR_PLANE;
            }
        }
        }
        if (what) {
            hit(i, what);
            continue;
        }
        if (pr_type[i] != PR_SHELL)
            vy += pr_type[i] == PR_BOMB ? pr_grav : pr_grav2;
        pr_vyl[i] = (u8)vy;
        pr_vyh[i] = (u8)(vy >> 8);
        if (PR_X(i) < 0 || (u16)PR_X(i) >= world_w)
            pr_type[i] = 0;
    }
}
