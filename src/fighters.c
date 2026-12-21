/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 *
 * The AI follows the AIM_* modes of do_ai() in Triplane Classic,
 * Copyright (C) 1996,1997,2009  Dodekaedron Software Creations Oy,
 * also licensed under the GNU GPL version 3 or later: the AI flies with
 * the same controls as a player (pull, push, roll over), turns towards a
 * target angle, and pulls up when the ground comes close.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fighters.h"
#include "gunner.h"
#include "save.h"
#include "player.h"
#include "weapons.h"
#include "effects.h"
#include "units.h"
#include "world.h"
#include "mission.h"
#include "game.h"
#include "audio.h"
#include "sprite.h"
#include "gfx.h"
#include "palette.h"
#include "fixmath.h"
#include "config.h"
#include "rng.h"

Fighter fighters[MAX_FIGHTERS];
int fighters_enabled = 1;

#define MAX_FTYPES 16
static struct {
    const PlaneDef *def;
    RotSprite rot[2];          /* [upside_down] */
} ftypes[MAX_FTYPES];
static int nftypes = 0;

#define BULLET_SPEED   10      /* px per tick, relative to the fighter */
#define FIRE_RANGE     150     /* px */
#define BURST          10
#define SCRAMBLE_FIRST 150     /* ticks from the alarm to the first take-off */
#define SCRAMBLE_GAP   240     /* ticks between take-offs */
#define LOOKAHEAD      24      /* terrain avoidance, ticks */

#define ENGAGE_RANGE   380     /* px from the player: escorts go for a fighter */
#define ESCORT_LEASH   650     /* px from the player: escorts give up a chase */

static int scramble_timer = -1;
static int escort_joined = 0;      /* the mission's escort has joined */

/* ---------------------------------------------------------------- setup */

static int ftype(const PlaneDef *d) {
    int i;
    for (i = 0; i < nftypes; i++)
        if (ftypes[i].def == d)
            return i;
    return -1;
}

int fighters_init(void) {
    static const char *ids[] = { "i16", "yak1", "la5", "la7", "yak3", "il2",
                                 /* German fighters, as escorts */
                                 "bf109e7", "bf109f4", "bf109g6", "bf109k4",
                                 "fw190a4", "fw190a8", "fw190d9" };
    int i, k;
    fighters_free();
    for (i = 0; i < ARRAY_LEN(ids) && nftypes < MAX_FTYPES; i++) {
        const PlaneDef *d = plane_def(ids[i]);
        Sprite *s;
        if (!d || strcmp(d->id, ids[i]))
            continue;
        s = sprite_get(d->sprite);
        if (!s)
            return 0;
        ftypes[nftypes].def = d;
        {
            /* gear up, no bombs */
            Image8 *v = sprite_variant(s, TAG_BRAKE | TAG_BOMB | TAG_WINGBOMB);
            for (k = 0; k < 2; k++)
                rot_build(&ftypes[nftypes].rot[k], v, s->px, s->py, k, 256);
            image8_free(v);
        }
        nftypes++;
    }
    return 1;
}

void fighters_free(void) {
    int i;
    for (i = 0; i < nftypes; i++) {
        rot_free(&ftypes[i].rot[0]);
        rot_free(&ftypes[i].rot[1]);
    }
    nftypes = 0;
}

void fighters_clear(void) {
    memset(fighters, 0, sizeof(fighters));
    scramble_timer = -1;
    escort_joined = 0;
}

static Fighter *alloc_fighter(const char *plane) {
    const PlaneDef *d = plane_def(plane);
    int i;
    if (!d || strcmp(d->id, plane) || ftype(d) < 0) {
        fprintf(stderr, "stuka: '%s' is not a fighter\n", plane);
        return NULL;
    }
    for (i = 0; i < MAX_FIGHTERS; i++)
        if (!fighters[i].active) {
            Fighter *fi = &fighters[i];
            memset(fi, 0, sizeof(*fi));
            fi->active = 1;
            fi->hp = d->hp_airframe;
            fi->ammo = d->gun_count * d->gun_ammo / 8;
            fi->burst = BURST;
            fi->unit = -1;
            fi->side = SIDE_SOVIET;
            fi->target = -1;
            fi->bomb_type = d->wing_bomb[0] ? bomb_type_find(d->wing_bomb) : -1;
            fi->bombs = fi->bomb_type >= 0 ? d->wing_count : 0;
            return fi;
        }
    return NULL;
}

