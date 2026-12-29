/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* units_host.c -- the reference of game/units.s and game/dust.s */

#include "../game/blast.h"
#include "../game/display.h"
#include "../game/effects64.h"
#include "../game/game.h"
#include "../game/ground.h"
#include "../game/hud64.h"
#include "../game/math64.h"
#include "../game/men64.h"
#include "../game/mission64.h"
#include "../game/overlay.h"
#include "../game/player64.h"
#include "../game/rules.h"
#include "../game/units64.h"
#include "../game/vehicles.h"
#include "../game/view.h"
#include "../game/weapons64.h"
#include "hw_host.h"

u8 un_n, un_flags[N_UNITS];
u8 un_xl[N_UNITS], un_xh[N_UNITS], un_yl[N_UNITS], un_yh[N_UNITS], un_w[N_UNITS], un_h[N_UNITS];
u8 un_cl[N_UNITS], un_ch[N_UNITS], un_cols[N_UNITS];
s16 nd_x, nd_y;
u8 nd_r, nd_d;

u8 unit_at(void) {
    int i;
    for (i = 0; i < un_n; i++)
        if ((un_flags[i] & UF_ALIVE) && g_x >= UN_X(i) && g_x < UN_X(i) + un_w[i] &&
            g_y >= UN_Y(i) && g_y < UN_Y(i) + un_h[i])
            return (u8)i;
    return NONE;
}

u8 units_cover(u16 col) {
    int i;
    for (i = 0; i < un_n; i++) {
        int first = un_cl[i] | un_ch[i] << 8;
        if ((un_flags[i] & UF_ALIVE) && col >= first && col < first + un_cols[i])
            return 1;
    }
    return 0;
}

u8 near_dist(void) {
    int a = nd_x < 0 ? -nd_x : nd_x, b = nd_y < 0 ? -nd_y : nd_y;
    if (a > 180 || b > 180)
        return 255;
    return (u8)(a > b ? a + (b >> 2) + (b >> 3) : b + (a >> 2) + (a >> 3));
}

static int span(int p, int from, int size) {
    return p < from ? from - p : p > from + size ? p - from - size : 0;
}

u8 unit_near(u8 i) {
    for (; i < un_n; i++) {
        int dx = span(g_x, UN_X(i), un_w[i]), dy = span(g_y, UN_Y(i), un_h[i]);
        if (!(un_flags[i] & UF_ALIVE) || dx > nd_r || dy > nd_r)
            continue;
        nd_x = (s16)dx;
        nd_y = (s16)dy;
        nd_d = near_dist();
        if (nd_d <= nd_r)
            return i;
    }
    return NONE;
}

/* ---- dust */
#define N_DUST 8
static s16 du_x[N_DUST], du_y[N_DUST];
static u8 du_age[N_DUST], du_next;
#define N_PUFFS 8
static s16 pf_x[N_PUFFS], pf_y[N_PUFFS];
static u8 pf_left[N_PUFFS], pf_next;

void dust_start(void) {
    int i;
    for (i = 0; i < N_DUST; i++)
        du_age[i] = 0;
    for (i = 0; i < N_PUFFS; i++)
        pf_left[i] = 0;
    du_next = pf_next = 0;
}

void puff_new(u8 ticks) {
    pf_x[pf_next] = g_x;
    pf_y[pf_next] = g_y;
    pf_left[pf_next] = ticks;
    pf_next = (pf_next + 1) & (N_PUFFS - 1);
}

void dust_new(void) {
    du_x[du_next] = g_x;
    du_y[du_next] = g_y;
    du_age[du_next] = 1;
    du_next = (du_next + 1) & (N_DUST - 1);
}

void dust_age(void) {
    int i;
    for (i = 0; i < N_DUST; i++)
        if (du_age[i])
            du_age[i] = (du_age[i] + 1) & 7;
    for (i = 0; i < N_PUFFS; i++)
        if (pf_left[i])
            pf_left[i]--;
}

