/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* player64.h -- the player's aircraft: controls, automatic pull-out,
 * overspeed, warnings, sprites (src/player.c on the PC) */

#ifndef STUKA64_PLAYER64_H
#define STUKA64_PLAYER64_H

#include "types64.h"

#define WARN_PULLUP    0x01
#define WARN_OVERSPEED 0x02
#define WARN_STALL     0x04
#define WARN_FUEL      0x08
#define WARN_BRAKE     0x10
#define WARN_PROP      0x20     /* past vertical, brakes out: the crutch would hit the propeller */

extern u8 pl_dead;              /* 0, or ticks since the crash */
extern u8 pl_airframe, pl_engine;       /* hit points */
extern u8 pl_gunner;            /* his health, 0-100 */
extern u8 pl_leak, pl_controls; /* fuel per tick; damaged controls */
extern u8 pl_fire;              /* 0, or 1 + how much of it a dive has blown out */
extern u8 pl_lost;              /* aircraft */
extern u16 pl_hits;             /* taken */
extern u16 pl_score;
extern u8 pl_bombs, pl_bomb_hits; /* dropped, on target */
extern u8 pl_autopull;          /* the automatic pull-out is flying */
extern u8 pl_warn;
extern s8 pl_dive;              /* degrees; kept for the camera and HUD */

void player_start(void);        /* on the home runway */
void player_tick(void);
void __fastcall__ engine_damage(u8 amount);
void __fastcall__ airframe_damage(u8 amount);
void __fastcall__ player_hit(u8 amount);     /* a bullet or a fragment: something breaks */
void player_draw(void);         /* after view_draw() */

/* asm (host: view_host.c): sprite frames in the RAM under I/O */
extern u8 spr_frame, spr_flip;  /* arguments of sprite_player() */
void sprites_start(void);
void sprite_player(void);       /* pointers for the back buffer */

#endif
