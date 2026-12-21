/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "units.h"
#include "sprite.h"
#include "gfx.h"
#include "palette.h"
#include "world.h"
#include "effects.h"
#include "rng.h"
#include "fixmath.h"
#include "config.h"
#include "ini.h"
#include "game.h"

Unit units[MAX_UNITS];
UnitType unit_types[MAX_UNIT_TYPES];
int unit_type_count = 0;
int units_blast_hits = 0;
int units_ground_fire = 0;

/* running gear colours swapped for the second animation frame */
#define TRACK_A (PAL_METAL + 5)
#define TRACK_B (PAL_METAL + 7)

/* ---------------------------------------------------------------- types */

static void type_handler(void *user, const char *section, const char *key, const char *value) {
    UnitType *t = NULL;
    int i;
    (void)user;

    for (i = 0; i < unit_type_count; i++)
        if (!strcmp(unit_types[i].id, section))
            t = &unit_types[i];
    if (!t) {
        if (unit_type_count >= MAX_UNIT_TYPES)
            return;
        t = &unit_types[unit_type_count++];
        memset(t, 0, sizeof(*t));
        strncpy(t->id, section, sizeof(t->id) - 1);
        strncpy(t->sprite, section, sizeof(t->sprite) - 1);
    }
    if (!strcmp(key, "kind")) {
        if (!strcmp(value, "vehicle"))
            t->kind = UK_VEHICLE;
        else if (!strcmp(value, "train"))
            t->kind = UK_TRAIN;
        else if (!strcmp(value, "gun"))
            t->kind = UK_GUN;
        else
            t->kind = UK_STRUCTURE;
    } else if (!strcmp(key, "sprite")) {
        strncpy(t->sprite, value, sizeof(t->sprite) - 1);
    } else if (!strcmp(key, "name")) {
        strncpy(t->name, value, sizeof(t->name) - 1);
    } else if (!strcmp(key, "armour")) {
        ini_ints(value, t->armour, 3);
    } else if (!strcmp(key, "hp")) {
        t->hp = atoi(value);
    } else if (!strcmp(key, "points")) {
        t->points = atoi(value);
    } else if (!strcmp(key, "speed")) {
        t->speed = atoi(value);
    } else if (!strcmp(key, "wheeled")) {
        t->wheeled = atoi(value);
    } else if (!strcmp(key, "naval")) {
        t->naval = atoi(value);
    } else if (!strcmp(key, "smoke_x")) {
        t->smoke_x = atoi(value);
    } else if (!strcmp(key, "burn")) {
        t->burn_ticks = atoi(value);
    } else if (!strcmp(key, "secondary")) {
        t->secondary = atoi(value);
    } else if (!strcmp(key, "smoke")) {
        t->smoke = atoi(value);
    } else if (!strcmp(key, "fire")) {
        int v[4] = { 0, 0, 0, 0 };
        ini_ints(value, v, 4);
        t->fire_damage = v[0];
        t->fire_pen = v[1];
        t->fire_range = v[2];
        t->fire_reload = v[3];
    } else if (!strcmp(key, "flies")) {
        strncpy(t->flies, value, sizeof(t->flies) - 1);
    } else if (!strcmp(key, "crew")) {
        t->crew = atoi(value);
    } else if (!strcmp(key, "weapon")) {
        t->weapon = !strcmp(value, "flak") ? AAW_FLAK : !strcmp(value, "shell") ? AAW_SHELL : AAW_MG;
    } else if (!strcmp(key, "range")) {
        t->range = atoi(value);
    } else if (!strcmp(key, "muzzle")) {
        t->muzzle = atoi(value);
    } else if (!strcmp(key, "rate")) {
        t->rate = atoi(value);
    } else if (!strcmp(key, "burst")) {
        t->burst = atoi(value);
    } else if (!strcmp(key, "reload")) {
        t->reload = atoi(value);
    } else if (!strcmp(key, "damage")) {
        t->damage = atoi(value);
    } else if (!strcmp(key, "burst_r")) {
        t->burst_r = atoi(value);
    } else if (!strcmp(key, "spread")) {
        t->spread = atoi(value);
    } else if (!strcmp(key, "traverse")) {
        t->traverse = atoi(value);
    } else if (!strcmp(key, "barrel")) {
        t->barrel = atoi(value);
    } else if (!strcmp(key, "mount")) {
        int m[2] = { 0, 0 };
        ini_ints(value, m, 2);
        t->mount_x = m[0];
        t->mount_y = m[1];
    }
}

