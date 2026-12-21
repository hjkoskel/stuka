/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 *
 * Walking soldiers in the spirit of do_infan() in Triplane Classic,
 * Copyright (C) 1996,1997,2009  Dodekaedron Software Creations Oy,
 * also licensed under the GNU GPL version 3 or later.
 */

#include <string.h>
#include "infantry.h"
#include "units.h"
#include "sprite.h"
#include "gfx.h"
#include "world.h"
#include "player.h"
#include "weapons.h"
#include "effects.h"
#include "fixmath.h"
#include "rng.h"
#include "config.h"
#include "aa.h"
#include "mission.h"
#include "game.h"
#include "audio.h"

Soldier soldiers[MAX_SOLDIERS];

#define IMG_STAND 0
#define IMG_WALK  1
#define IMG_RUN   2
#define IMG_AIM   3
#define IMG_DEAD  4
#define IMG_N     5

static Image8 *img[IMG_N][2];
static int img_px[IMG_N], img_py[IMG_N];
static int have_img = 0;

#define WALK_SPEED  90     /* 1/256 px per tick */
#define RUN_SPEED   230
#define RIFLE_RANGE 170    /* px */
#define RIFLE_ALT   130    /* px above the soldier */
#define RIFLE_MUZZLE 7     /* px per tick */
#define POINTS_SOLDIER 2

int infantry_init(void) {
    static const char *names[IMG_N] = { "inf_stand", "inf_walk", "inf_run", "inf_aim", "inf_dead" };
    int i;
    infantry_free();
    for (i = 0; i < IMG_N; i++) {
        Sprite *s = sprite_get(names[i]);
        if (!s)
            return 0;
        img[i][0] = image8_copy(s->img);
        img[i][1] = image8_flip_h(s->img);
        img_px[i] = s->px;
        img_py[i] = s->py;
    }
    have_img = 1;
    return 1;
}

void infantry_free(void) {
    int i;
    if (!have_img)
        return;
    for (i = 0; i < IMG_N; i++) {
        image8_free(img[i][0]);
        image8_free(img[i][1]);
    }
    have_img = 0;
}

void infantry_clear(void) {
    memset(soldiers, 0, sizeof(soldiers));
}

int infantry_spawn(int x, int role, int gun, int post) {
    int i;
    for (i = 0; i < MAX_SOLDIERS; i++) {
        Soldier *s = &soldiers[i];
        if (s->active)
            continue;
        memset(s, 0, sizeof(*s));
        s->active = 1;
        s->state = SS_IDLE;
        s->role = (u8)role;
        s->dir = (s8)(rng_range(2) ? 1 : -1);
        s->x = x;
        s->fx = TO_FX(x);
        s->y = world_surface_y(x) + 1;
        s->home_x = x;
        s->gun = gun;
        s->post = post;
        s->timer = rng_range(60);
        s->cooldown = 30 + rng_range(60);
        return i;
    }
    return -1;
}

void infantry_squad(int x, int count, int spacing) {
    int i;
    for (i = 0; i < count; i++)
        infantry_spawn(x + i * spacing - (count - 1) * spacing / 2 + rng_range(5) - 2, ROLE_RIFLE, -1, 0);
}

void infantry_crew_gun(int gun) {
    const Unit *u = &units[gun];
    const UnitType *t = &unit_types[u->type];
    int i, hw = t->img[0]->w / 2;
    for (i = 0; i < t->crew; i++) {
        /* crew stand beside the mount, alternating sides */
        int post = (i & 1) ? hw + 2 + (i / 2) * 5 : -hw - 2 - (i / 2) * 5;
        infantry_spawn(u->x + post, ROLE_CREW, gun, post);
    }
}

/* ---------------------------------------------------------------- state */

static int gun_alive(const Soldier *s) {
    return s->gun >= 0 && units[s->gun].active && units[s->gun].alive;
}

static void start_panic(Soldier *s, int ticks) {
    if (s->state == SS_DEAD)
        return;
    if (s->state != SS_PANIC)
        s->panic = ticks;
    else
        s->panic = MAX(s->panic, ticks);
    s->state = SS_PANIC;
    /* run away from the aircraft */
    if (player.state != PS_DEAD)
        s->dir = (s8)(FX_INT(player.fl.x) > s->x ? -1 : 1);
}

