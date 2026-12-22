/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* camera.c -- see camera.h. The position is kept in quarter pixels. */

#include "../game/camera.h"
#include "../game/flight64.h"
#include "../game/ground.h"
#include "../game/player64.h"
#include "tables.h"
#include "../game/view.h"
#include "../game/weapons64.h"

s16 cam_x, cam_y;
static u16 cam_x4;
static s16 cam_y4;
static s16 tx, ty;              /* where it wants to be */
static s16 right_end;           /* the last tx */
u8 cam_bomb;
static u8 hold;
static s16 hit_x, hit_y;

void camera_start(void) {
    cam_bomb = NONE;
    hold = 0;
    right_end = (s16)(world_w - VIEW_W - 8);
}

void camera_impact(void) {
    cam_bomb = NONE;
    hold = 33;                  /* 1.3 s */
    hit_x = g_x;
    hit_y = g_y;
}

static void follow_player(void) {
    s16 gy, d;
    s16 ahead = (fl_vx >> 4) + (fl_vx >> 7);    /* where it is in 0.7 s */

    tx = fl_x + ahead - VIEW_W / 2;
    ty = fl_y + (fl_vy >> 6) + (fl_vy >> 7);
    if (!fl_ground && pl_dive > 20) {
        /* in a dive the target matters more than the sky */
        d = VIEW_H / 2 - (pl_dive - 20);
        ty -= d < 26 ? 26 : d;
    } else {
        ty -= VIEW_H / 2;
        /* low: keep the ground in view, but the aircraft too */
        gy = ground_y(fl_x + ahead) - VIEW_H + 16;
        if (gy > ty) {
            d = fl_y - 28;
            ty = gy < d ? gy : d;
        }
    }
}

void camera_tick(u8 snap) {
    s16 d;
    u8 near = 0;

    if (cam_bomb != NONE) {
        /* where the bomb is in 0.3 s, two thirds down the view */
        near = 1;
        tx = PR_X(cam_bomb) + (PR_VX(cam_bomb) >> 5) - VIEW_W / 2;
        ty = PR_Y(cam_bomb) + (PR_VY(cam_bomb) >> 5) - VIEW_H * 2 / 3;
    } else if (hold) {
        --hold;
        tx = hit_x - VIEW_W / 2;
        ty = hit_y - VIEW_H * 2 / 3;
    } else {
        follow_player();
    }
    if (tx < 0)
        tx = 0;
    if (tx > right_end)
        tx = right_end;
    if (snap) {
        cam_x4 = (u16)tx << 2;
        cam_y4 = ty << 2;
    } else {
        d = (s16)(((u16)tx << 2) - cam_x4);
        cam_x4 += near ? d >> 2 : d >> 3;
        d = (ty << 2) - cam_y4;
        cam_y4 += near ? d >> 1 : (d >> 3) + (d >> 5);
    }
    cam_x = cam_x4 >> 2;

    /* only a strip of underground */
    d = ground_y(cam_x + VIEW_W / 2) + 44;
    if (d > 1024)
        d = 1024;
    d = (d - VIEW_H) << 2;
    if (cam_y4 > d)
        cam_y4 = d;
    if (cam_y4 < 0)
        cam_y4 = 0;
    cam_y = cam_y4 >> 2;
}