int fighter_spawn_ground(const char *plane, int x, int facing_left, int unit) {
    Fighter *fi = alloc_fighter(plane);
    if (!fi)
        return -1;
    flight_init_ground(&fi->fl, plane_def(plane), x, facing_left);
    fi->fl.throttle = 256;
    fi->state = FS_TAKEOFF;
    fi->unit = unit;
    return (int)(fi - fighters);
}

int fighter_spawn_air(const char *plane, int x, int y, int facing_left, int state) {
    Fighter *fi = alloc_fighter(plane);
    if (!fi)
        return -1;
    flight_init_air(&fi->fl, plane_def(plane), x, y, facing_left ? ANG(180) : 0, 2600);
    fi->fl.throttle = 256;
    fi->fl.upside_down = facing_left;     /* upright when flying left */
    /* a ground-attack aircraft goes for our troops, not the player */
    fi->state = state == FS_CHASE && fi->fl.def->tactic == TACTIC_GROUND ? FS_STRIKE : state;
    return (int)(fi - fighters);
}

void fighters_spawn_wave(const char *spec) {
    char type[16], side[8] = "right";
    int n = 1, alt = 300, i;
    if (!fighters_enabled || sscanf(spec, "%15s %d %7s %d", type, &n, side, &alt) < 1)
        return;
    for (i = 0; i < n; i++) {
        /* just out of sight on that side of the player, in a loose trail */
        int left = strcmp(side, "left") != 0;      /* from the right: fly left */
        int px = FX_INT(player.fl.x);
        int d = MAX(420, game.sim_view_w / 2 + 60); /* also on a wide view */
        int x = left ? px + d + i * 50 : px - d - i * 50;
        x = CLAMP(x, 140, world.w - 140);
        fighter_spawn_air(type, x, world_surface_y(x) - alt - i * 12, left, FS_CHASE);
    }
}

/* German escorts come up from behind the player and take their places
   in the formation, above and behind */
void fighters_escort_join(const char *spec) {
    char type[16], msg[64], *c;
    int n = 1, i, slot = 0;
    const Flight *p = &player.fl;
    int facing, px, py;
    if (!fighters_enabled || sscanf(spec, "%15s %d", type, &n) < 1 || !plane_def(type))
        return;
    facing = p->vx > 0 || (p->vx == 0 && fx_cos(p->angle) >= 0) ? 1 : -1;
    px = FX_INT(p->x);
    py = FX_INT(p->y);
    for (i = 0; i < MAX_FIGHTERS; i++)
        if (fighters[i].active && fighters[i].side == SIDE_GERMAN)
            slot++;
    for (i = 0; i < n; i++) {
        int d = MAX(420, game.sim_view_w / 2 + 60);
        int x = CLAMP(px - facing * (d + i * 40), 140, world.w - 140);
        int y = MAX(60, py - 50 - i * 14);
        int f = fighter_spawn_air(type, x, y, facing < 0, FS_ESCORT);
        if (f < 0)
            break;
        fighters[f].side = SIDE_GERMAN;
        fighters[f].slot = slot++;
        fighters[f].orbit = facing;
        fighters[f].fl.speed = 3200;          /* catching up */
    }
    sprintf(msg, "ESCORT JOINING: %d X %.20s", n, plane_def(type)->name);
    for (c = msg; *c; c++)
        if (*c >= 'a' && *c <= 'z')
            *c = (char)(*c - 'a' + 'A');
    game_message(msg, 90);
}

/* ---------------------------------------------------------------- damage */

static void destroyed(Fighter *fi) {
    if (fi->unit >= 0) {
        /* the parked target is gone for good */
        units[fi->unit].alive = 0;
        units[fi->unit].hp = 0;
    }
}

static void upcase(char *s) {
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z')
            *s = (char)(*s - 'a' + 'A');
}

/* damage from the player's guns (OWNER_PLAYER), an escort's or the
   enemy's: only the player's kills score */
void fighter_hit_by(int i, int damage, int owner) {
    Fighter *fi = &fighters[i];
    char msg[48];
    if (!fi->active || fi->state == FS_FALLING)
        return;
    fi->hp -= damage;
    fi->hit_flash = 3;
    fx_spark(fi->fl.x, fi->fl.y);
    if (fi->hp > 0)
        return;
    fi->state = FS_FALLING;
    fi->timer = 0;
    if (fi->side == SIDE_GERMAN) {
        sprintf(msg, "OUR %.20s IS DOWN", fi->fl.def->name);
        upcase(msg);
        game_message(msg, 60);
    } else if (owner == OWNER_ESCORT) {
        game.escort_kills++;
        sprintf(msg, "ESCORT GOT A %.20s", fi->fl.def->name);
        upcase(msg);
        game_message(msg, 60);
    } else if (player.state != PS_DEAD) {
        player.score += fi->fl.def->points;
        game.fighters_killed++;
        sprintf(msg, "%.20s SHOT DOWN", fi->fl.def->name);
        upcase(msg);
        game_message(msg, 60);
    }
    destroyed(fi);
    fx_explosion(fi->fl.x, fi->fl.y, 6);
    fx_debris(fi->fl.x, fi->fl.y, 10, 400, (u8)(fi->side == SIDE_GERMAN ? PAL_LW + 1 : PAL_SOV + 3));
}