void infantry_kill(int i, int by_player) {
    Soldier *s;
    if (i < 0 || i >= MAX_SOLDIERS)
        return;
    s = &soldiers[i];
    if (!s->active || s->state == SS_DEAD)
        return;
    s->state = SS_DEAD;
    audio_play(SND_DIE, s->x, s->y - 4);
    s->timer = 0;
    fx_dust(TO_FX(s->x), TO_FX(s->y - 3), 2);
    if (by_player) {
        player.score += POINTS_SOLDIER;
        game.soldiers_killed++;
        mission_alarm();
    }
}

int infantry_at(int x, int y) {
    int i;
    for (i = 0; i < MAX_SOLDIERS; i++) {
        const Soldier *s = &soldiers[i];
        if (!s->active || s->state == SS_DEAD)
            continue;
        if (x >= s->x - 2 && x <= s->x + 2 && y >= s->y - 8 && y <= s->y)
            return i;
    }
    return -1;
}

void infantry_blast(int x, int y, int radius) {
    int i;
    for (i = 0; i < MAX_SOLDIERS; i++) {
        Soldier *s = &soldiers[i];
        int d;
        if (!s->active || s->state == SS_DEAD)
            continue;
        d = fx_dist(s->x - x, s->y - 4 - y);
        if (d <= radius + 2)
            infantry_kill(i, 1);
        else if (d <= radius * 4 + 20)
            start_panic(s, 60 + rng_range(60));
    }
}

int infantry_crew_ready(int gun) {
    int i, n = 0;
    for (i = 0; i < MAX_SOLDIERS; i++) {
        const Soldier *s = &soldiers[i];
        if (s->active && s->gun == gun && s->role == ROLE_CREW &&
            s->state != SS_DEAD && s->state != SS_PANIC && ABS(s->x - (units[gun].x + s->post)) <= 3)
            n++;
    }
    return n;
}

int infantry_alive(void) {
    int i, n = 0;
    for (i = 0; i < MAX_SOLDIERS; i++)
        if (soldiers[i].active && soldiers[i].state != SS_DEAD)
            n++;
    return n;
}

int infantry_panicking(void) {
    int i, n = 0;
    for (i = 0; i < MAX_SOLDIERS; i++)
        if (soldiers[i].active && soldiers[i].state == SS_PANIC)
            n++;
    return n;
}

/* ---------------------------------------------------------------- tick */

/* Move one step; returns 0 if the way is blocked by water or a steep bank. */
static int step(Soldier *s, int speed) {
    int nx = FX_INT(s->fx + s->dir * speed);
    if (nx < 2 || nx >= world.w - 2 || world_surface_type(nx + s->dir * 2) == SURF_WATER ||
        world_surface_y(nx) < world_surface_y(s->x) - 3)
        return 0;
    s->fx += s->dir * speed;
    return 1;
}

static void rifle_fire(Soldier *s) {
    const Flight *f = &player.fl;
    s32 mx = TO_FX(s->x + s->dir * 2), my = TO_FX(s->y - 7);
    s32 dx = f->x - mx, dy = f->y - my;
    int dist = fx_dist(FX_INT(dx), FX_INT(dy)), t, err;
    s32 a, tx, ty;

    /* lead the target, badly */
    t = dist / RIFLE_MUZZLE;
    tx = f->x + f->vx * t;
    ty = f->y + f->vy * t;
    err = 10 + f->speed / 300 + dist / 12;
    tx += TO_FX(rng_range(err * 2 + 1) - err);
    ty += TO_FX(rng_range(err * 2 + 1) - err);
    a = fx_atan2(-(ty - my), tx - mx);
    fire_bullet(mx, my, (fx_cos(a) * RIFLE_MUZZLE) >> 6, -((fx_sin(a) * RIFLE_MUZZLE) >> 6),
                OWNER_ENEMY, 1, 0, dist / RIFLE_MUZZLE + 6);
    fx_flash(mx, my);
    audio_play(SND_RIFLE, FX_INT(mx), FX_INT(my));
}

