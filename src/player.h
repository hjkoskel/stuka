/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* player.h -- the player's aircraft: controls, weapons, dive logic, damage */

#ifndef STUKA_PLAYER_H
#define STUKA_PLAYER_H

#include "types.h"
#include "flight.h"
#include "plat.h"
#include "sprite.h"

/* warning bits for the HUD */
#define WARN_PULLUP    0x01
#define WARN_OVERSPEED 0x02
#define WARN_STALL     0x04
#define WARN_FUEL      0x08
#define WARN_PROP      0x10
#define WARN_EDGE      0x20
#define WARN_FIRE      0x40
#define WARN_LEAK      0x80
#define WARN_BRAKE     0x100   /* rolling fast after landing, not braking */

/* player states */
#define PS_FLYING  0
#define PS_DEAD    1

typedef struct {
    Flight fl;
    int state;
    int dead_timer;

    int hp_airframe, hp_engine;
    int gun_type;             /* GUN_* */
    int gun_ammo;             /* rounds */
    int gun_cooldown;
    int gun_side;
    int gun2_type;            /* a second group of guns, GUN_* or -1 */
    int gun2_ammo;
    int gun2_cooldown;
    int gun2_side;
    int centre_bomb;          /* bomb type index, -1 = none */
    int wing_bomb;            /* bomb type index */
    int wing_bombs;           /* remaining */

    int autopull;             /* auto pull-out enabled */
    int autopull_active;
    int pullout_alt;          /* px above ground */
    int siren;                /* 0..256 */
    int warn;
    int wheel_braking;        /* the wheel brakes are on and the aircraft rolls (sound) */
    int rearm_timer;
    int release_timer;        /* ticks since the last bomb release */
    int crutch_bomb;          /* bomb on the crutch, -1 = none */
    int smoke_timer;
    /* damage model */
    int fuel_leak;            /* extra fuel lost per tick */
    int fire;                 /* 1 = on fire */
    int fire_out;             /* ticks of fast diving towards putting it out */
    int controls_hit;
    int hp_gunner;            /* rear gunner, 0 = dead */
    int hits_taken;

    /* stats */
    int score;
    int bombs_dropped;
    int last_release_dive;
    int last_release_alt;

    /* sprites: [upside_down][brakes][bomb] + roll */
    RotSprite rot[2][2][4];   /* [upside_down][brakes][centre*2 + wings] */
    RotSprite roll;
    int have_sprites;
} Player;

extern Player player;

int  player_load_sprites(const PlaneDef *def);
void player_free_sprites(void);
void player_spawn_ground(const PlaneDef *def, int x, int facing_left);
void player_spawn_air(const PlaneDef *def, int x, int y, s32 angle, s32 speed);
void player_rearm(void);

/* the guns (player_gun_types[], by GUN_*) */
#define GUN_MG17   0
#define GUN_BK37   1
#define GUN_MG151  2
#define GUN_MG131  3
#define GUN_MGFF   4
#define GUN_MK108  5
#define N_GUN_TYPES 6
typedef struct {
    const char *name;         /* as planes.txt names it */
    const char *label;        /* on the panel, alone ("MG", "20MM") */
    const char *short_label;  /* on the panel, next to a second group */
    int damage, pen;          /* per hit; pen: see data/units.txt */
    int cooldown;             /* ticks between rounds */
    int use;                  /* rounds one tracer stands for */
    int speed;                /* muzzle speed, px per tick (x 1/64) */
    int life;                 /* ticks */
    int mx, my0, my1;         /* muzzle: px forward, px down (alternating sides) */
    int sound_every;          /* 1 = every round, 2 = every other */
} GunType;
extern const GunType player_gun_types[N_GUN_TYPES];
int gun_type_find(const char *name);         /* GUN_*, -1 = none */
void player_tick(const InputState *in);
void player_draw(int cam_x, int cam_y);
void player_damage(int amount, int engine_part);
/* the key bound to push, which works the wheel brakes on the ground */
const char *player_brake_key(void);
/* the name of the key bound to a game action (ACT_*); key_name() keeps
   it in one buffer, so copy it before asking for another */
const char *player_key(u32 act);
/* a hit by enemy fire: the damage goes to a random part of the aircraft */
void player_hit(int amount);
/* where and how the next BK 3.7 shell leaves the muzzle (24.8) */
void player_cannon_shot(s32 *x, s32 *y, s32 *vx, s32 *vy);
int  player_cannon_life(void);   /* ticks before a shell burns out */
void player_destroy(int water);

#endif