/* Wreck image. Structures collapse to their lower part with a jagged
   top; vehicles keep their shape but are burnt out. */
static Image8 *make_wreck(const Image8 *src, int collapse) {
    Image8 *w = image8_copy(src);
    int x, y;
    int keep = src->h * 2 / 5;
    for (x = 0; x < w->w; x++) {
        int cut = collapse ? src->h - keep + (int)((x * 7919u + 13u) % 5u) - 2 : 0;
        for (y = 0; y < w->h; y++) {
            u8 *p = &w->pix[y * w->w + x];
            if (!*p)
                continue;
            if (y < cut)
                *p = 0;
            else
                *p = (u8)(((x + y) % 3) ? PAL_SCORCH + 2 + (x * 3 + y) % 5 : PAL_SMOKE + 6);
        }
    }
    return w;
}

static Image8 *make_anim(const Image8 *src) {
    Image8 *a = image8_copy(src);
    int i;
    for (i = 0; i < a->w * a->h; i++) {
        if (a->pix[i] == TRACK_A)
            a->pix[i] = TRACK_B;
        else if (a->pix[i] == TRACK_B)
            a->pix[i] = TRACK_A;
    }
    return a;
}

int units_load_types(const char *path) {
    int i, k, ok = 0;
    unit_type_count = 0;
    if (!ini_load(path, type_handler, NULL)) {
        fprintf(stderr, "stuka: cannot read %s\n", path);
        return 0;
    }
    for (i = 0; i < unit_type_count; i++) {
        UnitType *t = &unit_types[i];
        Sprite *s = sprite_get(t->sprite);
        if (!s)
            return 0;
        t->img[0] = image8_copy(s->img);
        t->img[1] = image8_flip_h(s->img);
        for (k = 0; k < 2; k++) {
            t->anim[k] = make_anim(t->img[k]);
            t->wreck[k] = make_wreck(t->img[k], t->kind == UK_STRUCTURE);
        }
        t->px = s->px;
        t->py = s->py;
        ok++;
    }
    return ok;
}

void units_free_types(void) {
    int i, k;
    for (i = 0; i < unit_type_count; i++)
        for (k = 0; k < 2; k++) {
            image8_free(unit_types[i].img[k]);
            image8_free(unit_types[i].anim[k]);
            image8_free(unit_types[i].wreck[k]);
        }
    unit_type_count = 0;
}

int unit_type_find(const char *id) {
    int i;
    for (i = 0; i < unit_type_count; i++)
        if (!strcmp(unit_types[i].id, id))
            return i;
    return -1;
}

/* ---------------------------------------------------------------- spawning */

void units_clear(void) {
    memset(units, 0, sizeof(units));
}

int unit_spawn(const char *type, int x, int dir, int side, u16 tag) {
    int t = unit_type_find(type), i;
    if (t < 0) {
        fprintf(stderr, "stuka: unknown unit type '%s'\n", type);
        return -1;
    }
    for (i = 0; i < MAX_UNITS; i++) {
        Unit *u = &units[i];
        if (u->active)
            continue;
        memset(u, 0, sizeof(*u));
        u->active = 1;
        u->alive = 1;
        u->type = (u8)t;
        u->side = (u8)side;
        u->dir = (s8)(dir < 0 ? -1 : 1);
        u->tag = tag;
        u->x = x;
        u->fx = TO_FX(x);
        u->y = world_surface_y(x) + 1;
        u->hp = unit_types[t].hp;
        u->leader = -1;
        u->timer = (i * 7) & 31;
        u->aim = ANG(60);
        u->burst_left = unit_types[t].burst;
        u->foe = -1;
        u->gun_timer = unit_types[t].fire_reload / 2 + (i * 13) % 20;
        return i;
    }
    return -1;
}

void unit_route(int i, int x0, int x1, int mode) {
    if (i < 0)
        return;
    units[i].route_x0 = MIN(x0, x1);
    units[i].route_x1 = MAX(x0, x1);
    units[i].mode = (u8)mode;
}

void unit_link(int i, int leader) {
    if (i < 0 || leader < 0)
        return;
    units[i].leader = leader;
    units[i].offset = units[i].x - units[leader].x;
    units[i].dir = units[leader].dir;
}

/* ---------------------------------------------------------------- movement */

static int half_width(const Unit *u) {
    return unit_types[u->type].img[0]->w / 2;
}

