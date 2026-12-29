/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* vehicles_host.c -- the reference of game/vehicles.s */

#include <string.h>
#include "../game/camera.h"
#include "../game/display.h"
#include "../game/game.h"
#include "../game/ground.h"
#include "../game/hw.h"
#include "../game/mission64.h"
#include "../game/overlay.h"
#include "tables.h"
#include "../game/units64.h"
#include "../game/vehicles.h"
#include "../game/view.h"
#include "hw_host.h"

#undef M8
#define M8(a) (mission_mem[(a) - MISSION_AT])

u8 ve_n;
u8 ve_xf[N_VEH], ve_step[N_VEH], ve_speed[N_VEH], ve_kind[N_VEH], ve_mode[N_VEH], ve_lead[N_VEH];
u8 ve_ofl[N_VEH], ve_ofh[N_VEH], ve_r0l[N_VEH], ve_r0h[N_VEH], ve_r1l[N_VEH], ve_r1h[N_VEH];
u8 ve_drop[N_VEH], ve_al[N_VEH], ve_ah[N_VEH];

static u8 veh_at[256], mark[N_VEH], far[N_VEH], next;
static struct { u8 kx, ky, kf; int pic, col, row; } drawn[N_VEH];
#define N_PICS 20
static struct { u8 whole, shown, under[8], code[8]; int art, x, y, dark; } pics[N_PICS];

static void put_x(int i, int x) {
    un_xl[i] = (u8)x;
    un_xh[i] = (u8)(x >> 8);
}

static void drop_all(void) {
    int i;
    for (i = 0; i < N_VEH; i++)
        drawn[i].kf = 0xFF;
    for (i = 0; i < N_PICS; i++)
        pics[i].whole = 0;
}

void veh_dirty(u16 col) {
    int i;
    men_stale_host();
    for (i = 0; i < ve_n; i++)
        if ((u8)(col - drawn[i].col) < 4) {
            drawn[i].kf = 0xFF;
            if (drawn[i].pic >= 0)
                pics[drawn[i].pic].whole = 0;
        }
}

void veh_clear(void) {
    memset(veh_at, 0, sizeof(veh_at));
    memset(drawn, 0, sizeof(drawn));
    memset(pics, 0, sizeof(pics));
    for (next = 0; next < N_VEH; next++)
        drawn[next].pic = -1;
    memset(mark, 0, sizeof(mark));
    memset(far, 0, sizeof(far));
    next = 0;
    drop_all();
}

/* ---- movement */

static void follow(int i) {
    int y = ground_y((s16)(UN_X(i) + un_w[i] / 2)) - ve_drop[i], k;
    u8 at = (u8)((u16)(UN_X(i) - 2) >> 3);
    un_yl[i] = (u8)y;
    un_yh[i] = (u8)(y >> 8);
    if (!(un_flags[i] & UF_ALIVE))
        return;
    if (at != mark[i]) {
        for (k = 0; k < 4; k++)
            if (veh_at[(u8)(mark[i] + k)] == i + 1)
                veh_at[(u8)(mark[i] + k)] = 0;
        mark[i] = at;
    }
    for (k = 0; k < 4; k++)
        veh_at[(u8)(at + k)] = (u8)(i + 1);
}

/* 0 free, 1 the ground, 2 a vehicle; rise: < 0 uphill */
static int blocked(int i, int *rise) {
    int left = un_flags[i] & UF_LEFT, front = left ? UN_X(i) - 4 : UN_X(i) + un_w[i] + 3, d, j;
    int type = ground_type((s16)front), kind = ve_kind[i];
    if (kind & KIND_NAVAL) {
        if (type != SURF_WATER)
            return 1;
    } else {
        if (type == SURF_WATER)
            return 1;
        d = ground_y((s16)front) - UN_Y(i) - ve_drop[i];
        *rise = d = d < -128 ? -128 : d > 127 ? 127 : d;
        if (kind & KIND_TRAIN)
            return d > 2 || d < -2;
        if (kind & KIND_WHEELED ? d > 4 || d < -4 : d < -9)
            return 1;
    }
    for (j = 0; j < ve_n; j++) {
        int gap = left ? UN_X(i) - UN_X(j) : UN_X(j) - UN_X(i);
        if (((un_flags[i] ^ un_flags[j]) & (UF_LEFT | UF_ALIVE)) || !(ve_kind[j] & KIND_VEHICLE))
            continue;
        if (gap > 0 && gap < (left ? un_w[j] : un_w[i]) + 6)
            return 2;
    }
    return 0;
}

