/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 *
 * The AI follows the PC's src/fighters.c, and that the AIM_* modes of
 * do_ai() in Triplane Classic, Copyright (C) 1996,1997,2009 Dodekaedron
 * Software Creations Oy, also licensed under the GNU GPL version 3 or later.
 */

/* fighters_host.c -- the reference of game/fighters.s */

#include "../game/aa64.h"
#include "../game/disk.h"
#include "../game/effects64.h"
#include "../game/fighters.h"
#include "../game/flight64.h"
#include "../game/game.h"
#include "../game/ground.h"
#include "../game/hud64.h"
#include "../game/hw.h"
#include "../game/math64.h"
#include "../game/mission64.h"
#include "../game/player64.h"
#include "../game/rules.h"
#include "../game/sound64.h"
#include "../game/strip.h"
#include "../game/units64.h"
#include "../game/view.h"
#include "../game/weapons64.h"
#include "hw_host.h"
#include "tables.h"

u8 fi_n, fi_st[N_FI], fi_type[N_FI], fi_flags[N_FI];
u8 fi_xf[N_FI], fi_xl[N_FI], fi_xh[N_FI], fi_yf[N_FI], fi_yl[N_FI], fi_yh[N_FI];
u8 fi_vxl[N_FI], fi_vxh[N_FI], fi_vyl[N_FI], fi_vyh[N_FI], fi_sl[N_FI], fi_sh[N_FI];
u8 fi_ang[N_FI], fi_want[N_FI], fi_thr[N_FI], fi_hp[N_FI], fi_ammo[N_FI], fi_burst[N_FI], fi_pause[N_FI];
u8 fi_t[N_FI], fi_tgt[N_FI], fi_unit[N_FI], fi_dist[N_FI], fi_near[N_FI], fi_pass[N_FI], fi_cone[N_FI];
u8 fi_slot[N_FI], fi_bombs[N_FI], fi_wait[N_FI], fi_flash[N_FI];
u8 fi_kills, rg_ammo;
u8 fx_slots;
static u8 scramble;             /* thoughts until the next one takes off */
static u8 escort;               /* the mission's, still to come */
static u8 rg_burst, rg_pause;

#define BURST 6
/* dist() reads up to 7 % too long, most of all where fighters sit behind a tail */
#define GUN(px) ((px) * 16 / 15)
#define X(i) ((s16)(fi_xl[i] | fi_xh[i] << 8))
#define Y(i) ((s16)(fi_yl[i] | fi_yh[i] << 8))
#define VX(i) ((s16)(fi_vxl[i] | fi_vxh[i] << 8))
#define VY(i) ((s16)(fi_vyl[i] | fi_vyh[i] << 8))
#define SPEED(i) ((u16)(fi_sl[i] | fi_sh[i] << 8))
#define FT(i, k) M8(M16(MF_FTYPE_AT) + fi_type[i] * FT_SIZE + (k))
#define FT16(i, k) M16(M16(MF_FTYPE_AT) + fi_type[i] * FT_SIZE + (k))
#define TEXT(i, k) ((const char *)&M8(FT16(i, k)))

static void set16(u8 *l, u8 *h, int v) {
    *l = (u8)v;
    *h = (u8)(v >> 8);
}

/* ---- directions and distances, shared with aa.s */
static s16 dx, dy;

static u16 dist(void) {
    u16 a = dx < 0 ? -dx : dx, b = dy < 0 ? -dy : dy, c;
    if (a < b) {
        c = a;
        a = b;
        b = c;
    }
    return a + (b >> 2) + (b >> 3);
}

static u8 dist8(void) {
    u16 d = dist();
    return d > 255 ? 255 : (u8)d;
}

/* the angle of dx, dy */
static u8 direction(void) {
    u16 a = dx < 0 ? -dx : dx, b = dy < 0 ? -dy : dy;
    u8 q;
    if (!(a | b))
        return 224;                     /* as good as any other, and what the 6502 gets */
    if (a >= b) {
        m_a = b;
        m_b = a;
        q = atan32[(u8)(div_frac() >> 3)];
    } else {
        m_a = a;
        m_b = b;
        q = 64 - atan32[(u8)(div_frac() >> 3)];
    }
    if (dx < 0)
        q = 128 - q;
    return dy > 0 ? (u8)-q : q;
}

/* how far a speed takes it in t ticks */
static s16 ahead(s16 v, u8 t) {
    m_b = t;
    if (v < 0) {
        m_a = -v;
        return -(s16)mul16_8();
    }
    m_a = v;
    return (s16)mul16_8();
}

