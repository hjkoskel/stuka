/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 *
 * The flight model is adapted from model_planes() in Triplane Classic,
 * Copyright (C) 1996,1997,2009  Dodekaedron Software Creations Oy,
 * also licensed under the GNU GPL version 3 or later.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "flight.h"
#include "fixmath.h"
#include "world.h"
#include "palette.h"
#include "config.h"
#include "ini.h"

static PlaneDef defs[MAX_PLANE_DEFS];
static int ndefs = 0;

/* ---------------------------------------------------------------- data */

static void copy_str(char *dst, const char *src, size_t n) {
    strncpy(dst, src, n - 1);
    dst[n - 1] = 0;
}

/* "MG17, 2, 500" -> type and up to two integers */
static int split_weapon(const char *v, char *type, size_t tn, int *a, int *b) {
    char buf[64];
    char *comma;
    int vals[2] = { 0, 0 }, n;
    copy_str(buf, v, sizeof(buf));
    comma = strchr(buf, ',');
    if (comma) {
        *comma = 0;
        n = ini_ints(comma + 1, vals, 2);
    } else {
        n = 0;
    }
    copy_str(type, buf, tn);
    while (*type && type[strlen(type) - 1] == ' ')
        type[strlen(type) - 1] = 0;
    if (a)
        *a = vals[0];
    if (b)
        *b = vals[1];
    return n;
}

static void plane_handler(void *user, const char *section, const char *key, const char *value) {
    PlaneDef *d = NULL;
    int i;
    (void)user;

    for (i = 0; i < ndefs; i++)
        if (!strcmp(defs[i].id, section))
            d = &defs[i];
    if (!d) {
        if (ndefs >= MAX_PLANE_DEFS)
            return;
        d = &defs[ndefs++];
        memset(d, 0, sizeof(*d));
        copy_str(d->id, section, sizeof(d->id));
        d->ground_att = GROUND_ATT;
    }

#define INT_KEY(k) if (!strcmp(key, #k)) { d->k = atoi(value); return; }
    INT_KEY(power) INT_KEY(vprop) INT_KEY(mass) INT_KEY(cd) INT_KEY(cd_brake)
    INT_KEY(turn) INT_KEY(vstall) INT_KEY(vne) INT_KEY(fuel)
    INT_KEY(hp_airframe) INT_KEY(hp_engine) INT_KEY(siren)
    INT_KEY(points) INT_KEY(gun_damage) INT_KEY(rack) INT_KEY(ground_att)
#undef INT_KEY
    if (!strcmp(key, "tactic"))
        d->tactic = !strcmp(value, "boom") ? TACTIC_BOOM : !strcmp(value, "ground") ? TACTIC_GROUND : TACTIC_TURN;
    else if (!strcmp(key, "name"))
        copy_str(d->name, value, sizeof(d->name));
    else if (!strcmp(key, "sprite"))
        copy_str(d->sprite, value, sizeof(d->sprite));
    else if (!strcmp(key, "engine"))
        copy_str(d->engine, value, sizeof(d->engine));
    else if (!strcmp(key, "gun"))
        split_weapon(value, d->gun_type, sizeof(d->gun_type), &d->gun_count, &d->gun_ammo);
    else if (!strcmp(key, "gun2"))
        split_weapon(value, d->gun2_type, sizeof(d->gun2_type), &d->gun2_count, &d->gun2_ammo);
    else if (!strcmp(key, "rear"))
        split_weapon(value, d->rear_type, sizeof(d->rear_type), &d->rear_ammo, NULL);
    else if (!strcmp(key, "centre"))
        split_weapon(value, d->centre_bomb, sizeof(d->centre_bomb), NULL, NULL);
    else if (!strcmp(key, "wings"))
        split_weapon(value, d->wing_bomb, sizeof(d->wing_bomb), &d->wing_count, NULL);
}

int planes_load(const char *path) {
    ndefs = 0;
    if (!ini_load(path, plane_handler, NULL)) {
        fprintf(stderr, "stuka: cannot read %s\n", path);
        return 0;
    }
    return ndefs;
}