static void think(int i) {
    int rise = 0;
    follow(i);
    if (!(un_flags[i] & UF_ALIVE) || ve_lead[i] != NONE)
        return;
    ve_step[i] = 0;
    if (!ve_mode[i])
        return;
    if (un_flags[i] & UF_LEFT ? UN_X(i) <= (ve_r0l[i] | ve_r0h[i] << 8) : UN_X(i) >= (ve_r1l[i] | ve_r1h[i] << 8)) {
        if (ve_mode[i] != 2) {
            ve_mode[i] = 0;
            return;
        }
        un_flags[i] ^= UF_LEFT;
    }
    switch (blocked(i, &rise)) {
    case 1:
        if (ve_mode[i] == 2 && (ve_kind[i] & KIND_VEHICLE))
            un_flags[i] ^= UF_LEFT;
        break;
    case 0:
        ve_step[i] = rise < -4 ? ve_speed[i] >> 1 : ve_speed[i];
        break;
    }
}

void veh_tick(void) {
    int i;
    for (i = 0; i < ve_n; i++) {
        int lead = ve_lead[i], moved = 0;
        if (far[i] && ((i ^ g_tick) & 3))
            continue;
        if (!((i ^ g_tick) & 7))
            far[i] = (u8)(un_xh[i] - ((u16)cam_x >> 8) + 1) >= 4;
        if (un_flags[i] & UF_ALIVE) {
            if (lead != NONE) {
                if (un_flags[lead] & UF_ALIVE) {
                    un_flags[i] = (u8)((un_flags[i] & ~UF_LEFT) | (un_flags[lead] & UF_LEFT));
                    put_x(i, UN_X(lead) + (s16)(ve_ofl[i] | ve_ofh[i] << 8));
                    ve_step[i] = ve_step[lead];
                    moved = 1;
                } else {
                    ve_step[i] = 0;
                }
            } else if (ve_step[i]) {
                s32 p = (s32)UN_X(i) * 256 + ve_xf[i] + (un_flags[i] & UF_LEFT ? -ve_step[i] : ve_step[i]) * (far[i] ? 4 : 1);
                ve_xf[i] = (u8)p;
                put_x(i, (int)(p >> 8));
                moved = 1;
            }
            if (moved && !far[i] && !((i ^ g_tick) & 3))
                follow(i);
        }
        if (!((i ^ g_tick) & (far[i] ? 15 : 7)))
            think(i);
    }
}

u8 veh_test_host(s16 x, s16 y) {
    int i = veh_at[(u8)((u16)x >> 3)] - 1, dx, dy;
    if (i < 0 || !(un_flags[i] & UF_ALIVE))
        return 0;
    dx = x + 2 - UN_X(i);
    dy = y + 2 - UN_Y(i);
    return dx >= 0 && dx < un_w[i] + 4 && dy >= 0 && dy < un_h[i] + 2 ? (u8)(i | 0x80) : 0;
}

/* ---- drawing */

static u8 solid(u8 b) {
    return (u8)((b | b >> 1) & 0x55);
}

/* the character of the terrain at a cell of the world */
static u8 terrain(int col, int row) {
    row -= mission_mem[MF_BAND_TOP];
    if (row < 0)
        return 0;
    if (row >= band_rows)
        return mission_mem[MF_DEEP];
    return M8((at_row_lo[row] | at_row_hi[row] << 8) + M8(at_map + col));
}

void pic_broken_host(int p) {
    pics[p].whole = 0;
}

void pic_renumber_host(void) {
    int p;
    for (p = 0; p < N_PICS; p++)
        pics[p].shown = pics[p].shown < 240 ? 0 : pics[p].shown - 240;
}