static u8 off(u8 a, u8 b) {             /* between two angles */
    s8 d = (s8)(a - b);
    return d < 0 ? (u8)-d : (u8)d;
}

static int rightward(u8 a) {
    return (u8)(a + 64) < 128;
}

/* climbing or diving, the way it flies */
static u8 heading(int i, s8 climb) {
    return rightward(fi_ang[i]) ? (u8)climb : (u8)(128 - climb);
}

/* ---- setting up */
void fighters_start(void) {
    int i;
    for (i = 0; i < N_FI; i++)
        fi_st[i] = FS_FREE;
    fi_n = fi_kills = 0;
    scramble = 31;
    escort = M8(MF_ESCORT);
    rg_burst = 8;
    rg_pause = 0;
}

/* a new one; NONE if there is no place */
static u8 fresh(u8 type) {
    u8 i;
    for (i = 0; i < N_FI; i++)
        if (fi_st[i] == FS_FREE) {
            fi_n++;
            fi_type[i] = type;
            fi_flags[i] = FT(i, FT_GERMAN) ? FF_GERMAN : 0;
            fi_hp[i] = FT(i, FT_HP);
            fi_ammo[i] = FT(i, FT_SHOTS);
            fi_bombs[i] = FT(i, FT_BOMBS);
            fi_burst[i] = BURST;
            fi_thr[i] = 255;
            fi_tgt[i] = fi_unit[i] = NONE;
            fi_dist[i] = fi_xf[i] = fi_yf[i] = fi_near[i] = 0;
            fi_vxl[i] = fi_vxh[i] = fi_vyl[i] = fi_vyh[i] = 0;
            fi_t[i] = fi_pass[i] = fi_cone[i] = fi_pause[i] = fi_wait[i] = fi_flash[i] = 0;
            return i;
        }
    return NONE;
}

static s16 inside(s16 x) {
    if (x < 140)
        return 140;
    return x > (s16)(world_w - 140) ? (s16)(world_w - 140) : x;
}

/* in the air at x, y, level, at 2600 */
static u8 in_air(u8 type, s16 x, s16 y, u8 left) {
    u8 i = fresh(type);
    if (i != NONE) {
        x = inside(x);
        set16(&fi_xl[i], &fi_xh[i], x);
        set16(&fi_yl[i], &fi_yh[i], y);
        fi_ang[i] = fi_want[i] = left ? 128 : 0;
        set16(&fi_sl[i], &fi_sh[i], 2600);
        fi_st[i] = FT(i, FT_TACTIC) == 2 ? FS_STRIKE : FS_CHASE;
    }
    return i;
}

u8 fighters_wave(u16 what) {
    u8 type = what & 3, n = what >> 2 & 7, from_left = what >> 5 & 1, k;
    s16 x, d = 420;
    if (!opt_aa)
        return 1;
    if (fi_n + n > N_FI)
        return 0;
    for (k = 0; k < n; k++) {
        x = inside(from_left ? fl_x - d : fl_x + d);
        in_air(type, x, ground_y(x) - (s16)(what >> 8) * 2 - k * 12, !from_left);
        d += 50;
    }
    return 1;
}

static int player_left(void) {
    return !rightward((u8)(fl_ang >> 8));
}

/* the escort comes up from behind and takes its places */
static void escort_join(void) {
    u8 n = escort >> 2, k, i = NONE, left = (u8)player_left();
    s16 d = 420, y = fl_y - 50;
    if (fi_n + n > N_FI)
        return;
    for (k = 0; k < n; k++) {
        i = in_air(escort & 3, left ? fl_x + d : fl_x - d, y < 60 ? 60 : y, left);
        fi_st[i] = FS_ESCORT;
        fi_slot[i] = k;
        set16(&fi_sl[i], &fi_sh[i], 3200);
        if (left)
            fi_flags[i] |= FF_LEFT;
        d += 40;
        y -= 14;
    }
    escort = 0;
    hud_message("ESCORT IS JOINING");
}

/* can it take off from there? */
static int runway(s16 x, int left) {
    u8 y0, k, y;
    x &= ~7;
    y0 = (u8)ground_y(x);
    for (k = 0; k < 28; k++) {
        if (x < 8 || (u16)x >= world_w - 8)
            return 0;
        y = (u8)ground_y(x) - y0 + 2;
        if (y > 4 || ground_type(x) == SURF_WATER)
            return 0;
        x += left ? -8 : 8;
    }
    return 1;
}