const char *const player_planes[N_PLAYER_PLANES] = {
    "ju87b2", "ju87g1", "ju87d5",
    "bf109e7", "bf109f4", "bf109g6", "bf109k4",
    "fw190a4", "fw190a8", "fw190f8", "fw190d9",
    "me262a1", "me262a2"
};
const char *const player_plane_notes[N_PLAYER_PLANES] = {
    "THE CLASSIC DIVE BOMBER, WITH ITS SIREN",
    "TANK HUNTER: NO BOMBS, TWO 3.7 CM CANNON",
    "FASTER AND TOUGHER, 20 MM WING CANNON",
    "1941 FIGHTER-BOMBER: AGILE, LIGHTLY BUILT",
    "THE CLEANEST BF 109: FAST AND NIMBLE",
    "THE WORKHORSE OF 1943-44, HEAVIER GUNS",
    "THE LAST BF 109: VERY FAST, A 30 MM GUN",
    "RADIAL ENGINE: RUGGED, HARD HITTING",
    "FOUR 20 MM CANNON, HEAVY AND TOUGH",
    "ARMOURED GROUND ATTACK: BOMBS AND CANNON",
    "THE LONG-NOSE DORA: FASTEST PISTON TYPE",
    "JET FIGHTER: FOUR 30 MM, SLOW TO SPEED UP",
    "JET BOMBER: TWO SC 250 AND TWO 30 MM GUNS"
};

int player_plane_index(const char *id) {
    int i;
    for (i = 0; i < N_PLAYER_PLANES; i++)
        if (id && !strcmp(id, player_planes[i]))
            return i;
    return -1;
}

const PlaneDef *plane_def(const char *id) {
    int i;
    for (i = 0; i < ndefs; i++)
        if (!strcmp(defs[i].id, id))
            return &defs[i];
    return ndefs ? &defs[0] : NULL;
}

/* ---------------------------------------------------------------- geometry */

/* contact points in the aircraft frame: x forward, y toward the belly */
#define NOSE_X   17
#define TAIL_X  -16
#define WHEEL_X   4
#define WHEEL_Y   7
#define TOP_Y    -5
#define GEAR_H    7          /* pivot height above the ground when parked */

void flight_local_to_world(const Flight *f, int lx, int ly, s32 *wx, s32 *wy) {
    s32 c = fx_cos(f->angle), s = fx_sin(f->angle);
    if (f->upside_down)
        ly = -ly;
    /* screen rotation: x' = x cos + y sin, y' = -x sin + y cos */
    *wx = f->x + ((lx * c + ly * s) >> 6);   /* Q14 -> 24.8 */
    *wy = f->y + ((-lx * s + ly * c) >> 6);
}

static int point_hits(const Flight *f, int lx, int ly, int *mat) {
    s32 wx, wy;
    flight_local_to_world(f, lx, ly, &wx, &wy);
    *mat = world_material(FX_INT(wx), FX_INT(wy));
    return *mat != MAT_AIR;
}

int flight_facing_left(const Flight *f) {
    if (f->on_ground)
        return f->upside_down;
    return fx_cos(f->angle) < 0;
}

s32 flight_mass(const Flight *f) {
    return f->def->mass + f->fuel / 1000 + f->extra_mass;
}

int flight_dive_angle(const Flight *f) {
    /* angle of the flight path below the horizon, in degrees */
    s32 elev = fx_atan2(fx_sin(f->angle), ABS(fx_cos(f->angle)));
    if (elev > ANG(180))
        elev -= ANG_FULL;
    return (int)(-elev / ANG_DEG);
}

int flight_altitude(const Flight *f) {
    return world_surface_y(FX_INT(f->x)) - FX_INT(f->y);
}

/* ---------------------------------------------------------------- init */

void flight_init_ground(Flight *f, const PlaneDef *def, int x, int facing_left) {
    memset(f, 0, sizeof(*f));
    f->def = def;
    f->x = TO_FX(x);
    f->y = TO_FX(world_surface_y(x) - GEAR_H);
    f->upside_down = facing_left;
    f->angle = facing_left ? ANG(180 - f->def->ground_att) : ANG(f->def->ground_att);
    f->on_ground = 1;
    f->fuel = def->fuel;
    f->power_q8 = 256;
    f->turn_q8 = 256;
    f->g_load = 256;
}

void flight_init_air(Flight *f, const PlaneDef *def, int x, int y, s32 angle, s32 speed) {
    memset(f, 0, sizeof(*f));
    f->def = def;
    f->x = TO_FX(x);
    f->y = TO_FX(y);
    f->angle = ang_norm(angle);
    f->upside_down = fx_cos(angle) < 0;
    f->speed = speed;
    f->throttle = 256;
    f->fuel = def->fuel;
    f->power_q8 = 256;
    f->turn_q8 = 256;
    f->g_load = 256;
}

void flight_flip(Flight *f) {
    if (f->on_ground) {
        /* turn around while standing still */
        if (f->speed < 60) {
            f->upside_down ^= 1;
            f->angle = f->upside_down ? ANG(180 - f->def->ground_att) : ANG(f->def->ground_att);
            f->speed = 0;
        }
        return;
    }
    if (f->roll_timer == 0) {
        f->upside_down ^= 1;
        f->roll_timer = 8;
    }
}

/* ---------------------------------------------------------------- forces */

