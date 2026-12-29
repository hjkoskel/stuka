/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* aiming_host.c -- reference of game/aim.s: -- see aim.h */

#include "aim.h"
#include "arms64.h"
#include "flight64.h"
#include "game.h"
#include "ground.h"
#include "hud64.h"
#include "hw.h"
#include "math64.h"
#include "mission64.h"
#include "overlay.h"
#include "player64.h"
#include "tables.h"

u8 opt_aim;
static u8 state;                /* 0 nothing, 1 falling */
static u8 held, left;
static s16 from_x;
u8 aim_shown;
s16 aim_away;

void aim_start(void) {
    state = aim_shown = 0;
    held = 1;
    opt_aim = opt_flags & OPT_AID ? 1 : 0;
}

/* the next bomb, or a shell of the cannon */
static void drop(void) {
    s16 px, py;
    state = 1;
    am_xf = am_yf = am_fine = 0;
    am_x = from_x = fl_x;
    am_y = fl_y + 4;
    m_ang = fl_ang;
    if (ar_centre != NONE || ar_wings) {
        m_a = ar_centre != NONE ? 48 : 24;      /* the push off the belly */
        px = m_sin();
        py = m_cos();
        am_vx = fl_vx + (fl_ud ? -px : px);
        am_vy = fl_vy + (fl_ud ? -py : py);
        am_g = 22;
        left = 40;
    } else {
        m_a = gun_speed[fd.gun];                /* in quarters of a tick */
        am_vx = (fl_vx + m_cos()) >> 2;
        am_vy = (fl_vy - m_sin()) >> 2;
        am_g = 1;
        left = gun_life[fd.gun] >> 2;
    }
}

void aim_tick(void) {
    if (in_keys & KEY_1) {
        if (!held) {
            opt_aim ^= 1;
            hud_message(opt_aim ? "AIMING AID ON" : "AIMING AID OFF");
        }
        held = 1;
    } else {
        held = 0;
    }
    if (!opt_aim || fl_ground || pl_dead ||
        (ar_centre == NONE && !ar_wings && !(fd.gun == GUN_BK37 && ar_rounds[0]))) {
        state = aim_shown = 0;
        return;
    }
    if (!state)
        drop();
    else if (aim_step() == AIM_HIT) {
        aim_away = am_x - from_x;
        aim_shown = 1;
        state = 0;
    } else if (!--left)
        state = aim_shown = 0;
}

void aim_draw(void) {
    s16 x, y;
    if (!aim_shown)
        return;
    x = fl_x + aim_away;
    y = ground_y(x) - 3;
    ov_role = 1;
    g_y = y;
    g_x = x - 5;
    ov_dot2();
    g_x = x + 5;
    ov_dot2();
    g_x = x;
    g_y = y - 6;
    ov_dot2();
}