void fighter_hit(int i, int damage) {
    fighter_hit_by(i, damage, OWNER_PLAYER);
}

int fighter_at(s32 x, s32 y, int side) {
    int i;
    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *fi = &fighters[i];
        const Flight *f = &fi->fl;
        s32 dx, dy, lx, ly;
        if (!fi->active || fi->state == FS_FALLING || fi->side != side)
            continue;
        dx = FX_INT(x - f->x);
        dy = FX_INT(y - f->y);
        if (ABS(dx) > 16 || ABS(dy) > 16)
            continue;
        lx = (dx * fx_cos(f->angle) - dy * fx_sin(f->angle)) >> 14;
        ly = (dx * fx_sin(f->angle) + dy * fx_cos(f->angle)) >> 14;
        if (lx >= -12 && lx <= 13 && ly >= -4 && ly <= 4)
            return i;
    }
    return -1;
}

static int count_alive(int side) {
    int i, n = 0;
    for (i = 0; i < MAX_FIGHTERS; i++)
        if (fighters[i].active && fighters[i].state != FS_FALLING && !fighters[i].fl.on_ground &&
            fighters[i].side == side)
            n++;
    return n;
}

int fighters_alive(void) {
    return count_alive(SIDE_SOVIET);
}

int escorts_alive(void) {
    return count_alive(SIDE_GERMAN);
}

/* ---------------------------------------------------------------- scramble */

int fighters_runway_clear(int x, int dir) {
    int y0 = world_surface_y(x), i;
    for (i = 0; i < 220; i += 2) {
        int xx = x + dir * i;
        if (xx < 8 || xx >= world.w - 8)
            return 0;
        if (ABS(world_surface_y(xx) - y0) > 2 || world_surface_type(xx) == SURF_WATER)
            return 0;
    }
    return 1;
}

/* after the alarm the parked fighters take off one at a time */
static void scramble_tick(void) {
    int i;
    if (!mission.alarm || !fighters_enabled)
        return;
    if (scramble_timer < 0)
        scramble_timer = SCRAMBLE_FIRST;
    if (--scramble_timer > 0)
        return;
    scramble_timer = SCRAMBLE_GAP;
    for (i = 0; i < MAX_UNITS; i++) {
        Unit *u = &units[i];
        const UnitType *t = &unit_types[u->type];
        if (!u->active || !u->alive || u->hidden || !t->flies[0])
            continue;
        if (!fighters_runway_clear(u->x, u->dir)) {
            u->grounded = 1;       /* cratered runway: it stays where it is */
            continue;
        }
        if (fighter_spawn_ground(t->flies, u->x, u->dir < 0, i) >= 0) {
            u->hidden = 1;
            game_message("A FIGHTER IS TAKING OFF", 45);
        }
        return;
    }
}

/* ---------------------------------------------------------------- AI */

/* pull or push to turn towards a heading, like ai_turnplus/minus */
static int steer(const Flight *f, s32 want) {
    s32 d = ang_diff(want, f->angle);
    int dir;
    /* inside half a tick's turn: hold, or the pilot saws the stick and
       bleeds speed in induced drag */
    if (ABS(d) < MAX(ANG(2), f->def->turn / 2))
        return 0;
    dir = d > 0 ? 1 : -1;
    return f->upside_down ? -dir : dir;
}

static s32 heading(const Flight *f, int climb_deg) {
    return fx_cos(f->angle) >= 0 ? ANG(climb_deg) : ang_norm(ANG(180) - ANG(climb_deg));
}

