/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* effects_host.c -- the reference of game/effects.s and of fx_start() in
 * game/setup.s */

#include "../game/display.h"
#include "../game/effects64.h"
#include "../game/game.h"
#include "../game/ground.h"
#include "../game/mission64.h"
#include "../game/overlay.h"
#include "../game/view.h"

u8 bo_xl[N_BOOMS], bo_xh[N_BOOMS], bo_yl[N_BOOMS], bo_yh[N_BOOMS], bo_age[N_BOOMS], bo_big[N_BOOMS];
u8 fr_xl[N_FIRES], fr_xh[N_FIRES], fr_yl[N_FIRES], fr_yh[N_FIRES], fr_life[N_FIRES];
u8 fx_busy, fx_burning, fx_shaking, fx_light;
s16 flag_x, flag_y;
static int slot;

void boom_age(void) {
    int i;
    for (i = 0; i < N_BOOMS; i++)
        if (bo_age[i] && ++bo_age[i] == (bo_big[i] ? 19 : 13))
            bo_age[i] = 0;
}

void fire_age(void) {
    int i;
    for (i = 0; i < N_FIRES; i++)
        if (fr_life[i])
            fr_life[i]--;
}

static void sprite(int x, int y, int frame, int big) {
    int bit = 4 << slot, h = big ? 42 : 21;
    x += VIEW_SPR_X - (big ? 24 : 12) - view_x;
    y -= view_y + (big ? 20 : 10);
    if (x < 0 || x >= 344 || y <= -h || y > VIEW_H - 21)
        return;
    if (y > VIEW_H - 2 - h)             /* never into the HUD */
        y = VIEW_H - 2 - h;
    pend[P_SPR_XY + 4 + slot * 2] = (u8)x;
    pend[P_SPR_XY + 5 + slot * 2] = (u8)(y + VIEW_SPR_Y);
    if (x >> 8)
        pend[P_SPR_MSB] |= bit;
    if (big)
        pend[P_SPR_BIG] |= bit;
    pend[P_SPR_EN] |= bit;
    pend[P_SPR_COL + slot] = 8;         /* orange */
    spr_fx[slot++] = (u8)(192 + frame);
}

void fx_draw(void) {
    int i;
    slot = 0;
    if (view_dark == 4) {
        pend[P_SPR_EN] = 0;
        return;
    }
    for (i = 0; fx_busy && i < N_BOOMS; i++)
        if (bo_age[i] && slot < fx_slots)
            sprite((s16)(bo_xl[i] | bo_xh[i] << 8), (s16)(bo_yl[i] | bo_yh[i] << 8),
                   (bo_age[i] - 1) / (bo_big[i] ? 3 : 2), bo_big[i]);
    for (i = 0; fx_burning && i < N_FIRES; i++) {
        int x = fr_xl[i] | fr_xh[i] << 8, y = fr_yl[i] | fr_yh[i] << 8, at = x - view_x + 64;
        if (!fr_life[i] || at < 0 || at >= 512)
            continue;
        if (slot < fx_slots)
            sprite(x, y - 8, 6 + ((g_tick >> 2 ^ i) & 1), 0);
        g_x = (s16)x;
        g_y = (s16)(y - 14);
        ov_smoke();
    }
    if (fx_busy) {
        ov_role = OV_LIGHT;
        dust_draw();
    }
    if (slot + 1 < fx_slots) {
        i = slot;
        sprite(flag_x, flag_y, 30, 0);
        if (slot > i) {
            sprite(flag_x, flag_y, 31, 0);
            pend[P_SPR_COL + i] = 0;
            pend[P_SPR_COL + i + 1] = 1;
            pend[P_SPR_MC] ^= 4 << i;
            disp_poke(FLAG_AT + 64 + 20 * 3 + 2, g_tick & 4 ? 0xFF : 0);
            disp_poke(FLAG_AT + 64 + 7 * 3 + 2, g_tick & 4 ? 0 : 0xFF);
        }
    }
    sprites_fx();
}

