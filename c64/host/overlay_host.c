/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* overlay_host.c -- the reference of game/overlay.s and proj_draw() */

#include "../game/display.h"
#include "../game/ground.h"
#include "../game/overlay.h"
#include "../game/view.h"
#include "../game/weapons64.h"
#include "hw_host.h"

u8 ov_role, ov_phase;

static u16 screen;
static u8 stamp[OV_CHARS], own[OV_CHARS], now, last;
static int full;

void ov_start(void) {
    int i;
    for (i = 0; i < OV_CHARS; i++)
        stamp[i] = own[i] = 0;
    last = 0;
    now = 2;
}

void ov_begin(void) {
    int i;
    screen = host_back();
    if (now >= 250) {                       /* start again at low numbers */
        for (i = 0; i < OV_CHARS; i++)
            stamp[i] = stamp[i] < 240 ? 0 : stamp[i] - 240;
        pic_renumber_host();
        now = 250 - 240;
    }
    now++;
    full = 0;
}

int ov_before_host(void) {
    return now - 1;
}

int ov_alloc_host(int owner) {
    int n;
    for (n = 0; !full && n < OV_CHARS; n++) {
        int i = (last + 1 + n) % OV_CHARS;
        if (stamp[i] >= now - 1)
            continue;
        stamp[i] = now;
        if (own[i] & 0x80)                  /* a picture that nobody showed */
            man_broken_host(own[i] & 0x7F, (u8)(OV_CHAR + i));
        else if (own[i])
            pic_broken_host(own[i] - 1);
        own[i] = (u8)owner;
        last = (u8)i;
        return OV_CHAR + i;
    }
    full = 1;
    return -1;
}

void ov_own_host(u8 c, u8 owner) {
    own[c - OV_CHAR] = owner;
}

u8 ov_owner_host(u8 c) {
    return own[c - OV_CHAR];
}

void ov_use_host(u8 c) {
    stamp[c - OV_CHAR] = now;
}

/* returns the byte of the glyph, or 0 */
static u16 dot(void) {
    int x = g_x - (view_x & ~7), y = g_y - (view_y & ~7), i, shift;
    u16 cell, glyph;
    u8 c;
    if (x < 0 || x >= 312 || y < 0 || y >= 168)
        return 0;
    cell = (u16)(screen + (y >> 3) * 40 + (x >> 3));
    c = disp_peek(cell);
    if (c < OV_CHAR || own[c - OV_CHAR]) {
        int to = ov_alloc_host(0);
        if (to < 0)
            return 0;
        for (i = 0; i < 8; i++)
            disp_poke((u16)(FIELD_CHR + to * 8 + i), c ? disp_peek((u16)(FIELD_CHR + c * 8 + i)) : 0);
        disp_poke(cell, (u8)to);
        c = (u8)to;
    }
    glyph = (u16)(FIELD_CHR + c * 8 + (y & 7));
    shift = 6 - (x & 6);
    disp_poke(glyph, (u8)((disp_peek(glyph) & ~(3 << shift)) | ov_role << shift));
    return glyph;
}

void ov_dot(void) {
    dot();
}

int ov_dot_host(void) {
    return dot() != 0;
}

void ov_dot2(void) {
    u16 g = dot();
    int shift = 6 - ((g_x - (view_x & ~7)) & 6);
    if (g && (g & 7) < 7)
        disp_poke((u16)(g + 1), (u8)((disp_peek((u16)(g + 1)) & ~(3 << shift)) | ov_role << shift));
}

void ov_col(u8 n) {
    int i;
    for (i = 0; i <= n; i++) {
        ov_dot();
        if (i < n)
            g_y--;
    }
}

void ov_puff_host(u8 left) {
    int x = g_x - (view_x & ~7), y = g_y - (view_y & ~7);
    u16 at = (u16)(screen + (y >> 3) * 40 + (x >> 3));
    if (x >= 0 && x < 312 && y >= 0 && y < 168 && !disp_peek(at))
        disp_poke(at, (u8)(SMOKE_CHAR + 3 - (left >> 3)));
}

void ov_smoke(void) {
    static const u8 drift[6] = { 0, 0, 1, 1, 2, 3 }, level[6] = { 0, 0, 1, 1, 2, 3 };
    static const u8 wobble[8] = { 0, 0, 1, 1, 0, 1, 0, 0 };
    int x = g_x - (view_x & ~7) + 64, y = g_y - (view_y & ~7), k;
    if (x < 0 || x >= 512 || y < 0 || y >= 256)
        return;
    for (k = 0; k < 6; k++) {
        int c = (x >> 3) - 8 + drift[k] + wobble[(k - ov_phase) & 7], r = (y >> 3) - k;
        if (r >= 0 && r < 21 && c >= 0 && c < 39 && !disp_peek((u16)(screen + r * 40 + c)))
            disp_poke((u16)(screen + r * 40 + c), (u8)(SMOKE_CHAR + level[k]));
    }
}

/* the drawn pixels of a bomb: small steep, small flat, big steep, big flat */

void proj_draw(void) {
    int i, k;
    for (i = N_PROJ - 1; i >= 0; i--) {
        s16 x = PR_X(i), y = PR_Y(i);
        s8 vx = (s8)pr_vxh[i], vy = (s8)pr_vyh[i];
        if (!pr_type[i])
            continue;
        if (pr_type[i] != PR_BOMB) {
            ov_role = (u16)y >= pale_y ? OV_DARK : OV_LIGHT;
            g_x = x;
            g_y = y;
            if (pr_type[i] >= PR_ENEMY) {
                ov_dot2();                      /* theirs: thick dots */
                continue;
            }
            ov_dot();
            g_x -= vx >> 2;
            g_y -= vy >> 2;
            ov_dot();
        } else {
            int steep = vy >= (vx < 0 ? ~vx : vx), big = pr_kind[i] >= 1 && pr_kind[i] <= 3;
            ov_role = OV_DARK;
            g_x = x;
            g_y = y;
            if (steep) {
                ov_col(big ? 4 : 2);
                continue;
            }
            if (big) {
                for (k = -2; k <= 0; k += 2) {
                    g_x = x + k;
                    g_y = y;
                    ov_col(1);
                }
            } else {
                ov_dot();
            }
            g_x = x + 2;
            g_y = y;
            ov_dot();
        }
    }
}