static s32 thrust(const Flight *f) {
    s32 t;
    if (f->fuel <= 0 || f->power_q8 <= 0)
        return 0;
    t = f->def->power * f->throttle >> 8;
    t = t * f->power_q8 >> 8;
    /* propeller thrust fades with speed */
    t = t * MAX(0, f->def->vprop - f->speed) / f->def->vprop;
    return t;
}

static s32 drag(const Flight *f) {
    s32 cd = f->def->cd + (f->brakes ? f->def->cd_brake : 0);
    s32 v = f->speed;
    return ((v * v) >> 8) * cd >> 8;
}

static void burn_fuel(Flight *f) {
    if (f->fuel > 0)
        f->fuel -= 1 + (f->throttle >> 6);
    if (f->fuel < 0)
        f->fuel = 0;
}

/* ---------------------------------------------------------------- ground */

static int ground_step(Flight *f, int pitch, int wheel_brake) {
    s32 mass = flight_mass(f);
    int left = f->upside_down;
    int x8, att, events = 0;
    s32 friction = mass * 2 + (wheel_brake ? mass * 16 : 0);
    int vrot = f->def->vstall + 120;

    f->speed += (thrust(f) - drag(f) - friction) / mass;
    if (f->speed < 0)
        f->speed = 0;
    burn_fuel(f);

    /* the tail comes up as speed builds */
    att = f->def->ground_att * MAX(0, vrot - f->speed) / vrot;
    if (pitch > 0 && f->speed >= vrot) {
        f->on_ground = 0;
        f->angle = left ? ANG(180 - 7) : ANG(7);
        f->y -= TO_FX(2);
        f->g_load = 256;
        return FL_TOOKOFF;
    }
    f->angle = left ? ANG(180) - ANG(att) : ANG(att);

    f->vx = (left ? -f->speed : f->speed) >> SPEED_SHIFT;
    f->vy = 0;
    f->x += f->vx;
    x8 = FX_INT(f->x);
    if (x8 < 8 || x8 > world.w - 8) {
        f->x -= f->vx;
        f->speed = 0;
        x8 = FX_INT(f->x);
    }
    f->y = TO_FX(world_surface_y(x8) - GEAR_H);

    /* rolling into water, a crater, a tree or a steep bank */
    if (world_surface_type(x8) == SURF_WATER || world_material(x8, world_surface_y(x8)) == MAT_WATER)
        return FL_CRASH | FL_WATER;
    if (f->speed > 500 && ABS(world_slope(x8)) > 4)
        events |= FL_CRASH;
    {
        int mat;
        if (point_hits(f, NOSE_X, -1, &mat) || point_hits(f, NOSE_X - 4, 0, &mat))
            events |= FL_CRASH;
    }
    return events;
}

/* ---------------------------------------------------------------- air */

/* landing gear touched first and everything is within limits */
static int landing_ok(const Flight *f, int wheel_mat) {
    s32 pitch;
    int x8 = FX_INT(f->x);
    if (wheel_mat != MAT_SOLID)
        return 0;
    if (world_surface_type(x8) == SURF_WATER || ABS(world_slope(x8)) > 3)
        return 0;
    if (f->speed > 2700 || f->vy > TO_FX(2))
        return 0;
    if (!f->upside_down)
        pitch = ang_diff(f->angle, 0);
    else
        pitch = ang_diff(ANG(180), f->angle);
    return pitch > -ANG(8) && pitch < ANG(18);
}