/* after the alarm the parked fighters take off, one at a time */
static void scramble_tick(void) {
    u16 at;
    u8 u, i, k;
    s16 x;
    if (!ms_alarm)
        return;
    if (--scramble)
        return;
    scramble = 50;
    if (fi_n == N_FI)
        return;
    for (at = M16(MF_BARE); (u = M8(at)) != NONE; at += 1 + un_cols[u]) {
        if (!(un_flags[u] & UF_ALIVE))
            continue;
        g_busy = 1;
        x = UN_X(u) + (un_w[u] >> 1);
        if (!runway(x, un_flags[u] & UF_LEFT))
            continue;                   /* it stays where it is */
        i = fresh(M8(MF_FPARKED));
        set16(&fi_xl[i], &fi_xh[i], x);
        set16(&fi_yl[i], &fi_yh[i], ground_y(x) - GEAR_H);
        fi_ang[i] = fi_want[i] = un_flags[u] & UF_LEFT ? 128 : 0;
        fi_sl[i] = fi_sh[i] = 0;
        fi_flags[i] = FF_GROUND;
        fi_st[i] = FS_TAKEOFF;
        fi_unit[i] = u;
        un_flags[u] &= (u8)~UF_ALIVE;   /* it is no unit any more, but not lost */
        for (k = 0; k < un_cols[u]; k++)
            M8(M16(MF_MAP) + (un_cl[u] | un_ch[u] << 8) + k) = M8(at + 1 + k);
        hud_message("FIGHTER TAKING OFF");
        return;
    }
}

/* ---- damage */
static void at_fighter(int i) {
    g_x = X(i);
    g_y = Y(i);
}

static void gone(int i) {
    fi_st[i] = FS_FREE;
    fi_near[i] = 0;
    fi_n--;
}

/* by the player or his gunner, or by others */
static void damage(int i, u8 amount, int player) {
    at_fighter(i);
    fx_dust();
    fi_flash[i] = 2;
    if (fi_hp[i] > amount) {
        fi_hp[i] -= amount;
        return;
    }
    fi_hp[i] = fi_near[i] = 0;
    fi_st[i] = FS_FALLING;
    fi_t[i] = 0;
    fi_thr[i] = 0;
    fi_flags[i] &= (u8)~FF_GROUND;
    if (player && !(fi_flags[i] & FF_GERMAN)) {
        pl_score += FT(i, FT_POINTS);
        ++fi_kills;
        hud_message(TEXT(i, FT_DOWN));
    } else {
        hud_message(TEXT(i, FT_LOST));
    }
    if (fi_unit[i] != NONE) {
        rules_lost(fi_unit[i]);         /* a target of the mission */
        fi_unit[i] = NONE;
    }
    fx_boom(0);
    sfx_at(SFX_EXPLO_SMALL);
}

static void crash(int i) {
    if (fi_st[i] != FS_FALLING)         /* into the ground: that counts, too */
        damage(i, 255, 1);
    at_fighter(i);
    fx_boom(0);
    fx_fire(60);
    sfx_at(SFX_CRASH);
    gone(i);
}

void fighters_hits(void) {
    int i, k;
    for (i = N_FI - 1; i >= 0; i--) {
        if (!fi_near[i])
            continue;
        for (k = 13; k >= 0; k--) {
            if (pr_type[k] != PR_BULLET)
                continue;
            if ((u16)(PR_X(k) - X(i) + 11) < 22 && (u16)(PR_Y(k) - Y(i) + 4) < 8) {
                pr_type[k] = 0;
                damage(i, pr_kind[k], 1);
                if (fi_st[i] == FS_FALLING)
                    break;
            }
        }
    }
}