static void fire(Fighter *fi) {
    Flight *f = &fi->fl;
    /* the guns scatter a little */
    int spread = save.settings.difficulty == DIFF_EASY ? ANG(6) : ANG(4);
    s32 a = ang_norm(f->angle + rng_range(spread * 2 + 1) - spread);
    s32 mx, my, c = fx_cos(a), s = fx_sin(a);
    flight_local_to_world(f, 12, 0, &mx, &my);
    fire_bullet(mx, my, f->vx + ((c * BULLET_SPEED) >> 6), f->vy - ((s * BULLET_SPEED) >> 6),
                fi->side == SIDE_GERMAN ? OWNER_ESCORT : OWNER_ENEMY, f->def->gun_damage, 1, 20);
    fx_flash(mx, my);
    fi->ammo--;
    fi->pass_shots++;
    fi->cooldown = 3;
    if (--fi->burst <= 0) {
        fi->burst = BURST;
        fi->cooldown = 14;
    }
    if ((fi->ammo & 1) == 0)
        audio_play(SND_MG, FX_INT(f->x), FX_INT(f->y));
}

/* the aircraft a fighter is after: an enemy fighter, or the player
   (Soviet fighters); NULL when there is none */
static const Flight *target_flight(const Fighter *fi) {
    if (fi->target >= 0) {
        const Fighter *t = &fighters[fi->target];
        if (t->active && t->state != FS_FALLING && t->side != fi->side && !t->fl.on_ground)
            return &t->fl;
        return NULL;
    }
    if (fi->side == SIDE_SOVIET && player.state != PS_DEAD)
        return &player.fl;
    return NULL;
}

static int dist_to(const Flight *a, const Flight *b) {
    return fx_dist(FX_INT(b->x - a->x), FX_INT(b->y - a->y));
}

/* A Soviet pilot turns on an escort that is on his tail or close by,
   rather than the Stuka. Without escorts the target stays the player. */
static void soviet_pick(Fighter *fi) {
    int i, best = -1, best_d;
    best_d = player.state != PS_DEAD ? dist_to(&fi->fl, &player.fl) * 2 / 3 : 100000;
    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *e = &fighters[i];
        int d;
        if (!e->active || e->side != SIDE_GERMAN || e->state == FS_FALLING)
            continue;
        d = dist_to(&fi->fl, &e->fl);
        if ((e->target == (int)(fi - fighters) && d < 260) || d < 110) {
            if (d < best_d) {
                best = i;
                best_d = d;
            }
        }
    }
    if (best != fi->target) {
        fi->target = best;
        fi->committed = 0;
    }
}

/* the nearest Soviet fighter near the player, preferring one no other
   escort is already after; -1 = none */
static int escort_pick(const Fighter *fi) {
    int i, j, best = -1, best_d = 100000;
    const Flight *centre = player.state != PS_DEAD ? &player.fl : &fi->fl;
    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *t = &fighters[i];
        int d;
        if (!t->active || t->side != SIDE_SOVIET || t->state == FS_FALLING || t->fl.on_ground ||
            t->state == FS_LEAVE)
            continue;
        if (dist_to(centre, &t->fl) > ENGAGE_RANGE)
            continue;
        d = dist_to(&fi->fl, &t->fl);
        /* one on the player's tail comes first */
        if (t->target < 0 && player.state != PS_DEAD && dist_to(&player.fl, &t->fl) < 220)
            d -= 120;
        for (j = 0; j < MAX_FIGHTERS; j++)
            if (fighters[j].active && fighters[j].side == SIDE_GERMAN && &fighters[j] != fi &&
                fighters[j].target == i)
                d += 150;
        if (d < best_d) {
            best = i;
            best_d = d;
        }
    }
    return best;
}

/* the escort's place: above and behind the player, top cover over a
   dive; while the player is down, circling over where he is */
static void formation(Fighter *fi, int *pitch) {
    Flight *f = &fi->fl;
    const Flight *p = &player.fl;
    s32 ax, ay, want;
    int px = FX_INT(p->x), sx, sy, dist;
    if (player.state == PS_DEAD || p->on_ground) {
        if ((FX_INT(f->x) - px) * fi->orbit > 250)
            fi->orbit = -fi->orbit;
        sx = CLAMP(px + fi->orbit * 300, 140, world.w - 140);
        sy = world_ground_y(sx) - 260 - fi->slot * 20;
        want = fx_atan2(-(TO_FX(sy) - f->y), TO_FX(sx) - f->x);
        *pitch = steer(f, want);
        f->throttle = 200;
        return;
    }
    {
        int facing = p->vx > 0 || (p->vx == 0 && fx_cos(p->angle) >= 0) ? 1 : -1;
        int along, target_speed;
        sx = px - facing * (45 + 30 * fi->slot);
        sy = FX_INT(p->y) - 30 - 14 * fi->slot;
        sy = MIN(sy, world_ground_y(CLAMP(sx, 0, world.w - 1)) - 160);   /* top cover */
        sy = MAX(sy, 40);
        /* aim where the slot will be in a moment */
        ax = TO_FX(sx) + p->vx * 12;
        ay = TO_FX(sy) + p->vy * 12;
        want = fx_atan2(-(ay - f->y), ax - f->x);
        *pitch = steer(f, want);
        dist = fx_dist(sx - FX_INT(f->x), sy - FX_INT(f->y));
        /* hold the slot: faster when behind it, slower when ahead */
        along = (sx - FX_INT(f->x)) * facing;
        target_speed = p->speed + CLAMP(along * 6, -900, 1500);
        if (dist > 200 || f->speed < f->def->vstall + 300)
            f->throttle = 256;
        else
            f->throttle = CLAMP(128 + (target_speed - f->speed) / 3, 24, 256);
    }
}

