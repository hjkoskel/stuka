/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* hud_host.c -- reference of game/hud.s (hud64.h) */

#include "arms64.h"
#include "flight64.h"
#include "hud64.h"
#include "math64.h"
#include "player64.h"
#include "strip.h"
#include "view.h"

#define COL_MSG 1
#define MSG_LEN 20

static const char *msg;
static u8 msg_new, msg_time, field, climb_shown, warn_shown, worn[3];
static u8 at_guns, at_guns2, at_bombs;  /* columns; at_guns2: 0 without second guns */

void hud_message(const char *s) {
    msg = s;
    msg_new = 1;
}

/* the labels show the condition: SPD the airframe, THR the engine, F the
 * tank; grey, yellow, red */
static u8 state(u8 left, u8 full) {
    return left > (u8)(full - (full >> 2)) ? 15 : left > (u8)((full >> 1) - (full >> 3)) ? 7 : 2;
}

static void label(u8 i, u8 col, const char *s, u8 c) {
    if (worn[i] == c)
        return;
    worn[i] = c;
    hud_text(col, 0, c, s);
}

static void labels(void) {
    label(0, 1, "SPD", state(pl_airframe, fd.hp_airframe));
    label(1, 26, "THR", state(pl_engine, fd.hp_engine));
    label(2, 33, "F", pl_leak ? pl_leak > 4 ? 2 : 7 : 15);
}

void hud_start(void) {
    hud_text(9, 0, 15, "ALT");
    hud_text(18, 0, 15, "DIVE");
    worn[0] = worn[1] = worn[2] = 0;
    labels();
    hud_text(33, 1, 15, "G");
    hud_text(37, 1, 1, ".");
    at_guns = 22;
    at_bombs = 27;
    at_guns2 = 0;
    if (fd.gun2 != NONE) {
        at_guns = fd.wing_n ? 20 : 21;
        at_guns2 = fd.wing_n ? 24 : 26;
        at_bombs = fd.wing_n ? 28 : 31;
        hud_text(at_guns2, 1, 15, "    ");
    }
    msg_time = 0;
    field = climb_shown = 0;
    warn_shown = 0;
    strip_start();
}

static void number(u8 col, u8 row, u8 digits, u16 v) {
    hud_at = (u16)(HUD_ROW + row) * 40 + col;
    hud_digits = digits;
    hud_value = v;
    hud_num();
}

static void line(const char *s, u8 colour) {
    hud_at = (HUD_ROW + 1) * 40 + COL_MSG;
    hud_colour = colour;
    hud_digits = MSG_LEN;
    hud_puts(s);
}

void hud_line(const char *s) {
    line(s, 1);
}

/* a message first, then the most urgent warning */
static void text_field(void) {
    if (msg_new) {
        msg_new = 0;
        msg_time = 5;           /* visits: 16 ticks each */
        warn_shown = 0;
        line(msg, 1);
        return;
    }
    if (msg_time) {
        --msg_time;
        if (msg_time && !(pl_warn & (WARN_PULLUP | WARN_OVERSPEED | WARN_PROP)))
            return;
        msg_time = 0;
        warn_shown = 0xFF;
    }
    if (pl_warn == warn_shown)
        return;
    warn_shown = pl_warn;
    if (pl_warn & WARN_PULLUP)
        line("PULL UP!", 2);
    else if (pl_warn & WARN_PROP)
        line("PAST VERTICAL", 7);
    else if (pl_warn & WARN_OVERSPEED)
        line("OVERSPEED", 2);
    else if (pl_warn & WARN_STALL)
        line("STALL", 7);
    else if (pl_warn & WARN_BRAKE)
        line("BRAKE: PUSH", 7);
    else if (pl_warn & WARN_FUEL)
        line("LOW FUEL", 7);
    else
        line("", 1);
}

/* bombs and rounds, drawn when they change; bit 0 of ar_shown: the bombs
 * are up to date, bit 1: the rounds. The bombs go first: a gun that fires
 * changes the rounds all the time */
static void load_field(void) {
    static u8 icons[6];
    u8 i;
    if (ar_shown & 1) {
        ar_shown |= 2;
        if (at_guns2)
            number(at_guns2, 1, 4, ar_rounds[1]);
        number(at_guns, 1, 4, ar_rounds[0]);
        return;
    }
    ar_shown |= 1;
    for (i = 0; i <= fd.wing_n; ++i)        /* each one it can carry */
        icons[i] = 0x20;
    icons[i] = 0;
    if (ar_centre != NONE)
        icons[0] = 0x5B;                    /* character 27: a large bomb */
    for (i = 0; i < ar_wings; ++i)
        icons[i + 1] = 0x5C;                /* 28: a small one */
    hud_text(at_bombs, 1, 7, (char *)icons);
}

void hud_draw(void) {
    s16 v;
    u8 climb, tenths;

    strip_draw();
    field = (field + 1) & 7;
    switch (field) {
    case 4:
        if (ar_shown != 3) {
            load_field();
            break;
        }
        /* fall through */
    case 0:
        m_a = fl_speed;                     /* / 6: km/h */
        m_b = 171;
        number(4, 0, 4, mul16_8() >> 2);
        break;
    case 1:
    case 5:
        v = flight_alt();
        if (v < 0 || fl_ground)
            v = 0;
        number(13, 0, 4, v * 6);            /* m */
        break;
    case 2:
        climb = pl_dive < 0;
        if (climb != climb_shown) {
            climb_shown = climb;
            hud_text(18, 0, 15, climb ? "CLMB" : "DIVE");
        }
        number(23, 0, 2, climb ? -pl_dive : pl_dive);
        break;
    case 3:
        m_a = fl_throttle;
        m_b = 100;
        number(29, 0, 3, mul16_8());
        break;
    case 6:
        m_a = fl_fuel;
        m_b = fd.fuel >> 8;
        m_a = m_a >> 4;                     /* percent: * 100 / fuel */
        m_a = m_a * 25 >> 2;                /* fuel * 100 / 256 */
        number(34, 0, 3, div_small());
        /* fall through */
    case 7:
        if (field == 7) {
            text_field();
            labels();
        }
        break;
    }
    if (field == 2 || field == 5) {         /* tenths of a g */
        v = fl_g;
        climb = v < 0;
        if (climb)
            v = -v;
        tenths = (u8)((u16)(v * 10 + 128) >> 8);
        hud_text(34, 1, 1, climb ? "-" : " ");
        for (climb = 0; tenths >= 10; ++climb)
            tenths -= 10;
        number(35, 1, 2, climb);
        number(38, 1, 1, tenths);
    }
}
