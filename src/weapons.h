/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* weapons.h -- bullets, bombs and their ballistics */

#ifndef STUKA_WEAPONS_H
#define STUKA_WEAPONS_H

#include "types.h"

#define MAX_PROJ 512

#define PROJ_BULLET 1
#define PROJ_BOMB   2
#define PROJ_SHELL  3     /* enemy AA shell: no drop, bursts at the end of its fuse */

#define OWNER_PLAYER 0
#define OWNER_ENEMY  1
#define OWNER_ESCORT 2     /* German escort fighters: they hit Soviet fighters only */

/* A cannon shell (penetration 4 or more) loses one point of penetration
   every PEN_FADE ticks of flight, down to PEN_MIN. */
#define PEN_FADE 4
#define PEN_MIN  3

typedef struct {
    char id[8];
    int mass;          /* 10 kg units */
    int radius;        /* blast radius px */
    int damage;        /* at the centre */
    int crater;        /* crater radius px */
    int big;           /* sprite size class */
} BombType;

extern const BombType bomb_types[];
int bomb_type_find(const char *id);

typedef struct {
    u8 type;
    u8 owner;
    u8 kind;           /* bomb type index, or bullet damage */
    u8 pen;            /* bullet penetration (armour scale) */
    u8 burst;          /* shell burst radius px */
    s16 age, life;
    s32 x, y, vx, vy;  /* 24.8 */
    s32 release_dive;  /* dive angle at release, for scoring */
    s16 crutch;        /* ticks left on the bomb crutch (trapeze) */
    s32 cdx, cdy;      /* crutch swing per tick, 24.8 */
} Projectile;

extern Projectile proj[MAX_PROJ];

int  proj_penetration(const Projectile *p);

int  weapons_init(void);   /* after sprites */
void weapons_free(void);
void weapons_clear(void);
void weapons_tick(void);
void weapons_draw(int cam_x, int cam_y);

int  fire_bullet(s32 x, s32 y, s32 vx, s32 vy, int owner, int damage, int pen, int life);
/* returns the projectile index, or -1 */
/* An AA shell: bursts (radius px) on contact or when its fuse (ticks) runs out. */
int  fire_shell(s32 x, s32 y, s32 vx, s32 vy, int damage, int radius, int fuse);
int  drop_bomb(s32 x, s32 y, s32 vx, s32 vy, int type, int owner, int dive);

/* Put a released bomb on the crutch: for 'ticks' ticks it is carried
   (dx, dy) per tick away from the fuselage, clear of the propeller. */
void bomb_crutch(int index, s32 dx, s32 dy, int ticks);

/* Simulate a bullet or shell like bullet_tick (life ticks, penetration
   pen at the muzzle). Returns the unit it would hit, -1 for the ground
   or water, or -2 if it burns out in the air first; *ix, *iy is
   where it stops (world px) and *pen_left its penetration there. */
int  predict_shot(s32 x, s32 y, s32 vx, s32 vy, int life, int pen, int *ix, int *iy, int *pen_left);

/* Simulate a bomb from (x,y,vx,vy) and return where it lands (world px). */
void predict_impact(s32 x, s32 y, s32 vx, s32 vy, int *ix, int *iy);

#endif
