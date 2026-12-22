/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* view.c -- playfield set-up (load time, so C is fast enough) */

#include "display.h"
#include "mission64.h"
#include "view.h"

u8 trans_n;
u8 trans_lo[MAX_TRANS], trans_hi[MAX_TRANS];
u8 trans_21[MAX_TRANS], trans_22[MAX_TRANS], trans_23[MAX_TRANS];

u8 view_dark;
static u8 lit_21[MAX_TRANS], lit_22[MAX_TRANS], lit_23[MAX_TRANS];

/* the next darker colour by luminance */
static const u8 darker[16] = { 0, 15, 9, 14, 6, 11, 0, 10, 9, 0, 4, 0, 11, 5, 4, 12 };

void view_fade(u8 level) {
    u8 i, k, a, b, c;
    if (level > 4)
        level = 4;
    if (level == view_dark)
        return;
    view_dark = level;
    for (i = 0; i < trans_n; ++i) {
        a = lit_21[i];
        b = lit_22[i];
        c = lit_23[i];
        for (k = level; k; --k) {
            a = darker[a];
            b = darker[b];
            c = darker[c];
        }
        trans_21[i] = a;
        trans_22[i] = b;
        trans_23[i] = c;
    }
}

u16 pale_y;
#define PALE 0xA08A             /* white, cyan, yellow, light green and grey */

#ifdef __CC65__
#pragma code-name (push, "START")
#pragma rodata-name (push, "START")
#endif
static void add_trans(u16 y, u8 sky, u8 cols) {
    trans_lo[trans_n] = (u8)y;
    trans_hi[trans_n] = (u8)(y >> 8);
    trans_21[trans_n] = lit_21[trans_n] = sky;
    trans_22[trans_n] = lit_22[trans_n] = M8(cols);
    trans_23[trans_n] = lit_23[trans_n] = M8(cols + 1);
    ++trans_n;
}

static void make_trans(void) {
    u8 i, at = MF_BANDS, sky = 0, zone = 0;
    u16 y;
    trans_n = 0;
    view_dark = 0;
    pale_y = 0x7FFF;
    for (i = 0; i < M8(MF_NBANDS); ++i) {
        y = M16(at);
        if (!zone && y >= M16(MF_ZONE_Y)) {
            zone = 1;
            if (y != M16(MF_ZONE_Y))
                add_trans(M16(MF_ZONE_Y), sky, MF_GROUND_COL);
        }
        sky = M8(at + 2);
        if (((PALE >> sky) & 1) && pale_y == 0x7FFF)
            pale_y = y;
        add_trans(y, sky, zone ? MF_GROUND_COL : MF_CLOUD_COL);
        at += 3;
    }
    if (!zone)
        add_trans(M16(MF_ZONE_Y), sky, MF_GROUND_COL);
}

void view_start(void) {
    u16 i, n, from;

    disp_poke(0xD011, 0x0B);
    disp_poke(0xD020, 0);
    n = M16(MF_NCHARS) << 3;
    from = M16(MF_CHARS);
    for (i = 0; i < 2048; ++i)
        disp_poke(FIELD_CHR + i, i < n ? M8(from + i) : 0);
    for (i = 0; i < 1024; ++i) {
        disp_poke(SCREEN_A + i, 0);
        if (i >= HUD_ROW * 40)              /* above, packed files wait: fighters_load() */
            disp_poke(SCREEN_B + i, 0);
    }
    for (i = 0; i < 1000; ++i)
        disp_poke(COLOUR_RAM + i, i < HUD_ROW * 40 ? M8(MF_SURFACE) | 8 : 1);
    for (i = HUD_ROW * 40; i < 1000; ++i) {
        disp_poke(SCREEN_A + i, 0x20);
        disp_poke(SCREEN_B + i, 0x20);
    }
    make_trans();
    view_tables();
}
#ifdef __CC65__
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif
