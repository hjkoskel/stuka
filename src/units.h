/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* units.h -- ground units: structures, vehicles and trains.
   Unit types are read from data/units.txt. */

#ifndef STUKA_UNITS_H
#define STUKA_UNITS_H

#include "types.h"
#include "plat.h"

#define MAX_UNITS 256
#define MAX_UNIT_TYPES 48

#define SIDE_GERMAN 0
#define SIDE_SOVIET 1

#define UTAG_TARGET 0x0001

#define UK_STRUCTURE 0
#define UK_VEHICLE   1
#define UK_TRAIN     2
#define UK_GUN       3

#define AAW_MG    0
#define AAW_SHELL 1
#define AAW_FLAK  2

#define ARM_FRONT 0
#define ARM_TOP   1
#define ARM_REAR  2

/* movement modes */
#define ROUTE_NONE    0
#define ROUTE_ONEWAY  1    /* drive to the end of the route and stop */
#define ROUTE_PATROL  2    /* turn around at both ends */

typedef struct {
    char id[16];
    char sprite[16];
    char name[20];       /* as told to the player, e.g. "Panzer IV" */
    int kind;
    int hp;
    int armour[3];       /* front, top, rear */
    int points;
    int speed;           /* 1/256 px per tick */
    int wheeled;
    int naval;           /* boats: move only on water */
    int smoke_x;         /* smokestack position from the centre, px forward */
    int burn_ticks;
    int secondary;
    int smoke;
    char flies[16];      /* parked aircraft: the fighter it takes off as */
    /* a tank's or anti-tank gun's main gun, against the other side's
       armed ground units: damage, penetration, range px, reload ticks */
    int fire_damage, fire_pen, fire_range, fire_reload;
    /* guns */
    int crew;
    int weapon;          /* AAW_* */
    int range, muzzle, rate, burst, reload, damage, burst_r, spread, traverse;
    int barrel, mount_x, mount_y;
    Image8 *img[2];      /* facing right, facing left */
    Image8 *anim[2];     /* second running-gear frame */
    Image8 *wreck[2];
    int px, py;          /* pivot: bottom centre */
} UnitType;

typedef struct {
    u8 active;
    u8 alive;
    u8 type;
    u8 side;
    s8 dir;              /* +1 right, -1 left */
    u8 mode;             /* ROUTE_* */
    u16 tag;
    s32 fx;              /* 24.8 x, for smooth movement */
    s32 x, y;            /* world px of the pivot (bottom centre) */
    int route_x0, route_x1;
    int leader;          /* train cars follow their locomotive, -1 = none */
    int offset;          /* px from the leader */
    int moving;
    int hp;
    int hit_flash;
    int timer;
    u8 hidden;           /* parked aircraft in the air as a fighter */
    u8 grounded;         /* parked aircraft kept down by a cratered runway */
    /* guns */
    s32 aim;             /* barrel angle */
    int cooldown;
    int burst_left;
    /* ground fighting */
    int foe;             /* the enemy unit it engages, -1 = none */
    u8 revealed;         /* a dug-in gun has given itself away by firing */
    int gun_timer;       /* ticks to the next round */
} Unit;

extern Unit units[MAX_UNITS];
extern UnitType unit_types[MAX_UNIT_TYPES];
extern int unit_type_count;

int  units_load_types(const char *path);   /* after sprites are loaded */
void units_free_types(void);
int  unit_type_find(const char *id);

void units_clear(void);
int  unit_spawn(const char *type, int x, int dir, int side, u16 tag);
void unit_route(int i, int x0, int x1, int mode);
void unit_link(int i, int leader);         /* couple a car to a train */
void units_tick(void);
void units_draw(int cam_x, int cam_y);

/* index of the unit occupying world pixel (x,y), or -1 */
int  unit_at(int x, int y);

/* A hit by a bullet or shell with penetration pen, travelling (vx, vy).
   Returns 1 if the unit was destroyed. */
/* a bullet or shell (24.8 velocity) hits unit i: UH_RICOCHET when the
   armour on the face it strikes stops it, UH_HIT, or UH_KILL */
#define UH_RICOCHET (-1)
#define UH_HIT       0
#define UH_KILL      1
int  unit_hit(int i, int dmg, int pen, s32 vx, s32 vy);
/* the face (ARM_*) a projectile with this velocity strikes */
int  unit_face(int i, s32 vx, s32 vy);
/* make a fresh unit a burnt-out wreck: scenery, never counted */
void unit_wreck(int i);
/* Explosive damage (bombs): reduced by top armour. */
int  unit_damage(int i, int dmg);
/* blast damage to all units in radius; returns number destroyed */
int  units_blast(int x, int y, int radius, int dmg);
extern int units_blast_hits;     /* units damaged by blasts, for bomb accuracy */
int  units_alive_with_tag(u16 tag);
/* nonzero while a ground gun does the damage: the player is not credited */
extern int units_ground_fire;

#endif
