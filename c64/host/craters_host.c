/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* craters_host.c -- which craters are cut when: reference of game/crater.s
 * (crater.h); how, is in crater_host.c */

#include "crater.h"
#include "game.h"
#include "ground.h"
#include "mission64.h"
#include "tables.h"
#include "units64.h"
#include "vehicles.h"

#define QUEUE 6

static s16 cq_x[QUEUE], cq_y[QUEUE];
static u8 cq_r[QUEUE];
static u8 cq_n, cq_started, band_lines;

void crater_start(void) {
    u8 i;
    cr_first = cr_next = M8(MF_FREE_COL);
    cr_end = M8(MF_NCOLS);
    band_lines = band_rows << 3;
    for (i = 0; i < DYN_CHARS; ++i)
        dc_list[i] = DYN_CHAR + DYN_CHARS - 1 - i;
    dc_n = DYN_CHARS;
    cq_n = cq_started = 0;
}

void __fastcall__ crater_add(u8 r) {
    if (cq_n == QUEUE)
        return;
    /* the last free columns are kept for heavy bombs */
    if (r < 8 && (u8)(cr_end - cr_next) < 12)
        return;
    cq_x[cq_n] = g_x;
    cq_y[cq_n] = g_y;
    cq_r[cq_n] = r > 15 ? 15 : r;
    ++cq_n;
}

/* of the crater that is cut now: its middle, its lines from the band's top
 * and where its row in crater_arc[] is */
static u8 cc_mid, cc_r, cc_arc;
static s16 cc_top;
static u16 cc_last;

void crater_tick(void) {
    u8 i, h;
    s8 d;
    s16 x;

    if (!cq_n)
        return;
    if (!cq_started) {
        cq_started = 1;
        x = cq_x[0];
        cc_mid = (u8)x;
        cc_r = cq_r[0];
        cc_arc = cc_r << 3;
        cc_top = cq_y[0] - cc_r / 3 - band_y;
        cc_last = (u16)(x + cc_r) >> 3;
        x -= cc_r;
        cr_col = x < 0 ? 0 : (u16)x >> 3;
    }
    if (cr_col < world_w >> 3 && !units_cover(cr_col) && ground_type((s16)(cr_col << 3)) != SURF_WATER) {
        d = (s8)(u8)(((u8)cr_col << 3) + 1 - cc_mid);
        for (i = 0; i < 4; ++i) {
            h = d < 0 ? (u8)-d : (u8)d;
            if (h < cc_r) {
                x = cc_top + crater_arc[(u8)(cc_arc + (h >> 1))];
                cr_h[i] = x < 0 ? 0 : x >= (s16)band_lines ? band_lines - 1 : (u8)x;
            } else {
                cr_h[i] = 0;
            }
            d += 2;
        }
        crater_col();
        veh_dirty(cr_col);
        g_busy = 1;
    }
    ++cr_col;
    if (cr_col > cc_last) {
        cq_started = 0;
        --cq_n;
        for (i = 0; i < cq_n; ++i) {
            cq_x[i] = cq_x[i + 1];
            cq_y[i] = cq_y[i + 1];
            cq_r[i] = cq_r[i + 1];
        }
    }
}