static void chase(Fighter *fi, const Flight *p, int *pitch) {
    Flight *f = &fi->fl;
    s32 ax, ay, want, err, closing;
    int dist, t, dx, dy;

    dx = FX_INT(p->x - f->x);
    dy = FX_INT(p->y - f->y);
    dist = fx_dist(dx, dy);
    /* closing speed, 24.8 px per tick */
    closing = ((s32)dx * (f->vx - p->vx) + (s32)dy * (f->vy - p->vy)) / MAX(dist, 1);
    t = dist / BULLET_SPEED;
    ax = p->x + (p->vx - f->vx / 4) * t;
    ay = p->y + (p->vy - f->vy / 4) * t;
    /* keep out of the rear gunner's cone: close in under the tail, then
       commit to a run from the blind side below */
    if (fi->target >= 0)
        fi->committed = 1;           /* a dogfight: no rear gunner to avoid */
    if (!fi->committed) {
        int b = gunner_bearing(f->x, f->y);
        if (b == 999 || dist > 320 || b < -25) {
            fi->committed = 1;
        } else {
            s32 back = ang_norm(p->angle + ANG(180));
            ax = p->x + ((fx_cos(back) * 25) >> 6);
            ay = p->y - ((fx_sin(back) * 25) >> 6) + TO_FX(75);
        }
    }
    want = fx_atan2(-(ay - f->y), ax - f->x);
    *pitch = steer(f, want);

    err = ABS(ang_diff(want, f->angle));
    if (dist < (fi->side == SIDE_GERMAN ? FIRE_RANGE + 30 : FIRE_RANGE) && err < ANG(7) && fi->cooldown == 0 &&
        fi->ammo > 0)
        fire(fi);

    /* too long in front of the rear gun: give up this run */
    fi->in_cone = gunner_covers(f->x, f->y) ? fi->in_cone + 1 : 0;

    /* about to overshoot or collide (head-on passes close fast), two
       bursts fired, too long under fire, or a boom-and-zoom pass is over:
       break off and come round again */
    if (dist < 26 + MAX(closing, 0) * 10 / 256 ||
        (fi->side == SIDE_SOVIET &&
         (fi->pass_shots >= 2 * BURST || fi->in_cone > 45 ||
          (f->def->tactic == TACTIC_BOOM && fi->timer > 150 && dist < 60)))) {
        /* an escort on a fighter's tail stays there; it breaks off only
           not to overshoot or collide */
        fi->pass_shots = 0;
        fi->in_cone = 0;
        fi->break_up = dy > 0;
        fi->state = FS_EXTEND;
        fi->timer = 0;
        fi->committed = 0;
    }
}

/* ---------------------------------------------------------------- Il-2 */

#define STRIKE_ALT   120     /* px above the ground on the way in */
#define STRIKE_DIVE  220     /* px before the target: the shallow dive starts */

/* our nearest ground unit ahead, or behind if none is ahead */
static int strike_target(const Fighter *fi) {
    int i, best = -1, best_d = 100000, x = FX_INT(fi->fl.x);
    int facing = fx_cos(fi->fl.angle) >= 0 ? 1 : -1;
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        int d;
        if (!u->active || !u->alive || u->hidden || u->side != SIDE_GERMAN)
            continue;
        d = (u->x - x) * facing;
        d = d >= 60 ? d : 2000 - d;            /* behind: only if nothing ahead */
        if (d < best_d) {
            best = i;
            best_d = d;
        }
    }
    return best;
}