/* Is the way ahead blocked? 0 = free, 1 = terrain, 2 = another vehicle */
static int blocked(const Unit *u) {
    const UnitType *t = &unit_types[u->type];
    int hw = half_width(u), j;
    int front = u->x + u->dir * (hw + 2);
    /* height of the ground just ahead relative to under the centre:
       negative is a rise, positive a drop */
    int step = world_surface_y(front) - world_surface_y(u->x);

    if (t->naval)
        return world_surface_type(front) != SURF_WATER;
    if (world_surface_type(front) == SURF_WATER)
        return 1;
    if (t->kind == UK_TRAIN) {
        /* a crater in the track stops the train */
        if (ABS(step) > 2)
            return 1;
    } else if (t->wheeled ? ABS(step) > 4 : step < -9) {
        return 1;          /* trucks avoid craters; tanks cross all but deep ones */
    }

    if (t->kind != UK_VEHICLE)
        return 0;
    for (j = 0; j < MAX_UNITS; j++) {
        const Unit *o = &units[j];
        int gap;
        if (o == u || !o->active || !o->alive || unit_types[o->type].kind != UK_VEHICLE)
            continue;
        if (o->dir != u->dir)
            continue;                     /* oncoming traffic passes */
        gap = (o->x - u->x) * u->dir;
        if (gap > 0 && gap < hw + half_width(o) + 6)
            return 2;
    }
    return 0;
}

static void move_unit(Unit *u) {
    const UnitType *t = &unit_types[u->type];
    int sp = t->speed;

    u->moving = 0;
    if (u->mode == ROUTE_NONE || sp <= 0)
        return;

    if ((u->dir < 0 && u->x <= u->route_x0) || (u->dir > 0 && u->x >= u->route_x1)) {
        if (u->mode == ROUTE_PATROL) {
            u->dir = (s8)-u->dir;
        } else {
            u->mode = ROUTE_NONE;
            return;
        }
    }
    switch (blocked(u)) {
    case 1:
        /* a crater or the river: patrols turn back, others are stuck */
        if (u->mode == ROUTE_PATROL && t->kind == UK_VEHICLE)
            u->dir = (s8)-u->dir;
        return;
    case 2:
        return;
    default:
        break;
    }
    /* slower uphill */
    if (world_surface_y(u->x + u->dir * 4) < world_surface_y(u->x) - 1)
        sp /= 2;
    u->fx += u->dir * sp;
    u->moving = 1;
}

/* ---------------------------------------------------------------- ground fighting */

/* Tanks and anti-tank guns of the two sides fight each other: the nearest
   armed enemy unit in range. Only armed units are targets, so a mission
   without armed German units plays exactly as before. */
static int find_foe(int i) {
    const Unit *u = &units[i];
    const UnitType *t = &unit_types[u->type];
    int j, best = -1, best_d = t->fire_range + 1;
    for (j = 0; j < MAX_UNITS; j++) {
        const Unit *o = &units[j];
        int d;
        if (!o->active || !o->alive || o->hidden || o->side == u->side || !unit_types[o->type].fire_range)
            continue;
        d = ABS(o->x - u->x);
        /* a dug-in gun (a structure) is seen only when it fires, or close */
        if (unit_types[o->type].kind == UK_STRUCTURE && !o->revealed && d > 120)
            continue;
        if (d < best_d) {
            best = j;
            best_d = d;
        }
    }
    return best;
}

static void ground_fire(int i) {
    Unit *u = &units[i];
    const UnitType *t = &unit_types[u->type];
    const Unit *o;
    int dx, d, side, mx, my, chance;
    if (u->gun_timer > 0)
        u->gun_timer--;
    /* look for a target now and then, or when the old one is gone */
    if ((u->timer & 7) == 0 || (u->foe >= 0 && (!units[u->foe].alive || !units[u->foe].active)))
        u->foe = find_foe(i);
    if (u->foe < 0 || u->gun_timer > 0)
        return;
    o = &units[u->foe];
    dx = o->x - u->x;
    d = ABS(dx);
    if (d > t->fire_range) {
        u->foe = -1;
        return;
    }
    side = dx > 0 ? 1 : -1;
    mx = u->x + side * (t->img[0]->w / 2 + 2);
    my = u->y - t->img[0]->h + 3;
    fx_flash(TO_FX(mx), TO_FX(my));
    fx_smoke(TO_FX(mx), TO_FX(my), 2, 0);
    game_ground_gun(mx, my);
    u->revealed = 1;
    /* the nearer, the likelier a hit */
    chance = 75 - 45 * d / MAX(1, t->fire_range);
    if (unit_types[o->type].kind == UK_STRUCTURE)
        chance /= 2;                     /* a dug-in gun is a small target */
    if (rng_range(100) < chance) {
        const UnitType *ot = &unit_types[o->type];
        s32 hx = TO_FX(o->x - side * (ot->img[0]->w / 4)), hy = TO_FX(o->y - ot->img[0]->h / 2);
        units_ground_fire = 1;
        unit_hit(u->foe, t->fire_damage, t->fire_pen, side * TO_FX(20), 0);
        units_ground_fire = 0;
        fx_spark(hx, hy);
    } else {
        int mx2 = o->x + rng_range(41) - 20 - side * 6;
        fx_dust(TO_FX(mx2), TO_FX(world_surface_y(mx2) - 1), 3);
    }
    u->gun_timer = t->fire_reload + rng_range(t->fire_reload / 2 + 1);
}

