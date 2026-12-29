/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* strip_host.c -- the reference of game/strip.s */

#include <string.h>
#include "../game/display.h"
#include "../game/fighters.h"
#include "../game/flight64.h"
#include "../game/mission64.h"
#include "../game/rules.h"
#include "../game/strip.h"
#include "../game/units64.h"
#include "../game/view.h"

#define PAGE_TIME 38            /* calls: 3 seconds */
static u16 nw_first, nw_at;
static u8 nw_new, nw_time, st_i, cell[STRIP_W];
enum { NOTHING, GUN, TARGET, HOME, ENEMY, ESCORT, PLANE };
static const u8 glyph[7] = { 0x2D, 0x1F, 0x1D, 0x00, 0x1E, 0x1E, 0x1E }, colour[7] = { 11, 7, 10, 13, 10, 14, 1 };

void strip_start(void) {
    nw_new = nw_time = st_i = 0;
    memset(cell, 0, sizeof(cell));
}

void news(u16 at) {
    nw_first = nw_at = at;
    nw_new = 1;
}

static void page(void) {
    hud_at = (HUD_ROW + 2) * 40 + 1;
    hud_colour = ms_result == RES_NONE ? 3 : ms_result == RES_FAILED ? 10 : 13;
    hud_digits = STRIP_W;
    hud_puts((const char *)&M8(nw_at));
    nw_time = PAGE_TIME;
}

static int col_of(u16 x) {
    int c = (x >> 6 & 0xFF) * M8(MF_STRIP) >> 8;
    return c < STRIP_W ? c : STRIP_W - 1;
}

static void show(void) {
    int i;
    for (i = col_of(M16(MF_HOME_X0)); i <= col_of(M16(MF_HOME_X1)); i++)
        cell[i] = HOME;
    for (i = N_FI - 1; i >= 0; i--)
        if (fi_st[i] != FS_FREE)
            cell[col_of((u16)(fi_xl[i] | fi_xh[i] << 8))] = fi_flags[i] & FF_GERMAN ? ESCORT : ENEMY;
    cell[col_of(fl_x < 0 ? 0 : (u16)fl_x)] = PLANE;
    for (i = 0; i < STRIP_W; i++) {
        u16 at = (u16)((HUD_ROW + 2) * 40 + 1 + i);
        disp_poke((u16)(SCREEN_A + at), glyph[cell[i]]);
        disp_poke((u16)(SCREEN_B + at), glyph[cell[i]]);
        disp_poke((u16)(COLOUR_RAM + at), colour[cell[i]]);
    }
    strip_start();
}

void strip_draw(void) {
    int n;
    if (nw_new) {
        nw_new = 0;
        page();
        return;
    }
    if (nw_time) {
        if (--nw_time)
            return;
        while (M8(nw_at) > 1)
            nw_at++;
        if (M8(nw_at)) {
            nw_at++;
            page();
            return;
        }
        if (ms_result) {                /* again and again */
            nw_at = nw_first;
            page();
            return;
        }
    }
    for (n = 0; n < 4; n++) {
        u8 kind;
        int c;
        if (st_i >= un_n) {
            show();
            return;
        }
        if (un_flags[st_i] & UF_ALIVE) {
            kind = (u8)(un_flags[st_i] & UF_TARGET ? TARGET : (u8)(un_type[st_i] - GUN_FIRST) < 3 ? GUN : NOTHING);
            c = col_of((u16)UN_X(st_i));
            if (kind > cell[c])
                cell[c] = kind;
        }
        st_i++;
    }
}