/* ---- flying */
static void physics(int i) {
    u16 v = SPEED(i), stall = FT16(i, FT_VSTALL);
    u8 s = v >> 7, step = 0, d, rate, full, want = fi_want[i];
    s16 a, y;

    if (fi_flags[i] & FF_GROUND) {
        a = (s8)FT(i, FT_FULL + s) * 2 - 4;
        v += a;
        if (v >= stall + 140) {
            fi_flags[i] ^= FF_GROUND;
            fi_ang[i] = heading(i, 5);
        }
    } else {
        rate = FT(i, FT_RATE + s);
        if (v < stall || Y(i) < 12)
            fi_flags[i] |= FF_STALL;
        else if ((v >> 8) > (stall >> 8) + 1)
            fi_flags[i] &= (u8)~FF_STALL;
        if (fi_flags[i] & FF_STALL) {
            want = heading(i, -25);
            rate = 5;
        }
        d = off(want, fi_ang[i]);
        if (d > (u8)(rate >> 2)) {
            step = d < rate ? d : rate;
            if ((s8)(want - fi_ang[i]) < 0)
                fi_ang[i] -= step;
            else
                fi_ang[i] += step;
        }
        full = fi_thr[i];
        a = (s8)FT(i, FT_FULL + s);
        if (full != 255) {
            y = (s8)FT(i, FT_DRAG + s);
            m_a = a - y;
            m_b = full;
            a = y + mul16_8();
        }
        a += a;
        m_a = 144;
        m_ang = fi_ang[i] << 8;
        a -= m_sin();
        v += a;
        v -= (u8)((v >> 8) * step) >> 1;        /* turning costs speed */
        if ((s16)v < 256)
            v = 256;
        if (v > FT_SPEEDS * 128 - 1)
            v = FT_SPEEDS * 128 - 1;
    }
    set16(&fi_sl[i], &fi_sh[i], v);
    m_a = v;                            /* px per tick: / 4 * 6/5 */
    m_b = 77;
    m_a = mul16_8();
    m_ang = fi_ang[i] << 8;
    a = m_cos();
    y = -m_sin();
    if (fi_flags[i] & FF_GROUND)
        y = 0;
    set16(&fi_vxl[i], &fi_vxh[i], a);
    set16(&fi_vyl[i], &fi_vyh[i], y);

    if ((X(i) < 40 && a < 0) || (X(i) > (s16)(world_w - 40) && a > 0))
        fi_ang[i] = fi_want[i] = 128 - fi_ang[i];
    y = Y(i);
    if (y < 0) {
        fi_yl[i] = fi_yh[i] = 0;
    } else if (y >= (s16)(band_y - 4) && !(fi_flags[i] & FF_GROUND)) {
        if (y + 3 >= ground_y(X(i)))
            crash(i);
    }
}

/* ---- fighting */
/* a round along its nose, or at angle a. harmless: only to be seen */
static void shot(int i, u8 a, u8 amount) {
    u8 k;
    a += opt_flags & OPT_EASY ? rng_to(7) - 3 : rng_to(5) - 2;
    m_a = 12 * 256;
    m_ang = a << 8;
    pn_vx = VX(i) + m_cos();
    pn_vy = VY(i) - m_sin();
    pn_x = X(i);
    pn_y = Y(i);
    pn_kind = amount;
    k = proj_new(PR_ENEMY);
    if (k != NONE)
        pr_life[k] = 17;
    g_x = pn_x;
    sfx_at(SFX_MG);
}

static int may_fire(int i) {
    return !fi_pause[i] && fi_ammo[i];
}

static void fired(int i) {
    fi_ammo[i]--;
    fi_pass[i]++;
    if (!--fi_burst[i]) {
        fi_burst[i] = BURST;
        fi_pause[i] = 4;
    }
}

/* from the player to fighter i: angle above the Stuka's tail line, toward
 * its top; dx, dy is the way from the fighter to the player */
static s8 bearing(void) {
    s8 rel = (s8)(direction() - (u8)(fl_ang >> 8));     /* both turned by half a circle */
    return fl_ud ? rel : -rel;
}

static int gunner_ready(void) {
    return !pl_dead && pl_gunner && rg_ammo && !fl_ground;
}

static void state(int i, u8 st) {
    fi_st[i] = st;
    fi_t[i] = 0;
}

/* away from its target, then round again: diving fighters climb, turning
 * ones dive away below the tail */
static void extend(int i) {
    u8 boom = FT(i, FT_TACTIC) == 1;
    if ((fi_flags[i] & FF_CLIMB) && fi_t[i] < 5)
        fi_want[i] = heading(i, 25);    /* over the top of it */
    else if (boom)
        fi_want[i] = heading(i, fi_t[i] < 7 ? -18 : 21);
    else
        fi_want[i] = heading(i, -11);
    if (fi_t[i] > (fi_flags[i] & FF_GERMAN ? 3 : boom ? 19 : 8)) {
        fi_dist[i] = 0;
        state(i, FS_CHASE);
    }
}