void units_tick(void) {
    int i;
    for (i = 0; i < MAX_UNITS; i++) {
        Unit *u = &units[i];
        const UnitType *t;
        int sy;
        if (!u->active)
            continue;
        t = &unit_types[u->type];
        if (u->hit_flash > 0)
            u->hit_flash--;
        u->timer++;

        if (u->alive) {
            if (u->leader >= 0) {
                /* train car: coupled to the locomotive */
                const Unit *l = &units[u->leader];
                if (l->active && l->alive) {
                    u->fx = l->fx + TO_FX(u->offset);
                    u->dir = l->dir;
                    u->moving = l->moving;
                } else {
                    u->moving = 0;
                }
            } else if (t->kind != UK_STRUCTURE) {
                if (t->fire_range && u->foe >= 0)
                    u->moving = 0;       /* halts to fight */
                else
                    move_unit(u);
            }
            if (t->fire_range && !u->hidden)
                ground_fire(i);
        }
        u->x = FX_INT(u->fx);

        /* follow the ground; structures sink slowly into craters */
        sy = world_surface_y(u->x) + 1;
        if (t->kind == UK_STRUCTURE) {
            if (sy > u->y)
                u->y += 1;
        } else {
            u->y = sy;
        }

        if (!u->alive)
            continue;
        if (t->smoke && t->kind == UK_STRUCTURE) {
            /* a factory chimney smokes all the time */
            if ((u->timer % 9) == 0)
                fx_smoke(TO_FX(u->x + u->dir * t->smoke_x), TO_FX(u->y - t->img[0]->h - 1), 3, 1);
            continue;
        }
        if (!u->moving)
            continue;
        if (t->smoke && (u->timer % 6) == 0)
            fx_smoke(TO_FX(u->x + u->dir * (t->smoke_x ? t->smoke_x : half_width(u) - 6)),
                     TO_FX(u->y - t->img[0]->h - 1), 3, 0);
        else if (t->kind == UK_VEHICLE && !t->wheeled && (u->timer % 10) == 0)
            fx_dust(TO_FX(u->x - u->dir * half_width(u)), TO_FX(u->y - 2), 4);
    }
}

/* ---------------------------------------------------------------- drawing */

static const Image8 *unit_image(const Unit *u) {
    const UnitType *t = &unit_types[u->type];
    int f = u->dir < 0 ? 1 : 0;
    if (!u->alive)
        return t->wreck[f];
    if (u->moving && ((u->x / 3) & 1))
        return t->anim[f];
    return t->img[f];
}

void units_draw(int cam_x, int cam_y) {
    int i;
    for (i = 0; i < MAX_UNITS; i++) {
        Unit *u = &units[i];
        const UnitType *t;
        const Image8 *img;
        int sx, sy;
        if (!u->active || u->hidden)
            continue;
        t = &unit_types[u->type];
        img = unit_image(u);
        sx = u->x - t->px - cam_x;
        sy = u->y - t->py - cam_y;
        if (sx > VIEW_W || sx + img->w < 0 || sy > VIEW_H || sy + img->h < 0)
            continue;
        if (u->hit_flash & 1)
            gfx_blit_color(img, sx, sy, C_WHITE);
        else
            gfx_blit(img, sx, sy);
    }
}

int unit_at(int x, int y) {
    int i;
    for (i = 0; i < MAX_UNITS; i++) {
        Unit *u = &units[i];
        const UnitType *t;
        const Image8 *img;
        int lx, ly;
        if (!u->active || !u->alive || u->hidden)
            continue;
        t = &unit_types[u->type];
        img = t->img[u->dir < 0 ? 1 : 0];
        lx = x - (u->x - t->px);
        ly = y - (u->y - t->py);
        if (lx < 0 || ly < 0 || lx >= img->w || ly >= img->h)
            continue;
        if (img->pix[ly * img->w + lx])
            return i;
    }
    return -1;
}

