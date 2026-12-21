/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * flight.h -- aircraft definitions and the flight model.
 *
 * The model follows Triplane's model_planes(): the aircraft has a scalar
 * speed along its heading angle. Gravity acts along the flight path,
 * the engine pushes, drag pulls. Added for Stuka: quadratic drag, dive
 * brakes, never-exceed speed, g-load and blackout.
 */

#ifndef STUKA_FLIGHT_H
#define STUKA_FLIGHT_H

#include "types.h"

#define MAX_PLANE_DEFS 32
#define GROUND_ATT 11        /* nose-up degrees when standing on the tail wheel */

/* gravity along the path, speed units per tick */
#define G_ACC 60
/* world movement per tick in 24.8 units is speed >> SPEED_SHIFT */
#define SPEED_SHIFT 2
/* bomb / projectile gravity, consistent with G_ACC */
#define G_FALL (G_ACC >> SPEED_SHIFT)

typedef struct {
    char id[16];
    char name[32];
    char sprite[16];
    char engine[12];       /* its sound: jumo211, db605, bmw801, jumo004 ...
                              (audio.c); empty = jumo211 */
    s32 power, vprop, mass, cd, cd_brake, turn, vstall, vne, fuel;
    s32 hp_airframe, hp_engine;
    int siren;
    char gun_type[8];
    int gun_count, gun_ammo;
    char gun2_type[8];     /* a second group of guns, fired with the first */
    int gun2_count, gun2_ammo;
    int rack;              /* bombs on an ETC rack: no crutch (fighters) */
    int ground_att;        /* nose-up degrees standing on the ground:
                              GROUND_ATT on a tail wheel, 0 on a nose wheel */
    char rear_type[8];
    int rear_ammo;
    char centre_bomb[8];
    char wing_bomb[8];
    int wing_count;
    /* enemy fighters */
    int points;            /* score for shooting one down */
    int tactic;            /* TACTIC_* */
    int gun_damage;        /* per bullet */
} PlaneDef;

#define TACTIC_TURN 0      /* stays in a turning fight */
#define TACTIC_BOOM 1      /* dives through, zooms back up above the target */
#define TACTIC_GROUND 2    /* ground attack (Il-2): our ground units, not the player */

int             planes_load(const char *path);
const PlaneDef *plane_def(const char *id);

/* the aircraft the player can fly, in the order the dialogs offer them,
   with a line on each */
#define N_PLAYER_PLANES 13
extern const char *const player_planes[N_PLAYER_PLANES];
extern const char *const player_plane_notes[N_PLAYER_PLANES];
int player_plane_index(const char *id);    /* -1 if not one of them */

/* events returned by flight_step */
#define FL_LANDED   0x01
#define FL_TOOKOFF  0x02
#define FL_CRASH    0x04
#define FL_WATER    0x08
#define FL_EDGE     0x10
#define FL_STALLED  0x20

typedef struct {
    const PlaneDef *def;
    s32 x, y;              /* 24.8 world position */
    s32 angle;             /* heading, 1/256 degree */
    s32 speed;
    s32 vx, vy;            /* 24.8 per tick, screen y down */
    s32 throttle;          /* 0..256 */
    s32 fuel;
    s32 extra_mass;        /* ordnance and ammunition */
    s32 power_q8;          /* engine condition, 256 = full */
    s32 turn_q8;           /* control condition, 256 = full */
    s32 g_load;            /* Q8, 256 = 1 g, felt by the pilot; negative pushing over */
    s32 blackout;          /* 0..256 */
    s32 last_turn;         /* signed turn applied last tick */
    int upside_down;       /* 1 = belly up relative to the angle */
    int brakes;            /* dive brakes out */
    int on_ground;
    int stalled;
    int roll_timer;        /* >0 while rolling over */
} Flight;

void flight_init_ground(Flight *f, const PlaneDef *def, int x, int facing_left);
void flight_init_air(Flight *f, const PlaneDef *def, int x, int y, s32 angle, s32 speed);

/* pitch: +1 pull, -1 push, 0 none (pilot relative). wheel_brake on ground. */
int  flight_step(Flight *f, int pitch, int wheel_brake);
void flight_flip(Flight *f);

s32  flight_mass(const Flight *f);
int  flight_dive_angle(const Flight *f);      /* degrees below horizon, <0 = climbing */
int  flight_altitude(const Flight *f);        /* world px above surface */
int  flight_facing_left(const Flight *f);
/* local offset (lx forward, ly toward belly) to world 24.8 coordinates */
void flight_local_to_world(const Flight *f, int lx, int ly, s32 *wx, s32 *wy);

/* the g load as text, "4.3" or "-1.2" */
void flight_g_text(char *buf, s32 g_load);

#endif