int flight_step(Flight *f, int pitch, int wheel_brake) {
    s32 mass, rate = 0, auth, s, vcorner, vlift;
    int events = 0, mat_wheel, mat;
    const PlaneDef *d = f->def;

    if (f->roll_timer > 0)
        f->roll_timer--;

    if (f->on_ground) {
        f->g_load = 256;
        f->blackout = MAX(0, f->blackout - 6);
        f->last_turn = 0;
        return ground_step(f, pitch, wheel_brake);
    }

    mass = flight_mass(f);

    /* ---- controls */
    if (f->stalled)
        pitch = 0;

    vcorner = d->vstall + 900;
    auth = f->speed <= d->vstall ? 0 : MIN(256, (f->speed - d->vstall) * 256 / (vcorner - d->vstall));
    rate = d->turn * auth >> 8;
    rate = rate * (d->mass + 150) / (mass + 150);
    rate = rate * f->turn_q8 >> 8;
    /* The load the pilot feels along his spine, Q8: the part of gravity
       across the flight path (1 g level, 0 g straight down, -1 g
       inverted) plus the turn, positive when pulling. A dive with the
       stick still is nearly weightless; the pull-out is what hurts. */
    {
        s32 c = fx_cos(f->angle);
        s32 grav = (f->upside_down ? -c : c) >> 6;     /* Q14 -> Q8 */

        /* the turn itself is limited to 7 g either way: about 8 g in a
           level pull, as the airframe allows */
        if (f->speed > 0)
            rate = MIN(rate, (s32)(7 * 256) * 2009 / f->speed);
        if (pitch) {
            int dir = pitch > 0 ? 1 : -1;
            f->g_load = grav + dir * (f->speed * rate / 2009);
            if (f->upside_down)
                dir = -dir;
            f->angle = ang_norm(f->angle + dir * rate);
            f->last_turn = dir * rate;
            /* induced drag: turning bleeds energy */
            f->speed -= (f->speed * rate) >> 17;
        } else {
            f->last_turn = 0;
            f->g_load = grav;
        }
    }

    /* ---- blackout: only positive g drains blood from the head */
    if (f->g_load > 5 * 256)
        f->blackout = MIN(256, f->blackout + (f->g_load - 5 * 256) / 80 + 1);
    else
        f->blackout = MAX(0, f->blackout - 5);

    /* ---- stall: below stall speed the nose drops until speed returns */
    if (!f->stalled && f->speed < d->vstall) {
        f->stalled = 1;
        events |= FL_STALLED;
    }
    if (FX_INT(f->y) < 12 && !f->stalled) {
        f->stalled = 1;                /* too high: the engine runs out of air */
        events |= FL_STALLED;
    }
    if (f->stalled) {
        /* the nose falls through to a moderate dive until speed returns */
        s32 target = fx_cos(f->angle) < 0 ? ANG(180 + 35) : ANG(360 - 35);
        s32 diff = ang_diff(target, f->angle);
        s32 step = ANG(3);
        if (flight_dive_angle(f) < 35) {
            if (ABS(diff) < step)
                f->angle = target;
            else
                f->angle = ang_norm(f->angle + (diff > 0 ? step : -step));
        }
        if (f->speed > d->vstall + 250 && FX_INT(f->y) >= 12)
            f->stalled = 0;
    }

    /* ---- forces along the path */
    s = fx_sin(f->angle);
    f->speed -= (G_ACC * s) >> 14;
    f->speed += (thrust(f) - drag(f)) / mass;
    burn_fuel(f);
    if (f->speed < 0) {
        /* tail slide: flip the heading */
        f->speed = -f->speed;
        f->angle = ang_norm(f->angle + ANG(180));
        f->upside_down ^= 1;
    }

    /* ---- move */
    f->vx = (fx_cos(f->angle) * (f->speed >> SPEED_SHIFT)) >> 14;
    f->vy = -((s * (f->speed >> SPEED_SHIFT)) >> 14);
    /* lift deficit at low speed: the aircraft sinks (Triplane does the same) */
    vlift = d->vstall + 350;
    if (f->speed < vlift)
        f->vy += (vlift - f->speed) / 8;
    f->x += f->vx;
    f->y += f->vy;

    /* ---- world edges: turn back automatically */
    if ((FX_INT(f->x) < 40 && f->vx < 0) || (FX_INT(f->x) > world.w - 40 && f->vx > 0)) {
        f->angle = ang_norm(ANG(180) - f->angle);
        f->upside_down ^= 1;
        f->roll_timer = 8;
        events |= FL_EDGE;
    }
    if (f->y < 0)
        f->y = 0;

    /* ---- terrain contact */
    {
        int wheel = point_hits(f, WHEEL_X, WHEEL_Y, &mat_wheel);
        int tailw = point_hits(f, TAIL_X + 2, 3, &mat);
        int other = point_hits(f, NOSE_X, 0, &mat) || point_hits(f, TAIL_X, -1, &mat) ||
                    point_hits(f, 0, TOP_Y, &mat) || point_hits(f, NOSE_X - 4, 3, &mat);
        if (wheel || tailw || other) {
            if (!other && wheel && landing_ok(f, mat_wheel)) {
                f->on_ground = 1;
                f->stalled = 0;
                f->brakes = 0;
                f->speed = f->speed * 3 / 4;
                f->y = TO_FX(world_surface_y(FX_INT(f->x)) - GEAR_H);
                events |= FL_LANDED;
            } else if (!other && tailw && !wheel && f->vy < TO_FX(1) / 2 && landing_ok(f, mat)) {
                /* tail wheel touched first on a gentle approach: settle */
                f->y -= TO_FX(1);
            } else {
                events |= FL_CRASH;
                if (mat == MAT_WATER || mat_wheel == MAT_WATER)
                    events |= FL_WATER;
            }
        }
    }
    return events;
}

void flight_g_text(char *buf, s32 g_load) {
    s32 a = g_load < 0 ? -g_load : g_load;
    a = (a * 10 + 128) / 256;            /* tenths, rounded */
    sprintf(buf, "%s%d.%d", g_load < 0 && a ? "-" : "", (int)(a / 10), (int)(a % 10));
}
