/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* impact_host.c -- the reference of game/impact.s */

#include "../game/aa64.h"
#include "../game/blast.h"
#include "../game/camera.h"
#include "../game/crater.h"
#include "../game/effects64.h"
#include "../game/flight64.h"
#include "../game/ground.h"
#include "../game/hud64.h"
#include "../game/math64.h"
#include "../game/men64.h"
#include "../game/player64.h"
#include "../game/rules.h"
#include "../game/sound64.h"
#include "tables.h"
#include "../game/units64.h"
#include "../game/weapons64.h"

#define QUEUE 8

static s16 bq_x[QUEUE], bq_y[QUEUE];
static u8 bq_r[QUEUE], bq_n, bq_wait;

void blast_start(void) {
    bq_n = bq_wait = 0;
}

void blast(u8 radius) {
    s16 x = g_x, y = g_y;
    u8 d, reach = radius << 1;
    fx_boom(radius >= 20);
    men_blast(radius);
    units_blast(radius);
    g_x = x;
    g_y = y;
    crater_add(radius < 8 ? 3 : (u8)(radius << 1) / 5);
    sfx_at(radius >= 28 ? SFX_EXPLO_HUGE : radius >= 20 ? SFX_EXPLO_BIG : SFX_EXPLO_SMALL);
    if (radius >= 20 && (u16)(x - cam_x) < 512)
        fx_light = 7;                   /* a white flash */
    if (pl_dead)
        return;
    /* caught in the blast: the reason for a minimum release altitude */
    nd_x = fl_x - x;
    nd_y = fl_y - y;
    d = near_dist();
    if (d < reach) {
        fx_shake(5);
        airframe_damage((u8)((u16)((reach - d) * un_dmg) / reach / 6));
        if (d < radius)
            engine_damage((u8)(reach - d) / 3);
    }
}

void blast_later(u8 radius) {
    if (bq_n == QUEUE)
        return;
    bq_x[bq_n] = g_x;
    bq_y[bq_n] = g_y;
    bq_r[bq_n] = radius;
    if (!bq_n)
        bq_wait = 2;                    /* in steps of 2 ticks */
    ++bq_n;
}

void blast_tick(void) {
    u8 i, r;
    if (!bq_n || --bq_wait)
        return;
    g_x = bq_x[0];
    g_y = bq_y[0];
    r = bq_r[0];
    un_dmg = r * 6;
    --bq_n;
    for (i = 0; i < bq_n; ++i) {
        bq_x[i] = bq_x[i + 1];
        bq_y[i] = bq_y[i + 1];
        bq_r[i] = bq_r[i + 1];
    }
    bq_wait = 1;
    blast(r);
}

void bomb_impact(u8 k) {
    u8 i = hit_i[k], what = hit_what[k], u = NONE, r = bomb_radius[pr_kind[i]];
    s16 x = PR_X(i), y = PR_Y(i);
    if (pr_kind[i] != 4)                /* the Il-2's */
        ms_alarm = 1;
    un_dmg = bomb_damage[pr_kind[i]];
    impact_dive = pr_life[i] ? pr_life[i] : 1;
    g_x = x;
    g_y = y;
    if (what != PR_WATER) {
        u = what & PR_VEH ? (u8)(what & 0x7F) : unit_at();
        if (u != NONE) {
            m_a = un_dmg >> 1;
            unit_damage(u);             /* a direct hit */
            g_x = x;
            g_y = y;
        }
        blast(r);
    } else {
        fx_dust();
        sfx_at(SFX_SPLASH);
        un_dmg /= 3;
        units_blast(r >> 1);
    }
    if ((u != NONE || units_hits) && pr_kind[i] != 4)
        ++pl_bomb_hits;
    impact_dive = 0;
}

static u8 fifth;

void weapons_start(void) {
    u8 i;
    for (i = 0; i < N_PROJ; ++i)
        pr_type[i] = 0;
    fifth = 0;
}

/* returns 1 when it flies on: a cannon shell that glances off */
static u8 bullet_hit(u8 i, s16 x, s16 y, u8 what) {
    u8 u, pen = pr_pen[i], fade, r;
    s16 v;
    g_x = x;
    g_y = y;
    if (what != PR_WATER) {
        u = what & PR_VEH ? (u8)(what & 0x7F) : unit_at();
        if (u != NONE) {
            if (pen >= 4) {     /* a cannon shell slows down */
                m_a = pr_age[i];                /* 3/10 */
                m_b = 77;
                fade = (u8)mul16_8();
                pen = pen > fade + 3 ? pen - fade : 3;
            }
            nd_r = pen;
            pn_kind = pr_kind[i];
            pn_vx = PR_VX(i);
            pn_vy = PR_VY(i);
            ms_alarm = 1;
            r = unit_hit(u);
            g_x = x;
            sfx_at(SFX_HIT);
            if (pr_pen[i] >= 4) {
                hud_message(r == UH_RICOCHET ? "RICOCHET" : r == UH_KILL ? "KILL" : "HIT");
                if (r == UH_RICOCHET) {
                    v = PR_VX(i) >> 2;
                    pr_vxl[i] = (u8)-v;
                    pr_vxh[i] = (u8)((u16)-v >> 8);
                    pr_vyl[i] = 0;
                    pr_vyh[i] = (u8)-3;
                    pr_kind[i] = pr_pen[i] = 0;
                    pr_life[i] = pr_age[i] + 10;
                    return 1;
                }
            }
        }
    }
    g_x = x;
    g_y = y;
    if (what == PR_SOLID)
        men_blast(3);
    fx_dust();
    return 0;
}

void weapons_tick(void) {
    u8 k, i;
    s16 x, y;

    /* the PC's 15/256 px per tick and tick, times 1.44: 21.6 */
    if (++fifth == 5)
        fifth = 0;
    pr_grav = (fifth & 1) ? 21 : 22;
    pr_grav2 = fifth ? 11 : 10;
    proj_step();
    for (k = 0; k < hit_n; ++k) {
        i = hit_i[k];
        x = PR_X(i);
        y = PR_Y(i);
        if (pr_type[i] >= PR_ENEMY) {
            enemy_shot(k);
        } else if (pr_type[i] == PR_BULLET) {
            if (bullet_hit(i, x, y, hit_what[k]))
                continue;
        } else {
            if (cam_bomb == i) {
                g_x = x;
                g_y = y;
                camera_impact();
            }
            bomb_impact(k);
        }
        pr_type[i] = 0;
    }
    if (cam_bomb != NONE && pr_type[cam_bomb] != PR_BOMB)
        cam_bomb = NONE;        /* it left the world */
}