void fx_boom(u8 big) {
    u8 i = N_BOOMS, k = 0, a, best = 0;
    do {
        --i;
        a = bo_age[i] - 1;                  /* a free one (255), or the oldest */
        if (a >= best) {
            best = a;
            k = i;
        }
    } while (i);
    bo_xl[k] = (u8)g_x;
    bo_xh[k] = (u8)((u16)g_x >> 8);
    bo_yl[k] = (u8)g_y;
    bo_yh[k] = (u8)((u16)g_y >> 8);
    bo_big[k] = big;
    bo_age[k] = 1;
    fx_busy = 20;
    if (big)
        fx_shake(4);
}

void fx_fire(u8 life4) {
    u8 i = N_FIRES, k = 0, a, best = 255;
    do {
        --i;
        a = fr_life[i];                     /* the one that ends first */
        if (a <= best) {
            best = a;
            k = i;
        }
    } while (i);
    fr_xl[k] = (u8)g_x;
    fr_xh[k] = (u8)((u16)g_x >> 8);
    fr_yl[k] = (u8)g_y;
    fr_yh[k] = (u8)((u16)g_y >> 8);
    fr_life[k] = life4;
    if (fx_burning < life4)
        fx_burning = life4;
}

void fx_dust(void) {
    dust_new();
    if (fx_busy < 9)
        fx_busy = 9;
}

void fx_puff(u8 ticks) {
    puff_new(ticks);
    if (fx_busy < ticks)
        fx_busy = ticks;
}

void fx_shake(u8 ticks) {
    if (fx_shaking < ticks)
        fx_shaking = ticks;
}

s8 fx_shake_dy(void) {
    if (!fx_shaking)
        return 0;
    return (g_tick & 1) ? 2 : -2;
}

/* the river: one character of waves each tick. A row of waves repeats itself
 * every 4 px, so it goes round in its byte, and every other row the other way */
static void waves(void) {
    u8 c = (u8)(M8(MF_WATER) + ((u8)g_tick & 7)), y, v;
    if (c >= 116)
        return;
    for (y = 1; y < 8; y += 2) {
        v = disp_peek((u16)(FIELD_CHR + c * 8 + y));
        v = (u8)(y & 2 ? v << 2 | v >> 6 : v >> 2 | v << 6);
        disp_poke((u16)(FIELD_CHR + c * 8 + y), v);
    }
}

void fx_tick(void) {
    if (fx_shaking)
        --fx_shaking;
    if (fx_light & 3)                   /* the C64 sets the colour of the border */
        --fx_light;
    if (fx_busy) {
        --fx_busy;
        boom_age();
        dust_age();
    }
    if (fx_burning && !((u8)g_tick & 3)) {
        --fx_burning;
        fire_age();
    }
    if (!((u8)g_tick & 7))
        ov_phase = (ov_phase + 1) & 7;
    waves();
}

#define FRAMES_AT 0xF000u

void fx_start(void) {
    u16 i;
    for (i = 0; i < 512; ++i)
        disp_poke(FRAMES_AT + i, fx_frames[i]);
    for (i = 0; i < 32; ++i)
        disp_poke(FIELD_CHR + SMOKE_CHAR * 8 + i, fx_smoke[i]);
    for (i = 0; i < 128; ++i)
        disp_poke(FLAG_AT + i, fx_flag[i]);
    /* the pole stands 9 px beyond the runway (tools/mkmission.py checks it) */
    flag_x = (s16)M16(MF_HOME_X1) + 11 + 12;
    flag_y = ground_y((s16)M16(MF_HOME_X1) + 9) - 28 - 7 + 10;
    disp_poke(0xD025, 7);                   /* yellow, red */
    disp_poke(0xD026, 2);
    for (i = 0; i < N_FIRES; ++i)
        fr_life[i] = 0;
    for (i = 0; i < N_BOOMS; ++i)
        bo_age[i] = 0;
    fx_shaking = fx_busy = fx_burning = 0;
    ov_phase = 0;
    dust_start();
    ov_start();
}
