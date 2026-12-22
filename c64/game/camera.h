/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* camera.h -- the camera's rules (update_camera() in src/game.c) * C64: game/camera.s. Host: host/camera_host.c.
 */

#ifndef STUKA64_CAMERA_H
#define STUKA64_CAMERA_H

#include "types64.h"

extern s16 cam_x, cam_y;

/* the bomb camera: follows projectile cam_bomb (or NONE), then holds on
 * the impact */
extern u8 cam_bomb;
void camera_start(void);
void camera_impact(void);       /* at g_x, g_y */

void __fastcall__ camera_tick(u8 snap);

#endif
