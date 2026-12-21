/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* infantry.h -- Soviet riflemen and AA gun crews. They walk, shoot at
   low-flying aircraft, and panic under the siren of a diving Stuka. */

#ifndef STUKA_INFANTRY_H
#define STUKA_INFANTRY_H

#include "types.h"

#define MAX_SOLDIERS 160

#define SS_IDLE  0
#define SS_WALK  1
#define SS_AIM   2
#define SS_PANIC 3
#define SS_DEAD  4

#define ROLE_RIFLE 0
#define ROLE_CREW  1

typedef struct {
    u8 active;
    u8 state;
    u8 role;
    s8 dir;
    s32 fx;              /* 24.8 */
    int x, y;            /* feet, world px */
    int home_x;
    int gun;             /* unit index of the crewed gun, -1 */
    int post;            /* crew position relative to the gun, px */
    int timer;
    int panic;           /* ticks of panic left */
    int cooldown;
} Soldier;

extern Soldier soldiers[MAX_SOLDIERS];

int  infantry_init(void);           /* after sprites are loaded */
void infantry_free(void);
void infantry_clear(void);

int  infantry_spawn(int x, int role, int gun, int post);
void infantry_squad(int x, int count, int spacing);
void infantry_crew_gun(int gun);    /* spawn the crew a gun type asks for */

void infantry_tick(void);
void infantry_draw(int cam_x, int cam_y);

int  infantry_at(int x, int y);     /* living soldier at world pixel, or -1 */
void infantry_kill(int i, int by_player);
/* explosion: kills within radius, scares within 4 radii */
void infantry_blast(int x, int y, int radius);
/* crew members able to serve the gun right now */
int  infantry_crew_ready(int gun);
int  infantry_alive(void);
int  infantry_panicking(void);

#endif
