/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* player_host.c -- reference of game/player.s (player64.h) */

#include "arms64.h"
#include "display.h"
#include "effects64.h"
#include "fighters.h"
#include "flight64.h"
#include "game.h"
#include "ground.h"
#include "hud64.h"
#include "hw.h"
#include "math64.h"
#include "mission64.h"
#include "player64.h"
#include "rules.h"
#include "sound64.h"
#include "strip.h"
#include "view.h"

#define PULLOUT_ALT 95          /* px = 570 m */
#define PULLOUT_DIVE 45
#define FIRE_OUT 39             /* ticks of a fast dive blow a fire out */

u8 pl_dead, pl_airframe, pl_engine, pl_autopull, pl_warn, pl_bombs, pl_bomb_hits;
u8 pl_gunner, pl_leak, pl_fire, pl_controls, pl_lost;
u16 pl_score, pl_hits;
s8 pl_dive;
static u8 held_bits, held_keys; /* last tick's, for new presses */
static u8 stress;               /* overspeed damage, in fifths */
static u8 service;
static u8 reload;               /* flight_load() before the next step */
static u8 pl_weak;              /* an airframe below 40 % turns worse */
static u16 vne_near;            /* the overspeed warning */

/* all repaired */
static void repair(void) {
    pl_airframe = fd.hp_airframe;
    pl_engine = fd.hp_engine;
    pl_gunner = fd.rear ? 100 : 0;
    rg_ammo = fd.rear_n;
    pl_leak = pl_fire = pl_controls = 0;
    fl_power = fl_turn = 256;
    fl_fuel = fd.fuel;
    arms_rearm();
}

void player_start(void) {
    flight_on_ground(M16(MF_START_X) & 0x7FFF, M16(MF_START_X) >> 15);
    pl_dead = 0;
    pl_weak = (u8)((u16)(fd.hp_airframe << 1) / 5);
    vne_near = fd.vne - (fd.vne >> 4);
    repair();
    pl_autopull = 0;
    pl_warn = 0;
    pl_dive = 0;
    held_bits = held_keys = 0xFF;
    stress = service = 0;
    news(M16(MF_SAY_START));
}

static void controls(void) {
    u8 bits = in_bits & (u8)~held_bits, keys = in_keys & (u8)~held_keys;

    held_bits = in_bits;
    held_keys = in_keys;
    if (in_keys & KEY_PLUS) {
        if (fl_throttle < 256) {
            fl_throttle = fl_throttle > 246 ? 256 : fl_throttle + 10;
            reload = 1;
        }
    } else if ((in_keys & KEY_MINUS) && fl_throttle) {
        fl_throttle = fl_throttle < 10 ? 0 : fl_throttle - 10;
        reload = 1;
    }
    if (bits & (IN_LEFT | IN_RIGHT))
        flight_flip();
    if ((keys & KEY_CBM) && !fl_ground) {
        if (fd.cd_brake4) {
            fl_brakes ^= 1;
            sfx(SFX_BRAKES);
        }
        else
            hud_message("NO DIVE BRAKES");
    }
}

static void crash(u8 water) {
    pl_dead = 1;
    ++pl_lost;
    pl_autopull = 0;
    fl_vx = fl_vy = 0;
    g_x = fl_x;
    g_y = fl_y;
    if (water) {
        fx_dust();
        sfx(SFX_SPLASH);
        return;
    }
    fx_boom(1);
    if (flight_alt() < 12)
        fx_fire(83);
    sfx(SFX_CRASH);
}

void __fastcall__ engine_damage(u8 amount) {
    if (pl_dead || !amount)
        return;
    pl_engine = pl_engine > amount ? pl_engine - amount : 0;
    fl_power = pl_engine ? 96 + 160 * pl_engine / fd.hp_engine : 0;
    reload = 1;
}

void __fastcall__ airframe_damage(u8 amount) {
    u16 was;
    if (pl_dead || !amount)
        return;
    if (pl_airframe <= amount) {
        pl_airframe = 0;
        hud_message("AIRFRAME FAILURE");
        crash(0);
        return;
    }
    pl_airframe -= amount;
    was = fl_turn;
    fl_turn = pl_controls ? 192 : 256;
    if (pl_airframe < pl_weak)
        fl_turn -= fl_turn >> 2;
    if (fl_turn != was)
        reload = 1;
}

