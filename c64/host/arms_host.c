/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* arms_host.c -- reference of game/player.s (arms64.h) */

#include "arms64.h"
#include "camera.h"
#include "effects64.h"
#include "flight64.h"
#include "game.h"
#include "ground.h"
#include "hud64.h"
#include "hw.h"
#include "math64.h"
#include "player64.h"
#include "sound64.h"
#include "weapons64.h"

#define CRUTCH_TICKS 3          /* 1.2 px per tick, at 60 % of the PC's size */

u16 ar_rounds[2];
u8 ar_centre, ar_wings, ar_shown;
static u8 gun[2], side[2];
static s8 cool[2];
static u8 tap_age, no_guns, held_space, last_bomb;
static u8 lighter;              /* something was released: weigh in the next tick */

static void weigh(void) {
    u16 m = 0;
    lighter = 0;
    if (ar_centre != NONE)
        m = bomb_mass[ar_centre];
    if (ar_wings)
        m += bomb_mass[fd.wing] * ar_wings;
    m += gun[0] == GUN_BK37 ? 30 : ar_rounds[0] / 100;  /* its pods are heavy */
    m += ar_rounds[1] / 100;
    fl_extra = m;
    flight_load();
}

void arms_rearm(void) {
    gun[0] = fd.gun;
    gun[1] = fd.gun2;
    ar_rounds[0] = fd.rounds;
    ar_rounds[1] = fd.rounds2;
    ar_centre = fd.centre;
    ar_wings = fd.wing_n;
    cool[0] = cool[1] = 0;
    side[0] = side[1] = 0;
    tap_age = 255;
    no_guns = 1;                /* until the trigger is pressed anew */
    held_space = 1;
    ar_shown = 0;
    weigh();
}

u8 arms_low(void) {
    return ar_rounds[0] < fd.rounds || ar_rounds[1] < fd.rounds2 || ar_centre != fd.centre ||
           ar_wings < fd.wing_n;
}

/* pn_x, pn_y = a contact point of the aircraft */
static void at_point(u8 point) {
    u8 h = flight_heading();
    if (fl_ud)
        h = (u8)(32 - h) & 31;
    pn_x = fl_x + contact_x[point + h];
    pn_y = contact_y[point + h];
    if (fl_ud)
        pn_y = -pn_y;
    pn_y += fl_y;
}

static void fire(u8 k) {
    u8 g = gun[k], i;
    if (cool[k] > 0 || !ar_rounds[k])
        return;
    cool[k] += gun_cool[g];
    at_point(CP_NOSE);
    pn_y += side[k];
    side[k] ^= 1;
    m_ang = fl_ang;
    m_a = gun_speed[g];
    pn_vx = fl_vx + m_cos();
    pn_vy = fl_vy - m_sin();
    pn_kind = gun_damage[g];
    i = proj_new(PR_BULLET);
    if (i != NONE) {
        pr_pen[i] = gun_pen[g];
        pr_life[i] = gun_life[g];
    }
    ar_rounds[k] = ar_rounds[k] > gun_use[g] ? ar_rounds[k] - gun_use[g] : 0;
    ar_shown &= 1;
    if (g == GUN_BK37) {
        /* the recoil: 18 km/h and a kick on the nose */
        fl_spd8 = fl_spd8 > 880 ? fl_spd8 - 880 : 0;
        fl_ang += fl_ud ? 182 : -182;
        fx_shake(2);
        sfx(SFX_CANNON);
    } else if (g == GUN_MK108) {
        fx_shake(1);
        sfx(SFX_CANNON);
    } else if (side[k]) {
        sfx(SFX_MG);
    }
}

static void bomb(u8 type, s16 push_x, s16 push_y) {
    u8 i;
    pn_vx = fl_vx + push_x;
    pn_vy = fl_vy + push_y;
    pn_kind = type;
    i = proj_new(PR_BOMB);
    ++pl_bombs;
    if (i != NONE)
        pr_life[i] = pl_dive > 0 ? (u8)pl_dive : 0;     /* kept for the score */
    pn_x += 3;
    last_bomb = i;
}

static void release(void) {
    s16 px, py;
    u8 dive = pl_dive >= 45 && fl_brakes;

    m_ang = fl_ang;             /* away from the belly */
    m_a = 16384;
    py = m_cos();
    if (fl_ud)
        py = -py;
    at_point(CP_WHEEL);
    if (ar_centre != NONE && !fd.rack && py < -1400) {
        /* past vertical the bomb swings into the propeller */
        hud_message("BOMB HIT PROPELLER!");
        g_x = pn_x;
        g_y = pn_y;
        fx_boom(0);
        ar_centre = NONE;
        ar_shown = 0;
        lighter = 1;
        engine_damage(45);
        airframe_damage(20);
        return;
    }
    m_a = 48;
    px = m_sin();
    py = m_cos();
    if (fl_ud) {
        px = -px;
        py = -py;
    }
    if (ar_centre != NONE && !fd.rack) {
        bomb(ar_centre, px, py);
        if (last_bomb != NONE) {
            pr_crutch[last_bomb] = CRUTCH_TICKS;
            m_a = 307;
            pr_cdx = m_sin();
            pr_cdy = m_cos();
            if (fl_ud) {
                pr_cdx = -pr_cdx;
                pr_cdy = -pr_cdy;
            }
            /* watch it fall while the automatic pull-out flies */
            if (dive && flight_alt() > 110)
                cam_bomb = last_bomb;
        }
        ar_centre = NONE;
        if (dive && !(opt_flags & OPT_MANUAL))
            pl_autopull = 1;
    } else {
        px >>= 1;
        py >>= 1;
        if (ar_centre != NONE) {
            bomb(ar_centre, px, py);
            ar_centre = NONE;
        } else {
            bomb(fd.wing, px, py);
            --ar_wings;
            if (ar_wings) {
                bomb(fd.wing, px, py);
                --ar_wings;
            }
        }
    }
    ar_shown = 0;
    lighter = g_busy = 1;
    sfx(SFX_RELEASE);
}

void arms_tick(void) {
    u8 n = in_presses, armed, drop = 0;

    if (lighter)
        weigh();
    if (cool[0] > 0)
        cool[0] -= 6;
    if (cool[1] > 0)
        cool[1] -= 6;
    armed = !fl_ground && (ar_centre != NONE || ar_wings);
    if (tap_age != 255)
        ++tap_age;
    for (; n; --n) {
        if (armed && tap_age <= TAP_TICKS) {
            drop = 1;           /* the second press: no guns, even if held */
            no_guns = 1;
            tap_age = 255;
        } else {
            no_guns = 0;
            tap_age = 0;
        }
    }
    if (in_keys & KEY_SPACE) {
        if (!held_space && armed)
            drop = 1;
        held_space = 1;
    } else {
        held_space = 0;
    }
    if (fl_ground)
        return;
    if (!no_guns && ((in_bits & IN_FIRE) || in_presses)) {
        fire(0);
        if (gun[1] != NONE)
            fire(1);
    }
    if (drop)
        release();
}