void dust_draw(void) {
    static const u8 side[8] = { 0, 2, 0, 3, 0, 4, 0, 0 }, up[8] = { 0, 0, 2, 1, 4, 2, 6, 7 };
    int i;
    for (i = N_DUST - 1; i >= 0; i--) {
        u8 a = du_age[i];
        if (!a)
            continue;
        g_y = du_y[i] - up[a];
        g_x = du_x[i] - side[a];
        ov_dot();
        if (side[a]) {
            g_x = du_x[i] + side[a];
            ov_dot();
        }
    }
    for (i = N_PUFFS - 1; i >= 0; i--)
        if (pf_left[i]) {
            g_x = pf_x[i];
            g_y = pf_y[i];
            ov_puff_host(pf_left[i]);
        }
}

/* ---- soldiers */
/* the characters of those who stand still are kept: at his feet, at his head
   (or 0), and one beside them (or 0) for the end of his rifle */
static struct { u8 c0, c1, c2, b0, b1, b2, kx, ks; s8 at2; } kept[N_MEN];
static int stale;

void men_stale_host(void) {
    stale = 1;
}

void man_broken_host(int man, u8 c) {
    if (kept[man].c0 == c || kept[man].c1 == c || kept[man].c2 == c)
        kept[man].c0 = 0;
}

/* the ground, or a kept picture of another soldier */
static int clean(u8 c) {
    return c < OV_CHAR || ov_owner_host(c) & 0x80;
}

/* feet: the cell at his feet, if he may be kept. Returns the place of a third
   cell from there, or 0 */
static int draw_man(int i, int *whole, u16 feet, u8 *under2) {
    s16 x = g_x, y = g_y, ahead = (so_st[i] & MEN_LEFT) ? -2 : 2;
    int st = so_st[i] & MEN_STATE, at2 = 0;
    if (st == MEN_DEAD) {
        ov_dot();
        g_x = x + 2;
    } else {
        ov_col(4);
        if (st == MEN_AIM) {            /* the rifle */
            g_x = x + ahead;
            g_y = y - 3;
        } else if (st && (x & 2)) {     /* the other leg */
            g_x = x - ahead;
            g_y = y;
        } else {
            return 0;
        }
    }
    if (*whole && ((g_x ^ x) & ~7)) {   /* in the next cell */
        at2 = (g_x & 4 ? -1 : 1) - (((g_y ^ y) & ~7) ? 40 : 0);
        *under2 = disp_peek((u16)(feet + at2));
        if (!clean(*under2))
            *whole = at2 = 0;
    }
    if (!ov_dot_host() && at2)
        *whole = 0;
    return at2;
}