static void tick_soldier(Soldier *s) {
    const Flight *f = &player.fl;
    int alive_plane = player.state != PS_DEAD;
    int pdx = alive_plane ? FX_INT(f->x) - s->x : 9999;
    int palt = alive_plane ? s->y - FX_INT(f->y) : -1;

    s->timer++;
    if (s->state == SS_DEAD)
        return;
    if (s->role == ROLE_CREW && !gun_alive(s)) {
        /* the gun is gone: the crew become riflemen */
        s->role = ROLE_RIFLE;
        s->gun = -1;
        s->home_x = s->x;
    }

    /* the siren of a diving Stuka breaks nerves */
    if (alive_plane && s->state != SS_PANIC && player.siren > 64 && palt > 0 && ABS(pdx) < 220 &&
        flight_dive_angle(f) > 40 && rng_range(256) < player.siren / 14)
        start_panic(s, 90 + rng_range(90));

    switch (s->state) {
    case SS_PANIC:
        if (!step(s, RUN_SPEED))
            s->dir = (s8)-s->dir;
        if (--s->panic <= 0) {
            s->state = SS_WALK;
            s->home_x = s->role == ROLE_CREW ? s->home_x : s->x;
        }
        break;

    default:
        if (s->role == ROLE_CREW) {
            /* go back to the gun and serve it */
            int want = units[s->gun].x + s->post;
            if (ABS(want - s->x) > 1) {
                s->dir = (s8)(want > s->x ? 1 : -1);
                s->state = SS_WALK;
                if (!step(s, WALK_SPEED * 2))
                    s->state = SS_IDLE;
            } else {
                s->state = alive_plane && palt > 0 && ABS(pdx) < unit_types[units[s->gun].type].range ? SS_AIM : SS_IDLE;
                s->dir = (s8)(units[s->gun].x > s->x ? 1 : -1);
            }
            break;
        }
        /* rifleman: shoot at low aircraft, otherwise wander */
        if (alive_plane && aa_enabled && palt > 4 && palt < RIFLE_ALT && ABS(pdx) < RIFLE_RANGE) {
            s->state = SS_AIM;
            s->dir = (s8)(pdx > 0 ? 1 : -1);
            if (--s->cooldown <= 0) {
                rifle_fire(s);
                s->cooldown = 40 + rng_range(40);
            }
        } else if (s->state == SS_WALK) {
            if (!step(s, WALK_SPEED) || ABS(s->x - s->home_x) > 30 || rng_range(100) == 0)
                s->state = SS_IDLE;
        } else {
            s->state = SS_IDLE;
            if (rng_range(120) == 0) {
                s->state = SS_WALK;
                s->dir = (s8)(s->x > s->home_x + 10 ? -1 : s->x < s->home_x - 10 ? 1 : (rng_range(2) ? 1 : -1));
            }
        }
        break;
    }
    s->x = FX_INT(s->fx);
    s->y = world_surface_y(s->x) + 1;
}

void infantry_tick(void) {
    int i;
    for (i = 0; i < MAX_SOLDIERS; i++)
        if (soldiers[i].active)
            tick_soldier(&soldiers[i]);
}

void infantry_draw(int cam_x, int cam_y) {
    int i;
    if (!have_img)
        return;
    for (i = 0; i < MAX_SOLDIERS; i++) {
        const Soldier *s = &soldiers[i];
        int k, f, sx, sy;
        if (!s->active)
            continue;
        switch (s->state) {
        case SS_DEAD:
            k = IMG_DEAD;
            break;
        case SS_AIM:
            k = IMG_AIM;
            break;
        case SS_PANIC:
            k = (s->timer & 4) ? IMG_RUN : IMG_WALK;
            break;
        case SS_WALK:
            k = (s->timer & 8) ? IMG_WALK : IMG_STAND;
            break;
        default:
            k = IMG_STAND;
            break;
        }
        f = s->dir < 0 ? 1 : 0;
        sx = s->x - (f ? img[k][1]->w - 1 - img_px[k] : img_px[k]) - cam_x;
        sy = s->y - img_py[k] - cam_y;
        if (sx < -10 || sx > VIEW_W + 10 || sy < -10 || sy > VIEW_H)
            continue;
        gfx_blit(img[k][f], sx, sy);
    }
}