/* dx, dy: from it to the target, which moves with vx, vy */
static void chase(int i, s16 vx, s16 vy, int player) {
    /* fi_dist 0: not known, so it does not close in */
    u8 d = dist8(), closing = fi_dist[i] > d ? fi_dist[i] - d : 0, t, above = dy > 0, german = fi_flags[i] & FF_GERMAN;
    s8 rel = -128;
    u8 commit = !player || fi_flags[i] & FF_COMMIT;
    fi_dist[i] = d;
    if (player && d < 255 && gunner_ready())
        rel = bearing();
    if (!commit && (rel == -128 || rel < -18))
        commit = 1;
    if (commit) {
        fi_flags[i] |= FF_COMMIT;
        t = (u8)((d + (d >> 2)) >> 4);              /* rounds fly 12 px per tick */
        dx += ahead(vx - (VX(i) >> 2), t);
        dy += ahead(vy - (VY(i) >> 2), t);
    } else {                            /* get below and behind the tail first */
        m_a = 25;
        m_ang = fl_ang;
        dx -= m_cos();
        dy += m_sin() + 75;
    }
    fi_want[i] = direction();
    if (d < (german ? GUN(180) : GUN(150)) && off(fi_want[i], fi_ang[i]) < 6 && may_fire(i)) {
        shot(i, fi_ang[i], player ? FT(i, FT_DAMAGE) : 0);
        if (!player && rng_to(d) < 40)
            damage(fi_tgt[i], FT(i, FT_DAMAGE), 0);
        fired(i);
    }
    /* too long before the rear gun? */
    if (rel >= -7 && rel <= 53 && d < 170)
        fi_cone[i]++;
    else
        fi_cone[i] = 0;
    /* it breaks off as on the PC: 26 px and 10 of its ticks before the target */
    if (d < (u8)(26 + (closing > 40 ? 80 : closing * 2)) ||
        (!german && (fi_pass[i] >= 2 * BURST || fi_cone[i] > 9 ||
                     (FT(i, FT_TACTIC) == 1 && fi_t[i] > 31 && d < 60)))) {
        fi_pass[i] = fi_cone[i] = 0;
        fi_flags[i] &= (u8)~(FF_COMMIT | FF_CLIMB);
        if (above)
            fi_flags[i] |= FF_CLIMB;
        state(i, FS_EXTEND);
        extend(i);                      /* at once: they close fast */
    }
}

static int fights(int k) {              /* a living fighter in the air */
    return fi_st[k] != FS_FREE && fi_st[k] != FS_FALLING && !(fi_flags[k] & FF_GROUND);
}

static void to_fighter(int i, int k) {
    dx = X(k) - X(i);
    dy = Y(k) - Y(i);
}

static void to_player(int i) {
    dx = fl_x - X(i);
    dy = fl_y - Y(i);
}

/* a Soviet pilot turns on an escort that is after him, or close */
static void soviet_pick(int i) {
    u8 best = NONE, best_d = 255, d;
    int k;
    if (!pl_dead)
        best_d = fi_near[i] ? 140 : 255;
    for (k = N_FI - 1; k >= 0; k--) {
        if (!(fi_flags[k] & FF_GERMAN) || !fights(k))
            continue;
        to_fighter(i, k);
        d = dist8();
        if (d < (fi_tgt[k] == i && fi_st[k] == FS_CHASE ? 255 : 110) && d < best_d) {
            best = (u8)k;
            best_d = d;
        }
    }
    if (best != fi_tgt[i]) {
        fi_tgt[i] = best;
        fi_dist[i] = 0;
        fi_flags[i] &= (u8)~FF_COMMIT;
    }
}

/* the nearest Soviet fighter close to the player, rather one that nobody
 * is after; NONE: there is none */
static u8 escort_pick(int i) {
    u8 best = NONE, near_him;
    u16 best_d = 0xFFFF, d;
    int k, j;
    for (k = N_FI - 1; k >= 0; k--) {
        if ((fi_flags[k] & FF_GERMAN) || !fights(k) || fi_st[k] == FS_LEAVE)
            continue;
        dx = X(k) - fl_x;
        dy = Y(k) - fl_y;
        d = dist();
        if (d > 380)
            continue;
        near_him = d < 220;
        to_fighter(i, k);
        d = dist() + 128;
        if (near_him)
            d -= 120;
        for (j = 0; j < N_FI; j++)
            if (j != i && (fi_flags[j] & FF_GERMAN) && fi_st[j] == FS_CHASE && fi_tgt[j] == k)
                d += 150;
        if (d < best_d) {
            best = (u8)k;
            best_d = d;
        }
    }
    return best;
}

/* circles over x, turning r px aside from it */
static void circle(int i, s16 x, s16 r) {
    x = inside(x + (fi_flags[i] & FF_LEFT ? -r : r));
    dx = x - X(i);
    if ((u16)(dx + 40) < 80)
        fi_flags[i] ^= FF_LEFT;
    dy = ground_y(x) - 260 - Y(i);
    fi_want[i] = direction();
    fi_thr[i] = 200;
}