void men_draw(void) {
    int i;
    if (stale)
        for (i = 0; i < N_MEN; i++)
            kept[i].c0 = 0;
    stale = 0;
    ov_role = OV_DARK;
    for (i = 0; i < so_n; i++) {
        int sx = (so_xl[i] | so_xh[i] << 8) - view_x, x, y, whole = 0;
        u16 feet = 0, head;
        u8 under0 = 0, under1 = 0, under2 = 0, c0, c1 = 0, c2 = 0;
        int at2;
        if (sx < 0 || sx >= 320)
            continue;
        g_x = (s16)(so_xl[i] | so_xh[i] << 8);
        g_y = (s16)(768 + so_y[i]);
        x = g_x - (view_x & ~7);
        y = g_y - (view_y & ~7);
        if (y < 0 || y >= 172)
            continue;
        if (y >= 8 && y < 168 && x < 312) {
            feet = (u16)(host_back() + (y >> 3) * 40 + (x >> 3));
            head = (u16)(feet - 40);
            under0 = disp_peek(feet);
            under1 = disp_peek(head);
            if (kept[i].c0 != 0 && kept[i].kx == so_xl[i] && kept[i].ks == so_st[i] && kept[i].b0 == under0 &&
                (kept[i].c1 == 0 || kept[i].b1 == under1) &&
                (kept[i].c2 == 0 || kept[i].b2 == disp_peek((u16)(feet + kept[i].at2)))) {
                if (kept[i].c1 != 0) {
                    disp_poke(head, kept[i].c1);
                    ov_use_host(kept[i].c1);
                }
                if (kept[i].c2 != 0) {
                    disp_poke((u16)(feet + kept[i].at2), kept[i].c2);
                    ov_use_host(kept[i].c2);
                }
                disp_poke(feet, kept[i].c0);
                ov_use_host(kept[i].c0);
                continue;
            }
            kept[i].c0 = 0;
            whole = !clean(under0) ? 0 : (so_st[i] & MEN_STATE) == MEN_DEAD || (y & 7) >= 4 ? 1 :
                    !clean(under1) ? 0 : 2;
        }
        at2 = draw_man(i, &whole, feet, &under2);
        if (!whole)
            continue;
        c0 = disp_peek(feet);
        if (whole == 2)
            c1 = disp_peek((u16)(feet - 40));
        if (at2)
            c2 = disp_peek((u16)(feet + at2));
        if (c0 < OV_CHAR || (whole == 2 && c1 < OV_CHAR))
            continue;
        kept[i].c0 = c0;
        kept[i].c1 = c1;
        kept[i].c2 = c2;
        kept[i].at2 = (s8)at2;
        kept[i].b0 = under0;
        kept[i].b1 = under1;
        kept[i].b2 = under2;
        kept[i].kx = so_xl[i];
        kept[i].ks = so_st[i];
        ov_own_host(c0, (u8)(0x80 | i));
        if (c1 != 0)
            ov_own_host(c1, (u8)(0x80 | i));
        if (c2 != 0)
            ov_own_host(c2, (u8)(0x80 | i));
    }
}

/* ---- setting up, damage, destruction */
u8 un_type[N_UNITS];
u16 un_hp[N_UNITS];
static u16 un_ruin[N_UNITS];    /* the columns of its rubble */
u8 units_hits, impact_dive;
u16 un_dmg;

void units_start(void) {
    u8 i;
    u16 at = M16(MF_OBJECTS), ruin;
    un_n = M8(MF_NOBJECTS);
    ruin = at + un_n * 12;
    for (i = 0; i < un_n; ++i) {
        un_type[i] = M8(at);
        un_flags[i] = M8(at + 1);
        if (!(un_flags[i] & UF_WRECK))
            un_flags[i] |= UF_ALIVE;
        un_xl[i] = M8(at + 2);
        un_xh[i] = M8(at + 3);
        un_yl[i] = M8(at + 4);
        un_yh[i] = M8(at + 5);
        un_w[i] = M8(at + 6);
        un_h[i] = M8(at + 7);
        un_cl[i] = M8(at + 8);
        un_ch[i] = M8(at + 9);
        un_cols[i] = M8(at + 10);
        un_hp[i] = unit_hp[un_type[i]];
        un_ruin[i] = ruin;
        ruin += un_cols[i];
        at += 12;
    }
    impact_dive = units_dying = 0;

    ve_n = M8(MF_NVEH);
    at = M16(MF_VEHICLES);
    for (i = 0; i < ve_n; ++i) {
        ve_kind[i] = unit_kind[un_type[i]];
        ve_speed[i] = unit_speed[un_type[i]];
        ve_drop[i] = un_h[i] - 1;
        ruin = MISSION_AT + (un_cl[i] | un_ch[i] << 8);
        ve_al[i] = (u8)ruin;
        ve_ah[i] = (u8)(ruin >> 8);
        ve_r0l[i] = M8(at);
        ve_r0h[i] = M8(at + 1);
        ve_r1l[i] = M8(at + 2);
        ve_r1h[i] = M8(at + 3);
        ve_mode[i] = M8(at + 4) & 15;
        if (M8(at + 4) > 15) {          /* it arrives later (rules.h) */
            un_flags[i] &= (u8)~UF_ALIVE;
            un_xh[i] = 0x60;
        }
        ve_lead[i] = M8(at + 5);
        ve_ofl[i] = M8(at + 6);
        ve_ofh[i] = M8(at + 7);
        ve_step[i] = ve_xf[i] = 0;
        at += 8;
    }
    veh_clear();
}