static void strike(Fighter *fi, int *pitch) {
    Flight *f = &fi->fl;
    int t = strike_target(fi), tx, ty, dx, facing, dive_ok;
    s32 want;
    if (t < 0 || (fi->bombs <= 0 && fi->ammo <= 0)) {
        fi->state = FS_LEAVE;
        fi->timer = 0;
        return;
    }
    tx = units[t].x;
    ty = units[t].y - 4;
    facing = fx_cos(f->angle) >= 0 ? 1 : -1;
    dx = (tx - FX_INT(f->x)) * facing;
    dive_ok = dx > 50 && dx < STRIKE_DIVE;
    if (dive_ok) {
        /* the shallow attack dive, guns first, then the bombs */
        s32 err;
        want = fx_atan2(-(TO_FX(ty) - f->y), TO_FX(tx) - f->x);
        if (flight_dive_angle(f) > 35 && ABS(ang_diff(want, f->angle)) < ANG(20))
            want = f->angle;                    /* no steeper than about 35 degrees */
        *pitch = steer(f, want);
        err = ABS(ang_diff(want, f->angle));
        if (err < ANG(6) && fi->cooldown == 0 && fi->ammo > 0) {
            s32 mx, my;
            flight_local_to_world(f, 12, 0, &mx, &my);
            fire_bullet(mx, my, f->vx + ((fx_cos(f->angle) * BULLET_SPEED) >> 6),
                        f->vy - ((fx_sin(f->angle) * BULLET_SPEED) >> 6), OWNER_ENEMY, 1, 1, 20);
            fx_flash(mx, my);
            fi->ammo--;
            fi->cooldown = 4;
            audio_play(SND_MG, FX_INT(f->x), FX_INT(f->y));
            /* the 23 mm shells: a hit now and then */
            if (rng_range(6) == 0) {
                units_ground_fire = 1;
                unit_hit(t, 15, 4, f->vx, f->vy);
                units_ground_fire = 0;
            }
        }
        /* release where the bomb will land on the target */
        if (fi->bombs > 0 && fi->release_cd == 0) {
            int ix, iy;
            predict_impact(f->x, f->y, f->vx, f->vy, &ix, &iy);
            if (ABS(ix - tx) < 14) {
                drop_bomb(f->x, f->y + TO_FX(4), f->vx, f->vy, fi->bomb_type, OWNER_ENEMY, flight_dive_angle(f));
                fi->bombs--;
                /* a pair per pass, then round again for the next */
                fi->release_cd = (fi->bombs & 1) ? 5 : 150;
                audio_play(SND_RELEASE, FX_INT(f->x), FX_INT(f->y));
            }
        }
    } else if (dx <= 50 && dx > -250) {
        /* over it or just past: pull away low, then come round again */
        *pitch = steer(f, heading(f, 20));
    } else {
        /* the approach, low; a target behind turns it round */
        int sy = world_ground_y(CLAMP(tx, 0, world.w - 1)) - STRIKE_ALT;
        want = fx_atan2(-(TO_FX(sy) - f->y), TO_FX(tx) - f->x);
        *pitch = steer(f, want);
    }
}

/* the Il-2's gunner: a 12.7 mm gun covering the tail */
static void rear_gunner(Fighter *fi) {
    Flight *f = &fi->fl;
    const Flight *p = &player.fl;
    int dx, dy, dist;
    s32 back, to, c, s, mx, my;
    if (fi->gunner_cd > 0) {
        fi->gunner_cd--;
        return;
    }
    if (player.state == PS_DEAD || p->on_ground)
        return;
    dx = FX_INT(p->x - f->x);
    dy = FX_INT(p->y - f->y);
    dist = fx_dist(dx, dy);
    if (dist > 170 || dist < 8)
        return;
    back = ang_norm(f->angle + ANG(180));
    to = fx_atan2(-(p->y - f->y), p->x - f->x);
    if (ABS(ang_diff(to, back)) > ANG(55))
        return;
    to = ang_norm(to + rng_range(ANG(8) + 1) - ANG(4));
    c = fx_cos(to);
    s = fx_sin(to);
    flight_local_to_world(f, -6, -3, &mx, &my);
    fire_bullet(mx, my, f->vx + ((c * BULLET_SPEED) >> 6), f->vy - ((s * BULLET_SPEED) >> 6), OWNER_ENEMY,
                2, 1, 18);
    fx_flash(mx, my);
    fi->gunner_cd = 5;
    if (rng_range(6) == 0)
        fi->gunner_cd = 20;              /* bursts */
    if (game.tick & 1)
        audio_play(SND_MG, FX_INT(f->x), FX_INT(f->y));
}

