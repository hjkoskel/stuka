/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* fighters.h -- fighters: AI pilots flying the same flight model as the
   player, after the AIM_* state machine of Triplane's do_ai(). Soviet
   fighters hunt the player; German escorts fly in formation with the
   player and engage the Soviet fighters. */

#ifndef STUKA_FIGHTERS_H
#define STUKA_FIGHTERS_H

#include "types.h"
#include "flight.h"

#define MAX_FIGHTERS 16

#define FS_TAKEOFF 0
#define FS_CLIMB   1
#define FS_CHASE   2
#define FS_EXTEND  3      /* break off after a pass, gain speed or height */
#define FS_LEAVE   4      /* out of ammunition: fly off the map */
#define FS_FALLING 5      /* shot down */
#define FS_ESCORT  6      /* German escort: in formation with the player */
#define FS_STRIKE  7      /* Il-2: attacking our ground units */

typedef struct {
    int active;
    int state;
    Flight fl;
    int hp;
    int ammo;            /* shots */
    int cooldown;
    int burst;           /* shots left in this burst */
    int timer;           /* ticks in the current state */
    int unit;            /* the parked unit it took off from, -1 */
    int evading;         /* pulling up away from the ground */
    int committed;       /* on an attack run: no more manoeuvring around the gunner */
    int pass_shots;      /* rounds fired on this pass */
    int in_cone;         /* ticks spent in the gunner's field of fire */
    int break_up;        /* broke off above the Stuka: climb clear */
    int hit_flash;
    int side;            /* SIDE_SOVIET or SIDE_GERMAN (units.h) */
    int target;          /* the enemy fighter it is after, -1 = the player */
    int slot;            /* escort: place in the formation */
    int orbit;           /* escort: circling direction while the player is down */
    int bombs;           /* Il-2: bombs left */
    int bomb_type;
    int release_cd;      /* Il-2: ticks to the next bomb of a pair */
    int gunner_cd;       /* Il-2: the rear gunner's next shot */
} Fighter;

extern Fighter fighters[MAX_FIGHTERS];
extern int fighters_enabled;   /* 0 = no scrambles or waves (tests) */

int  fighters_init(void);            /* after sprites and planes */
void fighters_free(void);
void fighters_clear(void);

int  fighter_spawn_ground(const char *plane, int x, int facing_left, int unit);
int  fighter_spawn_air(const char *plane, int x, int y, int facing_left, int state);
/* "TYPE COUNT left|right ALT" from a mission event */
void fighters_spawn_wave(const char *spec);
/* "TYPE COUNT": German escorts join the player from behind */
void fighters_escort_join(const char *spec);

void fighters_tick(void);
void fighters_draw(int cam_x, int cam_y);

/* living fighter of that side at a 24.8 point, or -1 */
int  fighter_at(s32 x, s32 y, int side);
void fighter_hit(int i, int damage);             /* by the player */
void fighter_hit_by(int i, int damage, int owner);   /* OWNER_* (weapons.h) */
int  fighters_alive(void);           /* Soviet, airborne and fighting */
int  escorts_alive(void);            /* German escorts in the air */

/* can a parked unit take off: is the runway ahead free of craters? */
int  fighters_runway_clear(int x, int dir);

#endif