/* ---------------------------------------------------------------- damage */

static void destroy_unit(int i) {
    Unit *u = &units[i];
    const UnitType *t = &unit_types[u->type];
    const Image8 *img = t->img[0];
    s32 cx = TO_FX(u->x), cy = TO_FX(u->y - img->h / 2);

    u->alive = 0;
    u->hp = 0;
    u->moving = 0;
    fx_explosion(cx, cy, 8 + img->w / 4);
    fx_debris(cx, cy, 10 + img->w / 2, 500,
              (u8)(t->kind == UK_STRUCTURE ? PAL_WOOD + 3 : PAL_SOV + 4));
    if (t->burn_ticks)
        fx_fire(TO_FX(u->x), TO_FX(u->y - 2), img->w * 2 / 3, t->burn_ticks);
    game_unit_destroyed(i);
    if (t->secondary)
        game_explosion(u->x, u->y - 4, t->secondary, t->secondary * 6, -1);
}

static int apply_damage(int i, int dmg) {
    Unit *u = &units[i];
    if (dmg <= 0)
        return 0;
    u->hp -= dmg;
    u->hit_flash = 4;
    if (u->hp <= 0) {
        destroy_unit(i);
        return 1;
    }
    return 0;
}

void unit_wreck(int i) {
    Unit *u = &units[i];
    u->alive = 0;
    u->hp = 0;
    u->moving = 0;
    u->tag = 0;
    /* some still smoulder */
    if (rng_range(2))
        fx_fire(TO_FX(u->x), TO_FX(u->y - 2), 2, 30000);
}

int unit_face(int i, s32 vx, s32 vy) {
    /* steeply from above, from behind, or the front */
    if (vy > ABS(vx))
        return ARM_TOP;
    if ((vx > 0) == (units[i].dir > 0))
        return ARM_REAR;
    return ARM_FRONT;
}

int unit_hit(int i, int dmg, int pen, s32 vx, s32 vy) {
    Unit *u;
    const UnitType *t;
    int side, arm;
    if (i < 0 || i >= MAX_UNITS)
        return UH_RICOCHET;
    u = &units[i];
    if (!u->active || !u->alive)
        return UH_RICOCHET;
    t = &unit_types[u->type];

    side = unit_face(i, vx, vy);
    arm = t->armour[side];

    if (pen <= arm) {
        s32 hx = TO_FX(u->x), hy = TO_FX(u->y - t->img[0]->h / 2);
        u->hit_flash = 2;
        if (pen >= 4) {
            /* a cannon shell glances off and whines away upwards */
            fx_ricochet(hx, hy, -vx / 3 + fx_rand(129) - 64, -ABS(vy) / 3 - TO_FX(2));
        } else {
            fx_spark(hx, hy);
        }
        return UH_RICOCHET;
    }
    /* penetrating the thin rear or top of an armoured vehicle reaches
       the engine and fuel */
    if (arm > 0 && side != ARM_FRONT)
        dmg = dmg * 3 / 2;
    return apply_damage(i, dmg) ? UH_KILL : UH_HIT;
}

int unit_damage(int i, int dmg) {
    Unit *u;
    if (i < 0 || i >= MAX_UNITS)
        return 0;
    u = &units[i];
    if (!u->active || !u->alive)
        return 0;
    return apply_damage(i, dmg * 2 / (2 + unit_types[u->type].armour[ARM_TOP]));
}

int units_blast(int x, int y, int radius, int dmg) {
    int i, kills = 0;
    for (i = 0; i < MAX_UNITS; i++) {
        Unit *u = &units[i];
        const UnitType *t;
        int cx, cy, d;
        if (!u->active || !u->alive || u->hidden)
            continue;
        t = &unit_types[u->type];
        /* distance to the nearest point of the unit's box */
        cx = CLAMP(x, u->x - t->px, u->x - t->px + t->img[0]->w);
        cy = CLAMP(y, u->y - t->py, u->y);
        d = fx_dist(x - cx, y - cy);
        if (d > radius)
            continue;
        if (u->side == SIDE_SOVIET)
            units_blast_hits++;
        if (unit_damage(i, dmg * (radius - d + 2) / (radius + 2)))
            kills++;
    }
    return kills;
}

int units_alive_with_tag(u16 tag) {
    int i, n = 0;
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && units[i].alive && (units[i].tag & tag))
            n++;
    return n;
}