static void ai_tick(Fighter *fi) {
    Flight *f = &fi->fl;
    const PlaneDef *d = f->def;
    int pitch = 0, alt = flight_altitude(f), events;
    int player_alive = player.state != PS_DEAD;

    fi->timer++;
    if (fi->cooldown > 0)
        fi->cooldown--;
    if (fi->release_cd > 0)
        fi->release_cd--;
    if (d->tactic == TACTIC_GROUND && fi->state != FS_FALLING && !f->on_ground)
        rear_gunner(fi);
    if (fi->hit_flash > 0)
        fi->hit_flash--;

    switch (fi->state) {
    case FS_TAKEOFF:
        if (f->on_ground) {
            pitch = f->speed >= d->vstall + 140 ? 1 : 0;
        } else {
            pitch = steer(f, heading(f, 15));
            if (alt > 40) {
                fi->state = FS_CLIMB;
                fi->timer = 0;
            }
        }
        break;
    case FS_CLIMB: {
        int want_alt = player_alive ? flight_altitude(&player.fl) + (d->tactic == TACTIC_BOOM ? 60 : 0) : 300;
        pitch = steer(f, heading(f, 22));
        if (!player_alive || fi->timer > 360 || alt >= MIN(MAX(want_alt, 120), 600) ||
            fx_dist(FX_INT(player.fl.x - f->x), FX_INT(player.fl.y - f->y)) < 160) {
            fi->state = FS_CHASE;
            fi->timer = 0;
        }
        break;
    }
    case FS_CHASE: {
        const Flight *tgt;
        if (fi->side == SIDE_GERMAN) {
            tgt = target_flight(fi);
            if (fi->ammo <= 0) {
                game_message("ESCORT OUT OF AMMUNITION - GOING HOME", 60);
                fi->state = FS_LEAVE;
                fi->timer = 0;
                break;
            }
            if (!tgt || (player_alive && dist_to(&player.fl, tgt) > ESCORT_LEASH)) {
                fi->target = -1;
                fi->state = FS_ESCORT;
                fi->timer = 0;
                break;
            }
            f->throttle = 256;
            /* now and then: is another escort after the same one, and
               is there a better target? */
            if ((fi->timer % 30) == 29) {
                int nt = escort_pick(fi);
                if (nt >= 0 && nt != fi->target) {
                    fi->target = nt;
                    tgt = target_flight(fi);
                    if (!tgt)
                        break;
                }
            }
        } else {
            if (escorts_alive())
                soviet_pick(fi);
            tgt = target_flight(fi);
            if (!tgt && fi->target >= 0) {
                fi->target = -1;             /* that escort is down: back to the Stuka */
                tgt = target_flight(fi);
            }
            if (!tgt || fi->ammo <= 0) {
                fi->state = FS_LEAVE;
                fi->timer = 0;
                break;
            }
        }
        chase(fi, tgt, &pitch);
        break;
    }
    case FS_STRIKE:
        strike(fi, &pitch);
        break;
    case FS_ESCORT: {
        int t = fighters_alive() ? escort_pick(fi) : -1;
        if (t >= 0 && fi->ammo > 0) {
            fi->target = t;
            fi->state = FS_CHASE;
            fi->timer = 0;
            fi->committed = 1;
            fi->pass_shots = 0;
            break;
        }
        formation(fi, &pitch);
        break;
    }
    case FS_EXTEND:
        /* fly on, then come round again: boom-and-zoom fighters climb
           away, turning fighters dive away below the tail */
        if (fi->break_up && fi->timer < 20)
            pitch = steer(f, heading(f, 35));      /* over the top of it */
        else if (d->tactic == TACTIC_BOOM)
            pitch = steer(f, heading(f, fi->timer < 30 ? -25 : 30));
        else
            pitch = steer(f, heading(f, -15));
        if (fi->timer > (fi->side == SIDE_GERMAN ? 15 : d->tactic == TACTIC_BOOM ? 90 : 40)) {
            fi->state = FS_CHASE;
            fi->timer = 0;
        }
        break;
    case FS_LEAVE: {
        int to_left = FX_INT(f->x) < world.w / 2;
        if (fi->side == SIDE_SOVIET && fi->unit >= 0) {
            /* A fighter that took off from its airfield is a target of
               the mission: it stays over its field, circling, and goes
               for the Stuka again whenever it can. Leaving the map would
               keep its parked unit alive and hidden for ever, and the
               objective could not be won. */
            const Unit *home = &units[fi->unit];
            int tx = CLAMP(home->x + fi->orbit * 160, 40, world.w - 40);
            int ty = world_ground_y(tx) - 260;
            if (fi->orbit == 0)
                fi->orbit = 1;
            if (ABS(FX_INT(f->x) - tx) < 40)
                fi->orbit = -fi->orbit;
            pitch = steer(f, fx_atan2(-(TO_FX(ty) - f->y), TO_FX(tx) - f->x));
            f->throttle = 200;
            if (fi->ammo > 0 && target_flight(fi) && !target_flight(fi)->on_ground && fi->timer > 60) {
                fi->state = FS_CHASE;
                fi->timer = 0;
            }
            break;
        }
        /* head for the nearer map edge and disappear */
        pitch = steer(f, to_left ? ang_norm(ANG(180) - ANG(10)) : ANG(10));
        if (FX_INT(f->x) < 200 || FX_INT(f->x) > world.w - 200) {
            /* gone (a fighter from the airfield never leaves, above) */
            fi->active = 0;
            return;
        }
        break;
    }
    case FS_FALLING:
        pitch = steer(f, ang_norm(heading(f, -70)));
        f->throttle = 0;
        if ((fi->timer & 1) == 0)
            fx_smoke(f->x, f->y, 3, 1);
        else
            fx_flash(f->x, f->y);
        break;
    }

    /* pull up before the ground (ai_evade_terrain) */
    if (!f->on_ground && fi->state != FS_FALLING && fi->state != FS_TAKEOFF) {
        s32 px = f->x + f->vx * LOOKAHEAD, py = f->y + f->vy * LOOKAHEAD;
        fi->evading = FX_INT(py) > world_ground_y(CLAMP(FX_INT(px), 0, world.w - 1)) - 30 || alt < 30;
        if (fi->evading)
            pitch = steer(f, heading(f, 35));
    }

    /* stay upright: belly down whichever way we fly */
    if (!f->on_ground && f->roll_timer == 0 && fi->state != FS_FALLING) {
        s32 c = fx_cos(f->angle);
        int left = c < 0;
        if (left != f->upside_down && ABS(c) > Q14 / 3)
            flight_flip(f);
    }

    events = flight_step(f, pitch, 0);
    if (events & FL_CRASH) {
        if (fi->state != FS_FALLING) {
            /* flew into the ground: still a kill for the player (an
               escort lost is just lost) */
            fi->hp = 1;
            fighter_hit_by((int)(fi - fighters), 1, fi->side == SIDE_GERMAN ? OWNER_ENEMY : OWNER_PLAYER);
        }
        fx_explosion(f->x, f->y, 12);
        fx_debris(f->x, f->y, 14, 500, (u8)(fi->side == SIDE_GERMAN ? PAL_LW + 1 : PAL_SOV + 3));
        if (!(events & FL_WATER))
            fx_fire(f->x, TO_FX(world_surface_y(FX_INT(f->x))), 8, 300);
        audio_play(SND_CRASH, FX_INT(f->x), FX_INT(f->y));
        fi->active = 0;
        return;
    }

    /* a collision with the Stuka */
    if (player_alive && fi->state != FS_FALLING && fi->side == SIDE_SOVIET &&
        fx_dist(FX_INT(player.fl.x - f->x), FX_INT(player.fl.y - f->y)) < 9) {
        player_hit(30);
        fi->hp = 1;
        fighter_hit((int)(fi - fighters), 1);
    }
}

void fighters_tick(void) {
    int i;
    scramble_tick();
    /* the mission's escort joins once the player is up */
    if (mission.escort[0] && !escort_joined && player.state != PS_DEAD && !player.fl.on_ground &&
        flight_altitude(&player.fl) > 60) {
        escort_joined = 1;
        fighters_escort_join(mission.escort);
    }
    for (i = 0; i < MAX_FIGHTERS; i++)
        if (fighters[i].active)
            ai_tick(&fighters[i]);
}

void fighters_draw(int cam_x, int cam_y) {
    int i;
    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *fi = &fighters[i];
        const Flight *f = &fi->fl;
        int k, sx, sy;
        if (!fi->active)
            continue;
        k = ftype(f->def);
        sx = FX_INT(f->x) - cam_x;
        sy = FX_INT(f->y) - cam_y;
        if (k < 0 || sx < -30 || sx > VIEW_W + 30 || sy < -30 || sy > VIEW_H + 30)
            continue;
        rot_draw(&ftypes[k].rot[f->upside_down], f->angle, sx, sy);
        if (fi->hit_flash & 1)
            gfx_fill_circle(sx, sy, 2, PAL_FIRE + 4);
    }
}