/* above and behind the player; while he is down, circling over him */
static void formation(int i) {
    s16 sx, sy, top, d;
    u8 left = (u8)player_left(), k = fi_slot[i];
    if (pl_dead || fl_ground) {
        circle(i, fl_x, 250);
        return;
    }
    sx = 45 + 30 * k;
    sx = inside(left ? fl_x + sx : fl_x - sx);
    sy = fl_y - 30 - 14 * k;
    top = ground_y(sx) - 160;
    if (sy > top)
        sy = top;
    if (sy < 40)
        sy = 40;
    dx = sx - X(i);
    dy = sy - Y(i);
    d = left ? -dx : dx;                /* how far it is behind its place */
    fi_thr[i] = 255;
    if (dist() <= 200 && SPEED(i) >= FT16(i, FT_VSTALL) + 300) {
        d = 128 + ((s16)(fl_speed + d * 6 - SPEED(i)) >> 2);
        fi_thr[i] = d < 24 ? 24 : d > 254 ? 254 : (u8)d;
    }
    dx += ahead(fl_vx, 10);
    dy += ahead(fl_vy, 10);
    fi_want[i] = direction();
}

/* ---- the Il-2 */
/* our nearest unit ahead, or any if none is ahead */
static u8 strike_pick(int i) {
    u8 k, best = NONE;
    int best_d = 0x7FFF, d, right = rightward(fi_ang[i]);
    for (k = 0; k < un_n; k++) {
        if ((un_flags[k] & (UF_ALIVE | UF_SOVIET)) != UF_ALIVE)
            continue;
        d = UN_X(k) - X(i);
        if (!right)
            d = -d;
        if (d < 60)
            d = 2000 - d;
        if (d < best_d) {
            best_d = d;
            best = k;
        }
    }
    return best;
}

/* where its bomb would land */
static s16 falls_to(int i, s16 ground) {
    s16 y = Y(i), v = VY(i);
    u8 t = 0;
    while (y < ground && t < 60) {
        y += (s16)(v << 2) >> 8;
        v += 88;
        t += 4;
    }
    if (t)
        t -= 2;                         /* it landed during the last 4 */
    return X(i) + ahead(VX(i), t);
}

static void strike(int i) {
    u8 u = fi_tgt[i], k, a;
    s16 tx, ty, d;
    if (u == NONE || !(un_flags[u] & UF_ALIVE) || !(fi_t[i] & 7))
        u = fi_tgt[i] = strike_pick(i);
    if (u == NONE || !(fi_bombs[i] | fi_ammo[i])) {
        state(i, FS_LEAVE);
        return;
    }
    tx = UN_X(u) + (un_w[u] >> 1);
    ty = UN_Y(u) + 4;
    dx = tx - X(i);
    dy = ty - Y(i);
    d = rightward(fi_ang[i]) ? dx : -dx;
    if (d > 50 && d < 220) {            /* the shallow dive: guns, then bombs */
        a = direction();
        if (off(a, heading(i, 0)) > 25)
            a = heading(i, -25);
        fi_want[i] = a;
        if (off(a, fi_ang[i]) < 5 && may_fire(i)) {
            shot(i, fi_ang[i], 1);
            fired(i);
            if (rng() < 71) {           /* its 23 mm shells: the PC's 1 in 6, for 0.6 times the rounds */
                pn_vx = VX(i);
                pn_vy = VY(i);
                pn_kind = 15;
                nd_r = 4;
                unit_hit(u);
            }
        }
        if (fi_bombs[i] && !fi_wait[i]) {
            d = falls_to(i, ty) - tx;
            if ((u16)(d + 14) < 28) {
                pn_x = X(i);
                pn_y = Y(i) + 4;
                pn_vx = VX(i);
                pn_vy = VY(i);
                pn_kind = 4;            /* FAB 100 */
                k = proj_new(PR_BOMB);
                if (k != NONE) {
                    fi_bombs[i]--;
                    fi_wait[i] = fi_bombs[i] & 1 ? 1 : 31;      /* two per pass */
                    at_fighter(i);
                    sfx_at(SFX_RELEASE);
                }
            }
        }
    } else if (d <= 50 && d > -250) {   /* past it: away, and round again */
        fi_want[i] = heading(i, 14);
    } else {
        dy = ground_y(tx) - 120 - Y(i);
        fi_want[i] = direction();
    }
}