void __fastcall__ player_hit(u8 amount) {
    u8 r = rng();                       /* the PC's percentages */
    if (pl_dead)
        return;
    if ((opt_flags & OPT_EASY) && amount > 1)
        amount = (u8)((amount * 171u) >> 8);    /* two thirds */
    ++pl_hits;
    if (r < 128) {
        airframe_damage(amount);
    } else if (r < 166) {
        engine_damage(amount);
        if (!pl_engine)
            hud_message("ENGINE DEAD: GLIDE");
    } else if (r < 210) {
        if (!pl_leak)
            hud_message("FUEL TANK HIT");
        pl_leak += 1 + (amount >> 2);
        if (pl_leak > 12)
            pl_leak = 12;
        if (!pl_fire && rng() < (u8)(26 + (amount << 1) + (amount >> 1))) {
            pl_fire = 1;
            hud_message("ON FIRE! DIVE!");
        }
        airframe_damage(amount >> 1);
    } else if (r < 236) {
        if (!pl_controls) {
            pl_controls = 1;
            hud_message("CONTROLS DAMAGED");
        }
        airframe_damage(amount >> 1);
    } else if (pl_gunner) {
        amount += amount << 1;
        pl_gunner = pl_gunner > amount ? pl_gunner - amount : 0;
        hud_message(pl_gunner ? "GUNNER WOUNDED" : "GUNNER KILLED");
    } else {
        airframe_damage(amount);
    }
}

static u8 burn5, burn20;

/* leaks and fire, every tick */
static void wear(void) {
    u8 leak = pl_leak + (pl_leak >> 2);
    if (leak) {
        fl_fuel = fl_fuel > leak ? fl_fuel - leak : 0;
        if (!((u8)g_tick & 7)) {
            g_x = fl_x;
            g_y = fl_y + 3;
            fx_dust();
        }
    }
    if (!pl_fire) {
        if (pl_engine < fd.hp_engine >> 1 && !((u8)g_tick & 7)) {
            g_x = fl_x;                 /* a damaged engine smokes */
            g_y = fl_y;
            fx_puff(7);
        }
        return;
    }
    if (++burn5 >= 5) {
        burn5 = 0;
        airframe_damage(1);
        if (++burn20 >= 4) {
            burn20 = 0;
            engine_damage(1);
        }
    }
    if (fl_speed > (u16)(fd.vne - (fd.vne >> 2) + (fd.vne >> 4))) {
        if (++pl_fire == FIRE_OUT) {
            pl_fire = 0;
            hud_message("FIRE OUT");
        }
    } else if (pl_fire > 1) {
        --pl_fire;
    }
    if (!((u8)g_tick & 3)) {
        g_x = fl_x;
        g_y = fl_y - 2;
        fx_puff(23);
    }
}

/* anything for the ground crew to do? */
static u8 needs_service(void) {
    return fl_fuel != fd.fuel || arms_low() || pl_airframe < fd.hp_airframe || pl_engine < fd.hp_engine ||
           pl_leak || pl_controls;
}

static void overspeed(void) {
    u16 over = fl_speed - fd.vne;
    u8 n = 1;
    while (over >= 200) {
        over -= 200;
        ++n;
    }
    stress += n + (n << 1);
    n = 0;
    while (stress >= 5) {
        stress -= 5;
        ++n;
    }
    fx_shake(2);
    airframe_damage(n);
}

static void warnings(s16 alt) {
    s16 down;
    pl_warn = 0;
    if (!fl_ground) {
        /* the ground is less than 2 seconds away */
        if (pl_dive > 15 && fl_vy > 77) {
            m_a = fl_vy;
            m_b = 42 * 256 / 8;
            if ((mul16_8() >> 5) > (u16)alt)
                pl_warn |= WARN_PULLUP;
        }
        if (fl_speed > vne_near)
            pl_warn |= WARN_OVERSPEED;
        if (fl_stalled || fl_speed < fd.vstall + 120)
            pl_warn |= WARN_STALL;
        if (ar_centre != NONE && !fd.rack && fl_brakes) {   /* as in arms_host.c release() */
            m_ang = fl_ang;
            m_a = 16384;
            down = m_cos();
            if ((fl_ud ? -down : down) < -1400)
                pl_warn |= WARN_PROP;
        }
    } else if (fl_speed > 600 && fl_throttle < 128 && !(in_bits & IN_UP)) {
        pl_warn |= WARN_BRAKE;
    }
    if (fl_fuel < fd.fuel >> 3)
        pl_warn |= WARN_FUEL;
}