static void render(int i, int p) {
    int alive = un_flags[i] & UF_ALIVE, k, l, c, track = alive && ve_kind[i] == KIND_VEHICLE;
    u8 pic[16][4];

    memset(pic, 0, sizeof(pic));
    for (l = 0; l < un_h[i]; l++) {
        unsigned long v = 0;
        for (c = 0; c < 3; c++) {
            u8 b = M8(pics[p].art + l * 3 + c);
            v = v << 8 | (!alive || (track && l == ve_drop[i]) ? solid(b) : b);
        }
        v = v << 8 >> (pics[p].x * 2);
        for (c = 0; c < 4; c++) {
            u8 b = (u8)(v >> (24 - 8 * c));
            if (track && l == ve_drop[i])
                b = (u8)((b & 0x44) | (b & 0x11) << 1);
            pic[pics[p].y + l][c] = b;
        }
    }
    for (k = 0; k < 8; k++) {
        u8 any = 0, under = pics[p].under[k];
        int ch;
        for (l = 0; l < 8; l++)
            any |= pic[(k >> 2) * 8 + l][k & 3];
        pics[p].code[k] = 0;
        if (!any || (ch = ov_alloc_host(p + 1)) < 0)
            continue;
        pics[p].code[k] = (u8)ch;
        for (l = 0; l < 8; l++) {
            u8 b = pic[(k >> 2) * 8 + l][k & 3], m = solid(b);
            u8 g = under ? disp_peek((u16)(FIELD_CHR + under * 8 + l)) : 0;
            disp_poke((u16)(FIELD_CHR + ch * 8 + l), (u8)((g & ~(m | m << 1)) | b));
        }
    }
}

/* finds or makes the picture for vehicle i where it is now */
static void place(int i, int *budget) {
    int x = UN_X(i) & ~1, y = UN_Y(i), k, p, dark = !(un_flags[i] & UF_ALIVE);
    int wide = ((x >> 1 & 3) + un_w[i] / 2 + 3) / 4, tall = (y & 7) + un_h[i] > 8 ? 2 : 1;
    int art = (ve_al[i] | ve_ah[i] << 8) + (un_flags[i] & UF_LEFT ? 24 : 0);
    u8 under[8];
    for (k = 0; k < 8; k++)
        under[k] = (k & 3) < wide && k >> 2 < tall ? terrain((x >> 3) + (k & 3), (y >> 3) + (k >> 2)) : 0;
    for (p = N_PICS - 1; p >= 0; p--)
        if (pics[p].whole && pics[p].art == art && pics[p].x == (x >> 1 & 3) && pics[p].y == (y & 7) &&
            pics[p].dark == dark && !memcmp(under, pics[p].under, 8))
            break;
    if (p < 0) {
        if (*budget < 2)
            return;
        for (p = N_PICS - 1; p >= 0; p--)
            if (pics[p].shown < ov_before_host())
                break;
        if (p < 0)
            return;
        *budget = 0;
        pics[p].whole = 1;
        pics[p].art = art;
        pics[p].x = x >> 1 & 3;
        pics[p].y = y & 7;
        pics[p].dark = dark;
        memcpy(pics[p].under, under, 8);
        render(i, p);
        next = (u8)(i + 1);
    }
    drawn[i].pic = p;
    drawn[i].kf = un_flags[i] & (UF_ALIVE | UF_LEFT);
    drawn[i].kx = (u8)x;
    drawn[i].ky = (u8)y;
    drawn[i].col = x >> 3;
    drawn[i].row = y >> 3;
}

void veh_draw(void) {
    int n, i = next, budget = g_busy || (in_late && (g_tick & 3)) ? 0 : 3, ox = view_x & ~7, oy = view_y & ~7, k;
    for (n = 0; n < ve_n; n++, i++) {
        int dx, dy, p;
        if (i >= ve_n)
            i = 0;
        dx = UN_X(i) - ox;
        dy = UN_Y(i) - oy;
        if (far[i] || dx < -32 || dx >= 312 || dy < -16 || dy >= 168) {
            drawn[i].pic = -1;
            drawn[i].kf = 0xFF;
            continue;
        }
        if (((un_xl[i] & 0xFE) != drawn[i].kx || un_yl[i] != drawn[i].ky ||
             (un_flags[i] & (UF_ALIVE | UF_LEFT)) != drawn[i].kf) && budget) {
            budget--;
            place(i, &budget);
        }
        p = drawn[i].pic;
        if (p < 0)
            continue;
        pics[p].shown = ov_before_host() + 1;
        for (k = 0; k < 8; k++) {
            int c = drawn[i].col + (k & 3) - ox / 8, r = drawn[i].row + (k >> 2) - oy / 8;
            if (!pics[p].code[k])
                continue;
            ov_use_host(pics[p].code[k]);
            if (c >= 0 && c < 39 && r >= 0 && r < 21)
                disp_poke((u16)(host_back() + r * 40 + c), pics[p].code[k]);
        }
        if ((ve_kind[i] & KIND_SMOKE) && ve_step[i] && (un_flags[i] & UF_ALIVE)) {
            g_x = (s16)(UN_X(i) + (un_flags[i] & UF_LEFT ? 4 : un_w[i] - 5));
            g_y = (s16)(UN_Y(i) - 4);
            ov_smoke();
        }
    }
}