/* Destroyed units wait here: one per tick goes up. */
#define DYING 16
static u8 dying[DYING], dying_dive[DYING];
u8 units_dying;

static void destroy(u8 i, u8 dive) {
    u8 k, t = un_type[i], c = un_cols[i], w = un_w[i], h = un_h[i];
    s16 x = UN_X(i) + (w >> 1), foot = UN_Y(i) + h;
    u16 pts = unit_points[t];
    u8 *map, *ruin;

    g_busy = 1;
    un_flags[i] &= (u8)~UF_ALIVE;
    rules_lost(i);
    if (c) {                                /* a structure: its rubble */
        map = &M8(M16(MF_MAP) + (un_cl[i] | un_ch[i] << 8));
        ruin = &M8(un_ruin[i]);
        for (k = 0; k < c; ++k)
            if (ruin[k] != NONE)
                map[k] = ruin[k];
    }
    g_x = x;
    g_y = foot - (h >> 1);
    fx_boom(w >= 30);
    g_y = foot - 3;
    if (unit_burn[t])
        fx_fire(unit_burn[t]);
    if (un_flags[i] & UF_SOVIET) {
        if (dive >= 70) {
            pts += pts >> 1;
            hud_message("STEEP DIVE BONUS");
        }
        pl_score += pts;
    } else {
        pl_score -= pts << 1;
        hud_message("FRIENDLY UNIT LOST!");
    }
    k = unit_second[t];
    if (k) {
        g_y = foot - 4;
        blast_later(k);
    }
}

void units_tick(void) {
    --units_dying;
    destroy(dying[units_dying], dying_dive[units_dying]);
}

static u8 apply(u8 i, u16 dmg) {
    if (!dmg || !un_hp[i])
        return 0;
    if (un_hp[i] <= dmg) {
        if (units_dying == DYING)
            units_tick();
        un_hp[i] = 0;
        dying[units_dying] = i;
        dying_dive[units_dying] = impact_dive;
        ++units_dying;
        return 1;
    }
    un_hp[i] -= dmg;
    return 0;
}

void unit_damage(u8 i) {
    u8 top = unit_top[un_type[i]];
    u16 dmg = m_a;
    if (!(un_flags[i] & UF_ALIVE))
        return;
    if (top)
        dmg = (dmg << 1) / (u8)(top + 2);
    apply(i, dmg);
}

u8 unit_hit(u8 i) {
    s16 vx = pn_vx, vy = pn_vy;
    u8 t = un_type[i], arm = unit_front[t], side = 0;
    u16 d = pn_kind;
    if (vy > (vx < 0 ? -vx : vx)) {
        arm = unit_top[t];
        side = 1;
    } else if ((vx > 0) == !(un_flags[i] & UF_LEFT)) {
        arm = unit_rear[t];
        side = 1;
    }
    if (nd_r <= arm)
        return UH_RICOCHET;
    if (arm && side)
        d += d >> 1;            /* the engine and the fuel are there */
    return apply(i, d) ? UH_KILL : UH_HIT;
}

void units_blast(u8 radius) {
    u8 i;
    units_hits = 0;
    nd_r = radius;
    for (i = 0; (i = unit_near(i)) != NONE; ++i) {
        if (un_flags[i] & UF_SOVIET)
            ++units_hits;
        m_a = (u16)(un_dmg * (u8)(radius - nd_d + 2)) / (u8)(radius + 2);
        unit_damage(i);
    }
}
