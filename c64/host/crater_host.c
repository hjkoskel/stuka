/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* crater_host.c -- the reference of game/crater.s */

#include "../game/crater.h"
#include "../game/display.h"
#include "../game/ground.h"
#include "../game/mission64.h"

#define HEIGHT(i) (at_height_lo[i] | at_height_hi[i] << 8)
#define ROW(i) (at_row_lo[i] | at_row_hi[i] << 8)

u16 cr_col;
u8 cr_h[4], cr_first, cr_next, cr_end, dc_n, dc_list[DYN_CHARS];

void crater_col(void) {
    u8 id = mission_mem[at_map + cr_col], any = 0;
    int i, r, y;
    for (i = 0; i < 4; i++) {
        if (mission_mem[HEIGHT(i) + id] < cr_h[i])
            any = 1;
        else
            cr_h[i] = 0;
    }
    if (!any)
        return;
    if (id < cr_first) {
        u8 to = cr_next;
        if (cr_next == cr_end)
            return;
        cr_next++;
        for (r = 0; r < band_rows; r++)
            mission_mem[ROW(r) + to] = mission_mem[ROW(r) + id];
        for (i = 0; i < 4; i++)
            mission_mem[HEIGHT(i) + to] = mission_mem[HEIGHT(i) + id];
        mission_mem[at_flags + to] = mission_mem[at_flags + id];
        id = mission_mem[at_map + cr_col] = to;
    }
    for (i = 0; i < 4; i++)
        if (cr_h[i])
            mission_mem[HEIGHT(i) + id] = cr_h[i];
    for (r = 0; r < band_rows; r++) {
        u8 *cell = &mission_mem[ROW(r) + id], buf[8], c = *cell, all = 0, diff = 0;
        int sum = 0;
        if (!c)
            continue;
        for (y = 0; y < 8; y++) {
            u8 v = disp_peek((u16)(FIELD_CHR + c * 8 + y));
            buf[y] = v;
            for (i = 0; i < 4; i++)
                if (r * 8 + y < cr_h[i]) {
                    buf[y] &= (u8)~(0xC0 >> (2 * i));
                    sum++;
                }
            all |= buf[y];
            diff |= (u8)(buf[y] ^ v);
        }
        if (!diff)
            continue;
        if (!all) {
            if (c >= DYN_CHAR)
                dc_list[dc_n++] = c;
            *cell = 0;
            continue;
        }
        if (c < DYN_CHAR) {
            if (!dc_n) {
                if (sum >= 16)
                    *cell = 0;
                continue;
            }
            *cell = c = dc_list[--dc_n];
        }
        for (y = 0; y < 8; y++)
            disp_poke((u16)(FIELD_CHR + c * 8 + y), buf[y]);
    }
}
