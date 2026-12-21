/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 *
 * Lead calculation as in do_kkbase() of Triplane Classic,
 * Copyright (C) 1996,1997,2009  Dodekaedron Software Creations Oy,
 * also licensed under the GNU GPL version 3 or later.
 */

#include <string.h>
#include "gunner.h"
#include "fighters.h"
#include "units.h"
#include "player.h"
#include "weapons.h"
#include "effects.h"
#include "audio.h"
#include "gfx.h"
#include "palette.h"
#include "fixmath.h"
#include "rng.h"
#include "config.h"

Gunner gunner;

#define MUZZLE 9          /* px per tick relative to the aircraft */
#define BURST  10
#define CONE_LOW  ANG(10) /* below the tail line: blocked by the fuselage */
#define CONE_HIGH ANG(75) /* above the tail line */

void gunner_reset(void) {
    const PlaneDef *d = player.fl.def;
    memset(&gunner, 0, sizeof(gunner));
    gunner.target = -1;
    gunner.burst = BURST;
    gunner.ammo = d->rear_ammo;
    /* the twin MG 81Z fires twice as fast */
    gunner.rate = !strcmp(d->rear_type, "MG81Z") ? 2 : 4;
    gunner.damage = 3;
    gunner.aim = ang_norm(player.fl.angle + ANG(200));
}

/* gun position: the rear of the canopy */
static void gun_pos(s32 *x, s32 *y) {
    flight_local_to_world(&player.fl, -5, -5, x, y);
}

/* angle above the tail line (towards the canopy), or a huge value if the
   point is ahead of the aircraft */
static s32 cone_angle(s32 x, s32 y) {
    const Flight *f = &player.fl;
    s32 gx, gy, a, back, rel;
    gun_pos(&gx, &gy);
    a = fx_atan2(-(y - gy), x - gx);
    back = ang_norm(f->angle + ANG(180));
    rel = ang_diff(a, back);
    /* positive = towards the top of the aircraft */
    return f->upside_down ? rel : -rel;
}

int gunner_bearing(s32 x, s32 y) {
    const Flight *f = &player.fl;
    if (player.state == PS_DEAD || player.hp_gunner <= 0 || gunner.ammo <= 0 || f->on_ground)
        return 999;
    return (int)(cone_angle(x, y) / ANG_DEG);
}

int gunner_covers(s32 x, s32 y) {
    const Flight *f = &player.fl;
    s32 rel;
    if (player.state == PS_DEAD || player.hp_gunner <= 0 || gunner.ammo <= 0 || f->on_ground)
        return 0;
    if (fx_dist(FX_INT(x - f->x), FX_INT(y - f->y)) > GUNNER_RANGE)
        return 0;
    rel = cone_angle(x, y);
    return rel >= -CONE_LOW && rel <= CONE_HIGH;
}

void gunner_tick(void) {
    const Flight *f = &player.fl;
    int i, best = -1, best_d = GUNNER_RANGE + 1;
    s32 gx, gy;

    if (gunner.cooldown > 0)
        gunner.cooldown--;
    gunner.target = -1;
    if (player.state == PS_DEAD || player.hp_gunner <= 0 || f->on_ground)
        return;

    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *fi = &fighters[i];
        int d;
        if (!fi->active || fi->state == FS_FALLING || fi->fl.on_ground || fi->side != SIDE_SOVIET)
            continue;
        d = fx_dist(FX_INT(fi->fl.x - f->x), FX_INT(fi->fl.y - f->y));
        if (d < best_d && gunner_covers(fi->fl.x, fi->fl.y)) {
            best = i;
            best_d = d;
        }
    }
    if (best < 0)
        return;
    gunner.target = best;

    {
        const Flight *t = &fighters[best].fl;
        int tfl = best_d / MUZZLE, err;
        s32 ax, ay, a, c, s;
        gun_pos(&gx, &gy);
        /* lead with the relative velocity: the bullets keep ours */
        ax = t->x + (t->vx - f->vx) * tfl;
        ay = t->y + (t->vy - f->vy) * tfl;
        a = fx_atan2(-(ay - gy), ax - gx);
        gunner.aim = a;
        if (gunner.cooldown > 0 || gunner.ammo <= 0)
            return;
        /* a wounded gunner shoots worse */
        err = 6 + best_d / 15;
        if (player.hp_gunner < 50)
            err *= 2;
        a = ang_norm(a + (rng_range(err * 2 + 1) - err) * ANG(57) / MAX(20, best_d));
        c = fx_cos(a);
        s = fx_sin(a);
        fire_bullet(gx, gy, f->vx + ((c * MUZZLE) >> 6), f->vy - ((s * MUZZLE) >> 6),
                    OWNER_PLAYER, gunner.damage, 1, 22);
        fx_flash(gx, gy);
        gunner.ammo--;
        gunner.cooldown = gunner.rate;
        if (--gunner.burst <= 0) {
            gunner.burst = BURST;
            gunner.cooldown = 15;
        }
        if ((gunner.ammo & 1) == 0)
            audio_play(SND_MG, FX_INT(f->x), FX_INT(f->y));
    }
}

void gunner_draw(int cam_x, int cam_y) {
    s32 gx, gy;
    int x, y;
    if (player.state == PS_DEAD || player.fl.on_ground || player.hp_gunner <= 0 || player.fl.roll_timer > 2)
        return;
    gun_pos(&gx, &gy);
    x = FX_INT(gx) - cam_x;
    y = FX_INT(gy) - cam_y;
    if (gunner.target < 0)
        return;          /* stowed */
    gfx_line(x, y, x + (fx_cos(gunner.aim) * 5 >> 14), y - (fx_sin(gunner.aim) * 5 >> 14), PAL_METAL + 6);
}