void player_tick(void) {
    s8 pitch = 0;
    u8 ev;
    s16 alt;

    if (pl_dead) {
        /* that ends the mission (rules.h), unless he takes another aircraft */
        if (pl_dead < 60) {
            ++pl_dead;
        } else if (in_presses && ms_lost) {
            rules_go_on();
            player_start();
        }
        return;
    }
    controls();
    if (in_bits & IN_DOWN)
        pitch = 1;
    if (in_bits & IN_UP)
        pitch = -1;             /* on the ground: the wheel brakes */
    if (fl_blackout >= 224)
        pitch = 0;

    pl_dive = flight_dive();
    alt = flight_alt();
    if (!pl_autopull && !fl_ground && fl_brakes && pl_dive >= PULLOUT_DIVE && alt < PULLOUT_ALT &&
        !(opt_flags & OPT_MANUAL))
        pl_autopull = 1;
    if (pl_autopull) {
        if ((in_bits & IN_UP) && fl_blackout < 224) {
            pl_autopull = 0;    /* the pilot overrides it */
        } else {
            pitch = 1;
            if (pl_dive <= -8) {
                pl_autopull = 0;
                fl_brakes = 0;
                fl_throttle = 256;
                reload = 1;
            }
        }
    }

    if (reload) {
        reload = 0;
        flight_load();
    }
    ev = flight_step(pitch, (in_bits & IN_UP) || (in_keys & KEY_CBM));
    if (ev & FL_CRASH) {
        hud_message((ev & FL_WATER) ? "DITCHED IN THE RIVER" : "CRASHED");
        crash(ev & FL_WATER);
        return;
    }
    if (ev & FL_LANDED) {
        hud_message("LANDED. PUSH: BRAKE");
        sfx(SFX_HIT);
        pl_autopull = 0;
    }
    if (ev & FL_TOOKOFF)
        hud_message("AIRBORNE");
    if (ev & FL_EDGE)
        hud_message("LEAVING COMBAT AREA");
    if (fl_speed > fd.vne) {
        overspeed();
        if (pl_dead)
            return;
    }
    arms_tick();
    if (!pl_dead)
        wear();
    if (pl_dead)
        return;
    if (fl_ground && !fl_speed && needs_service() &&
        (u16)fl_x >= M16(MF_HOME_X0) && (u16)fl_x <= M16(MF_HOME_X1)) {
        if (++service == 50) {
            repair();
            hud_message("REARMED, REFUELLED");
        }
    } else {
        service = 0;
    }
    if (g_tick & 1)             /* only the HUD and the horn need them */
        warnings(alt);
}

void player_draw(void) {
    s16 x = fl_x - (s16)view_x, y = fl_y - (s16)view_y;
    u16 sx;

    if (pl_dead || x < -16 || x > VIEW_W + 16 || y < -16 || y > VIEW_H - 11 || view_dark == 4) {
        pend[P_SPR_EN] &= 0xFC;
        return;
    }
    spr_frame = flight_heading();
    spr_flip = fl_ud;
    if (spr_flip)
        spr_frame = (u8)(32 - spr_frame) & 31;
    sprite_player();
    sx = x + (VIEW_SPR_X - 12);
    pend[P_SPR_XY] = pend[P_SPR_XY + 2] = (u8)sx;
    pend[P_SPR_XY + 1] = pend[P_SPR_XY + 3] = (u8)(y + (VIEW_SPR_Y - 10));
    pend[P_SPR_MSB] &= 0xFC;
    if (sx >> 8)
        pend[P_SPR_MSB] |= 3;
    pend[P_SPR_EN] |= 3;
}