/* its gunner looks back */
static void il2_gunner(int i) {
    u8 a;
    if (pl_dead || fl_ground || !fi_near[i])
        return;
    to_player(i);
    if (dist8() > 170)
        return;
    a = direction();
    if (off(a, fi_ang[i] + 128) < 40 && rng() < 164)
        shot(i, a, 2);
}

/* ---- thinking */
static void think(int i) {
    u8 st = fi_st[i], k;
    s16 alt, y, d;
    int german = fi_flags[i] & FF_GERMAN;

    if (fi_t[i] < 255)
        fi_t[i]++;
    if (fi_pause[i])
        fi_pause[i]--;
    if (fi_wait[i])
        fi_wait[i]--;
    if (fi_flash[i])
        fi_flash[i]--;
    to_player(i);
    fi_near[i] = !german && st != FS_FALLING && dist8() < 220;
    if (FT(i, FT_TACTIC) == 2 && st != FS_FALLING)
        il2_gunner(i);
    y = Y(i);

    switch (st) {
    case FS_TAKEOFF:
        if (!(fi_flags[i] & FF_GROUND)) {
            fi_want[i] = heading(i, 11);
            if (y < ground_y(X(i)) - 40)
                state(i, FS_CLIMB);
        }
        break;
    case FS_CLIMB:
        fi_want[i] = heading(i, 16);
        alt = ground_y(X(i)) - y;
        d = pl_dead ? 0 : flight_alt();
        if (FT(i, FT_TACTIC) == 1)
            d += 60;
        if (d < 120)
            d = 120;
        if (d > 600)
            d = 600;
        to_player(i);
        if (pl_dead || fi_t[i] > 75 || alt >= d || dist8() < 160)
            state(i, FS_CHASE);
        break;
    case FS_CHASE:
        k = fi_tgt[i];
        if (german) {
            if (!fi_ammo[i]) {
                state(i, FS_LEAVE);
                hud_message("ESCORT GOES HOME");
                break;
            }
            if (!(fi_t[i] & 7))
                k = fi_tgt[i] = escort_pick(i);
            if (k == NONE || !fights(k)) {
                state(i, FS_ESCORT);
                break;
            }
            fi_thr[i] = 255;
        } else {
            soviet_pick(i);
            k = fi_tgt[i];
            if ((k == NONE && pl_dead) || !fi_ammo[i]) {
                state(i, FS_LEAVE);
                break;
            }
        }
        if (k == NONE) {
            to_player(i);
            chase(i, fl_vx, fl_vy, 1);
        } else {
            to_fighter(i, k);
            chase(i, VX(k), VY(k), 0);
        }
        break;
    case FS_STRIKE:
        strike(i);
        break;
    case FS_ESCORT:
        k = fi_ammo[i] ? escort_pick(i) : NONE;
        if (k != NONE) {
            fi_tgt[i] = k;
            fi_dist[i] = 0;
            fi_pass[i] = 0;
            state(i, FS_CHASE);
        } else {
            formation(i);
        }
        break;
    case FS_EXTEND:
        extend(i);
        break;
    case FS_LEAVE:
        if (fi_unit[i] != NONE) {
            /* a target of the mission: it stays over its field */
            circle(i, UN_X(fi_unit[i]), 160);
            if (fi_ammo[i] && !pl_dead && !fl_ground && fi_t[i] > 12) {
                fi_thr[i] = 255;
                state(i, FS_CHASE);
            }
            break;
        }
        d = X(i);
        fi_want[i] = (u16)d < world_w >> 1 ? 128 - 7 : 7;
        if (d < 200 || d > (s16)(world_w - 200)) {
            gone(i);
            return;
        }
        break;
    default:                            /* falling */
        fi_want[i] = heading(i, -50);
        at_fighter(i);
        fx_puff(23);
        return;
    }

    /* the ground ahead? */
    if (!(fi_flags[i] & FF_GROUND) && fi_st[i] != FS_TAKEOFF) {
        y += ahead(VY(i), 20) + 30;
        if (y > (s16)band_y) {
            if (y > ground_y(inside(X(i) + ahead(VX(i), 20))))
                fi_want[i] = heading(i, 25);
        }
    }
}

