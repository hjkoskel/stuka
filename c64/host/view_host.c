/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * view_host.c -- the C reference of game/view.s, and of view_start() and
 * view_fade() in game/setup.s.
 * tools/vicedrive.py and vice-test compare its screens with the C64's.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../game/display.h"
#include "../game/mission64.h"
#include "../game/view.h"
#include "../game/player64.h"
#include "hw_host.h"

u8 mission_mem[MISSION_SIZE];
u8 pend[P_SIZE];
u16 view_x, view_y, hud_at, hud_value;
u8 hud_colour, hud_digits, spr_frame, spr_flip, spr_fx[6];

static u16 back;

void view_tables(void) { back = SCREEN_A; }
void view_on(void) { }
u16 host_back(void) { return back; }

void view_flip(void) {
    back = back == SCREEN_A ? SCREEN_B : SCREEN_A;
}

static void draw_clouds(int col, int row) {
    int n = M8(MF_NCLOUDS), at = M16(MF_CLOUDS), i, x, y;
    for (i = n - 1; i >= 0; i--) {
        int cx = (M8(at + i) | M8(at + n + i) << 8) - col;
        int cy = M8(at + 2 * n + i) - row;
        int s = M16(M16(MF_SHAPES) + 2 * M8(at + 3 * n + i));
        int w = M8(s), h = M8(s + 1);
        for (y = 0; y < h; y++)
            for (x = 0; x < w; x++) {
                u8 c = M8(s + 2 + y * w + x);
                if (c && cx + x >= 0 && cx + x < 39 && cy + y >= 0 && cy + y < 21)
                    disp_poke((u16)(back + (cy + y) * 40 + cx + x), c);
            }
    }
}

void view_draw(void) {
    int col = view_x >> 3, row = view_y >> 3, r, c, i, n = 0;
    for (r = 0; r < 21; r++) {
        int b = row + r - M8(MF_BAND_TOP);
        for (c = 0; c < 39; c++) {
            u8 v = 0;
            if (b >= M8(MF_BAND_ROWS))
                v = M8(MF_DEEP);
            else if (b >= 0)
                v = M8(M16(MF_COLS) + b * M8(MF_NCOLS) + M8(M16(MF_MAP) + col + c));
            disp_poke((u16)(back + r * 40 + c), v);
        }
    }
    draw_clouds(col, row);
    pend[0] = (u8)(0x10 | (7 - (view_y & 7)) | (view_dark == 4 ? 0x60 : 0));
    pend[1] = (u8)(0x10 | (7 - (view_x & 7)));
    pend[2] = back == SCREEN_A ? 0x02 : 0x12;
    for (i = 0; i < trans_n; i++) {
        int d = (trans_lo[i] | trans_hi[i] << 8) - view_y;
        if (d <= 0) {
            pend[3] = trans_21[i];
            pend[4] = trans_22[i];
            pend[5] = trans_23[i];
        } else if (d < VIEW_H) {
            pend[7 + n] = (u8)(d + VIEW_LINE);
            pend[13 + n] = trans_21[i];
            pend[19 + n] = trans_22[i];
            pend[25 + n] = trans_23[i];
            n++;
        }
    }
    pend[6] = (u8)n;
}

void hud_num(void) {
    char buf[16];
    int i;
    sprintf(buf, "%*u", hud_digits & 7, (unsigned)hud_value);
    for (i = 0; i < hud_digits; i++) {
        disp_poke((u16)(SCREEN_A + hud_at + i), (u8)buf[i]);
        disp_poke((u16)(SCREEN_B + hud_at + i), (u8)buf[i]);
    }
}

void hud_puts(const char *s) {
    int i;
    for (i = 0; *s > 1 || i < hud_digits; i++) {
        u8 c = *s > 1 ? (u8)(*s++ & 0x3F) : 0x20;
        disp_poke((u16)(SCREEN_A + hud_at + i), c);
        disp_poke((u16)(SCREEN_B + hud_at + i), c);
        disp_poke((u16)(COLOUR_RAM + hud_at + i), hud_colour);
    }
}

void sprites_start(void) { }

void sprite_player(void) {
    int b = back == SCREEN_A ? 0 : 1, k, r, x;
    for (k = 0; k < 2; k++) {               /* detail, body */
        int from = 0xD000 + (k ? 0 : 0x800) + spr_frame * 64, to = 0xF200 + b * 128 + k * 64;
        if (spr_flip) {
            for (r = 0; r < 21; r++)
                for (x = 0; x < 3; x++) {
                    u8 v;
                    disp_ram_begin();
                    v = disp_peek((u16)(from + (20 - r) * 3 + x));
                    disp_poke((u16)(to + r * 3 + x), v);
                    disp_ram_end();
                }
        }
        disp_poke((u16)(back + 0x3F8 + k), (u8)(((spr_flip ? to : from) - 0xC000) / 64));
    }
}

void sprites_fx(void) {
    int i;
    for (i = 0; i < 6; i++)
        disp_poke((u16)(back + 0x3FA + i), spr_fx[i]);
}

/* ---- game/setup.s */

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
