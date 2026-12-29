/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* aa_host.c -- the reference of game/aa.s and of aa_start() in
 * game/setup.s */

#include "../game/aa64.h"
#include "../game/effects64.h"
#include "../game/flight64.h"
#include "../game/game.h"
#include "../game/ground.h"
#include "../game/math64.h"
#include "../game/men64.h"
#include "../game/overlay.h"
#include "../game/player64.h"
#include "../game/sound64.h"
#include "../game/units64.h"
#include "../game/vehicles.h"
#include "../game/view.h"
#include "../game/weapons64.h"

u8 opt_aa, gn_n;
u8 gn_unit[N_AA], gn_first[N_AA], gn_aim[N_AA], gn_cool[N_AA], gn_burst[N_AA];
s16 gn_x[N_AA], gn_y[N_AA];
u8 gn_kind[N_AA], gn_crew[N_AA], gn_time[N_AA];

static s16 from_x, from_y;      /* the muzzle */
static s16 dx, dy;              /* from there to the target */
static u8 slow, ticks;          /* 1024 / the round's speed; its time of flight */

static u16 dist(void) {
    u16 a = dx < 0 ? -dx : dx, b = dy < 0 ? -dy : dy, c;
    if (a < b) {
        c = a;
        a = b;
        b = c;
    }
    return a + (b >> 2) + (b >> 3);
}

static u8 flight_time(void) {
    m_a = dist();
    m_b = slow;
    m_a = mul16_8() >> 2;
    return m_a > 255 ? 255 : m_a ? (u8)m_a : 1;
}

/* how far a speed takes it in that time */
static s16 ahead(s16 v) {
    m_b = ticks;
    if (v < 0) {
        m_a = -v;
        return -(s16)mul16_8();
    }
    m_a = v;
    return (s16)mul16_8();
}

/* dx, dy: where the aircraft will be after `ticks` */
static void lead(void) {
    dx += ahead(fl_vx);
    dy += ahead(fl_vy);
}

static s16 speed(s16 d) {
    u16 v = d < 0 ? -d : d;
    v = (v << 5) / ticks << 3;
    return d < 0 ? -(s16)v : (s16)v;
}

/* a round that passes dx, dy after `ticks`; life: when it ends */
static u8 shoot(u8 type, u8 damage, u8 life) {
    u8 i;
    pn_x = from_x;
    pn_y = from_y;
    pn_vx = speed(dx);
    pn_vy = speed(dy);
    pn_kind = damage;
    i = proj_new(type);
    if (i != NONE)
        pr_life[i] = life;
    return i;
}

void rifle_fire(void) {
    u8 err;
    if (!opt_aa || fl_ground)
        return;
    from_x = g_x;
    from_y = g_y;
    dx = fl_x - from_x;
    dy = fl_y - from_y;
    slow = 122;
    err = 10 + (u8)(fl_speed >> 8) + (u8)(dist() >> 3);
    ticks = flight_time();              /* badly */
    lead();
    dx += rng_to((u8)(err << 1)) - err;
    dy += rng_to((u8)(err << 1)) - err;
    shoot(PR_ENEMY, 1, ticks + 5);
    sfx_at(SFX_RIFLE);
}

/* the direction of dx, dy, which is upward */
static u8 angle(void) {
    u16 a = dx < 0 ? -dx : dx, b = -dy;
    u8 q;
    if (a >= b) {
        m_a = b;
        m_b = a;
        q = atan32[(u8)(div_frac() >> 3)];
    } else {
        m_a = a;
        m_b = b;
        q = 64 - atan32[(u8)(div_frac() >> 3)];
    }
    return dx < 0 ? 128 - q : q;
}

static void gun_tick(u8 g) {
    u8 k = gn_kind[g], crew, want, off, i;
    u16 far, err;

    if (gn_cool[g])
        --gn_cool[g];
    if (!(un_flags[gn_unit[g]] & UF_ALIVE))
        return;
    from_x = gn_x[g];
    from_y = gn_y[g];
    dx = fl_x - from_x;
    dy = fl_y - from_y;
    if (dy > -6)
        return;
    far = dist();
    if (far > aa_range[k])
        return;
    crew = men_ready(g);
    if (!crew)
        return;                         /* nobody at the gun */
    slow = aa_slow[k];
    ticks = gn_time[g];                 /* it changes little from tick to tick */
    lead();
    gn_time[g] = ticks = flight_time();
    if (!k)                             /* bullets drop */
        dy -= (u16)(ticks * ticks) / 47;
    if (dy >= 0)
        return;
    err = (dx < 0 ? -dx : dx) >> 3;     /* not below 7 degrees */
    if (-dy < (s16)err)
        dy = -(s16)err;

    /* turn the barrel */
    want = angle();
    off = want - gn_aim[g];
    i = aa_traverse[k];
    if (off & 0x80) {
        off = -off;
        gn_aim[g] -= off < i ? off : i;
    } else {
        gn_aim[g] += off < i ? off : i;
    }
    if (gn_cool[g] || off > (u8)(i + 3))
        return;

    err = aa_spread[k] + (u8)(far / 40) + (u8)(fl_speed / 400);
    if (pl_dive > 30)                   /* a small target, fast changing */
        err += (u16)((u8)(pl_dive - 30) * aa_spread[k]) / 12;
    if (crew < gn_crew[g])
        err += err >> 1;
    if (opt_flags & OPT_EASY)
        err += err >> 1;
    off = rng_to(err > 255 ? 255 : (u8)err);
    if (rng() & 1) {
        if (dx > -dy || dx < dy)
            dy += off;
        else
            dx += off;
    } else if (dx > -dy || dx < dy) {
        dy -= off;
    } else {
        dx -= off;
    }

    i = gn_aim[g] >> 3;                 /* from the end of the barrel */
    from_x += barrel_x[i];
    from_y += barrel_y[i];
    if (k) {
        i = (u8)(far >> 7) + 1;
        off = k == 1 ? ticks + 3 + rng_to(6) : ticks - i + rng_to((u8)(i + i + 1));
        i = shoot(PR_SHELL, aa_damage[k], off);
        if (i != NONE)
            pr_pen[i] = aa_radius[k];
        g_x = from_x;
        sfx_at(SFX_AA_GUN);
    } else {
        shoot(PR_ENEMY, aa_damage[0], 19);
        g_x = from_x;
        sfx_at(SFX_AA_MG);
    }

    gn_cool[g] = aa_rate[k];
    if (!--gn_burst[g]) {
        gn_burst[g] = aa_burst[k];
        gn_cool[g] += aa_reload[k];
    }
    if (crew < gn_crew[g])
        gn_cool[g] += (aa_rate[k] >> 1) + 1;
}

void aa_tick(void) {
    u8 g;
    if (pl_dead || fl_ground || !opt_aa)
        return;
    for (g = (u8)g_tick & 3; g < gn_n; g += 4)
        gun_tick(g);
}

void aa_draw(void) {
    u8 g, i, n;
    s16 x;
    if ((view_y & ~7) + 168 <= 768)     /* they all stand below that */
        return;
    ov_role = OV_DARK;
    for (g = 0; g < gn_n; ++g) {
        x = gn_x[g] - view_x;
        if (x < 0 || x >= VIEW_W || !(un_flags[gn_unit[g]] & UF_ALIVE))
            continue;
        i = gn_aim[g] >> 3;
        g_x = gn_x[g];
        g_y = gn_y[g];
        for (n = aa_barrel[gn_kind[g]]; n; --n) {
            g_x += barrel_x[i] >> 2;
            g_y += barrel_y[i] >> 2;
            ov_dot();
        }
    }
}

/* the C64's aircraft is small: 24 x 10 px along its own axes */
u8 __fastcall__ plane_hit(u8 i) {
    s8 x = pr_xl[i] - (u8)fl_x, y = pr_yl[i] - (u8)fl_y;
    u8 h = flight_heading();
    s8 fx = contact_x[CP_NOSE + h], fy = contact_y[CP_NOSE + h];
    s16 v = x * fx + y * fy;
    if (v > 120 || v < -120)
        return 0;
    v = x * fy - y * fx;
    return v <= 50 && v >= -50;
}

static void flak_burst(s16 x, s16 y, u8 radius, u8 damage, u8 contact) {
    u8 d = 0, reach = radius + 10, n;     /* the PC: 8 */
    g_x = x;
    g_y = y;
    if (radius >= 16) {
        fx_boom(0);
        fx_puff(31);
        sfx_at(SFX_FLAK);
        g_x = x - 8;
        fx_puff(23);
    } else {
        fx_puff(23);
    }
    if (pl_dead)
        return;
    if (!contact) {
        nd_x = x - fl_x;
        nd_y = y - fl_y;
        d = near_dist();
        if (d >= reach)
            return;
    }
    /* fragments: more and harder hits the closer the burst */
    d = reach - d;
    n = 1 + (u8)(d + d + d) / reach;
    damage = (u16)(damage * d) / reach / n;
    do
        player_hit(damage ? damage : 1);
    while (--n);
    fx_light = 3;                       /* red */
    fx_shake(3);
    sfx(SFX_HIT);
}

void __fastcall__ enemy_shot(u8 k) {
    u8 i = hit_i[k], what = hit_what[k];
    if (pr_type[i] == PR_SHELL && what >= PR_FUSE) {
        flak_burst(PR_X(i), PR_Y(i), pr_pen[i], pr_kind[i], what == PR_PLANE);
        return;
    }
    g_x = PR_X(i);
    g_y = PR_Y(i);
    fx_dust();
    if (what == PR_PLANE && pr_kind[i]) {       /* 0: a fighter's tracer for another one */
        sfx(SFX_HIT);
        player_hit(pr_kind[i]);
    }
}

/* finds the guns and their crews */
void aa_start(void) {
    u8 u, k, i;
    gn_n = 0;
    opt_aa = 1;
    for (u = ve_n; u < un_n; ++u) {
        k = un_type[u] - GUN_FIRST;
        if (k > 2)
            continue;
        gn_unit[gn_n] = u;
        gn_kind[gn_n] = k;
        gn_x[gn_n] = UN_X(u) + (un_w[u] >> 1);
        gn_y[gn_n] = UN_Y(u) + un_h[u] - 1 - aa_mount[k];
        gn_aim[gn_n] = (un_flags[u] & UF_LEFT) ? 112 : 16;
        gn_cool[gn_n] = 0;
        gn_burst[gn_n] = aa_burst[k];
        gn_time[gn_n] = 8;
        for (i = 0; i < so_n && so_gun[i] != gn_n; ++i)
            ;
        gn_first[gn_n] = i;
        for (k = 0; i < so_n && so_gun[i] == gn_n; ++i)
            ++k;
        gn_crew[gn_n] = k;
        ++gn_n;
    }
}