/* ---- the Stuka's gunner */
static void gunner(void) {
    u8 best = NONE, best_d = 171, d, t, err;
    int i;
    s8 rel;
    if (rg_pause) {
        --rg_pause;
        return;
    }
    if (!gunner_ready())
        return;
    for (i = N_FI - 1; i >= 0; i--) {
        if (!fi_near[i] || (fi_flags[i] & FF_GROUND))
            continue;
        to_player(i);
        d = dist8();
        if (d >= best_d)
            continue;
        rel = bearing();
        if (rel < -7 || rel > 53)
            continue;
        best = (u8)i;
        best_d = d;
    }
    if (best == NONE)
        return;
    i = best;
    d = best_d;
    dx = X(i) - fl_x;                   /* seen from the Stuka: the rounds keep its speed */
    dy = Y(i) - fl_y;
    t = (u8)((d + (d >> 1)) >> 4) + 1;
    dx += ahead(VX(i) - fl_vx, t);
    dy += ahead(VY(i) - fl_vy, t);
    err = 6 + (d >> 4);
    if (pl_gunner < 50)                 /* wounded */
        err <<= 1;
    dx += rng_to((u8)(err << 1)) - err;
    dy += rng_to((u8)(err << 1)) - err;
    m_ang = direction() << 8;
    m_a = 11 * 256;
    pn_vx = fl_vx + m_cos();
    pn_vy = fl_vy - m_sin();
    pn_x = fl_x;
    pn_y = fl_y - 2;
    pn_kind = fd.rear;
    t = proj_new(PR_BULLET);
    if (t == NONE)
        return;
    pr_life[t] = 18;
    pr_pen[t] = 1;
    g_x = fl_x;
    sfx_at(SFX_MG);
    if (!--rg_burst) {
        rg_burst = 8;
        rg_pause = 3;
        --rg_ammo;
    }
}

static void add(u8 *f, u8 *l, u8 *h, int v) {
    s32 p = (s16)(*l | *h << 8) * 256 + *f + v;
    *f = (u8)p;
    *l = (u8)(p >> 8);
    *h = (u8)(p >> 16);
}

void fighters_tick(void) {
    int i;
    u8 t = (u8)g_tick, k;
    if (!opt_aa)
        return;
    if ((t & 3) == 3) {
        scramble_tick();
        if (escort && !pl_dead && !fl_ground && flight_alt() > 60)
            escort_join();
    }
    if (!fi_n)
        return;
    for (i = 0; i < N_FI; i++) {
        if (fi_st[i] == FS_FREE)
            continue;
        add(&fi_xf[i], &fi_xl[i], &fi_xh[i], VX(i));
        add(&fi_yf[i], &fi_yl[i], &fi_yh[i], VY(i));
        k = (t + i) & 3;
        if (k & 1)
            physics(i);
        else if (!k)
            think(i);
        if (fi_near[i] && !pl_dead && (u16)(fl_x - X(i) + 8) < 16 && (u16)(fl_y - Y(i) + 6) < 12) {
            player_hit(30);             /* a collision */
            damage(i, 255, 1);
        }
    }
    if ((t & 3) == 2)
        gunner();
}

/* ---- drawing: one sprite each, from the last one down */
void fighters_draw(void) {
    int i, slot = 6;
    s16 x, y;
    u8 h;
    fx_slots = 6;
    pend[P_SPR_MSB] &= 3;
    pend[P_SPR_BIG] = 0;
    pend[P_SPR_EN] &= 3;
    pend[P_SPR_MC] = 0xFC;
    if (!fi_n || view_dark == 4)
        return;
    for (i = 0; i < N_FI; i++) {
        if (fi_st[i] == FS_FREE)
            continue;
        x = X(i) - view_x + VIEW_SPR_X - 12;
        y = Y(i) - view_y - 10;
        if (x < 0 || x >= 344 || y <= -21 || y > VIEW_H - 21)
            continue;
        if (y > VIEW_H - 23)            /* never into the HUD */
            y = VIEW_H - 23;
        --slot;
        pend[P_SPR_XY + 4 + slot * 2] = (u8)x;
        pend[P_SPR_XY + 5 + slot * 2] = (u8)(y + VIEW_SPR_Y);
        if (x >> 8)
            pend[P_SPR_MSB] |= 4 << slot;
        pend[P_SPR_EN] |= 4 << slot;
        pend[P_SPR_MC] ^= 4 << slot;
        pend[P_SPR_COL + slot] = fi_flash[i] ? 1 : fi_flags[i] & FF_GERMAN ? 12 : 5;
        h = fi_ang[i];
        if (M8(MF_FSET) & 0x80)
            h = 128 + fi_type[i] * 16 + ((u8)(h + 8) >> 4);
        else
            h = 128 + fi_type[i] * 32 + ((u8)(h + 4) >> 3);
        spr_fx[slot] = h;
    }
    fx_slots = (u8)slot;
}
