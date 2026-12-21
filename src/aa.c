/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 *
 * Lead calculation after do_kkbase() in Triplane Classic,
 * Copyright (C) 1996,1997,2009  Dodekaedron Software Creations Oy,
 * also licensed under the GNU GPL version 3 or later.
 */

#include "aa.h"
#include "save.h"
#include "units.h"
#include "infantry.h"
#include "player.h"
#include "weapons.h"
#include "effects.h"
#include "audio.h"
#include "gfx.h"
#include "palette.h"
#include "fixmath.h"
#include "rng.h"
#include "config.h"
#include "mission.h"

int aa_enabled = 1;

int aa_error(int spread, int dist, s32 speed, int dive) {
    int err = spread + dist / 40 + (int)(speed / 400);
    /* a steep dive is a small, fast-changing target for the gunners */
    if (dive > 30)
        err += (dive - 30) * spread / 12;
    if (save.settings.difficulty == DIFF_EASY)
        err = err * 3 / 2;
    return err;
}

static void mount_point(const Unit *u, const UnitType *t, s32 *x, s32 *y) {
    *x = TO_FX(u->x + u->dir * t->mount_x);
    *y = TO_FX(u->y - t->mount_y);
}

static void fire(Unit *u, const UnitType *t, s32 angle, int fuse) {
    s32 mx, my, c = fx_cos(angle), s = fx_sin(angle);
    s32 vx = (c * t->muzzle) >> 6, vy = -((s * t->muzzle) >> 6);
    mount_point(u, t, &mx, &my);
    mx += (c * t->barrel) >> 6;
    my -= (s * t->barrel) >> 6;
    if (t->weapon == AAW_MG)
        fire_bullet(mx, my, vx, vy, OWNER_ENEMY, t->damage, 0, fuse);
    else
        fire_shell(mx, my, vx, vy, t->damage, t->burst_r, fuse);
    mission_alarm();
    fx_flash(mx, my);
    if (t->weapon != AAW_MG)
        fx_smoke(mx, my, 2, 0);
    if (t->weapon == AAW_MG) {
        if ((u->burst_left & 1) == 0)
            audio_play(SND_AA_MG, u->x, u->y);
    } else {
        audio_play(SND_AA_GUN, u->x, u->y);
    }
}

static void gun_tick(int i) {
    Unit *u = &units[i];
    const UnitType *t = &unit_types[u->type];
    const Flight *f = &player.fl;
    s32 mx, my, px, py, want, diff;
    int crew, dist, tfl, err, k;

    if (u->cooldown > 0)
        u->cooldown--;
    if (player.state == PS_DEAD || f->on_ground)
        return;
    crew = infantry_crew_ready(i);
    if (crew == 0)
        return;                          /* nobody at the gun */

    mount_point(u, t, &mx, &my);
    dist = fx_dist(FX_INT(f->x - mx), FX_INT(f->y - my));
    if (dist > t->range || f->y > my - TO_FX(6))
        return;

    /* lead: where will the aircraft be when the round gets there? */
    px = f->x;
    py = f->y;
    tfl = 0;
    for (k = 0; k < 3; k++) {
        tfl = fx_dist(FX_INT(px - mx), FX_INT(py - my)) / MAX(1, t->muzzle);
        px = f->x + f->vx * tfl;
        py = f->y + f->vy * tfl;
    }
    if (t->weapon == AAW_MG)
        py -= (G_FALL / 2) * tfl * tfl / 2;  /* bullets drop */

    want = fx_atan2(-(py - my), px - mx);
    if (want > ANG(180))
        return;                          /* below the horizon */
    want = CLAMP(want, ANG(8), ANG(172));

    /* traverse the barrel */
    diff = ang_diff(want, u->aim);
    if (diff > t->traverse)
        diff = t->traverse;
    else if (diff < -t->traverse)
        diff = -t->traverse;
    u->aim = ang_norm(u->aim + diff);

    if (u->cooldown > 0 || ABS(ang_diff(want, u->aim)) > ANG(5))
        return;

    /* the aiming error, as an angle, plus a timing error for flak */
    err = aa_error(t->spread, dist, f->speed, flight_dive_angle(f));
    if (crew < t->crew)
        err += err / 2;                  /* short-handed crew */
    {
        s32 off = (s32)(rng_range(err * 2 + 1) - err);
        s32 a = ang_norm(u->aim + off * ANG(57) / MAX(20, dist));
        int fuse;
        if (t->weapon == AAW_FLAK) {
            int terr = 1 + dist / 120;
            fuse = tfl + rng_range(terr * 2 + 1) - terr;
        } else if (t->weapon == AAW_SHELL) {
            fuse = tfl + 4 + rng_range(6);   /* self-destruct beyond the target */
        } else {
            fuse = t->range / MAX(1, t->muzzle) + 4;
        }
        fire(u, t, a, fuse);
    }

    if (--u->burst_left <= 0) {
        u->burst_left = t->burst;
        u->cooldown = t->reload + t->rate;
    } else {
        u->cooldown = t->rate;
    }
    if (crew < t->crew)
        u->cooldown += t->rate / 2 + 1;
}

void aa_tick(void) {
    int i;
    if (!aa_enabled)
        return;
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        if (u->active && u->alive && unit_types[u->type].kind == UK_GUN)
            gun_tick(i);
    }
}

void aa_draw(int cam_x, int cam_y) {
    int i;
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        const UnitType *t;
        s32 mx, my, a, ex, ey;
        int x0, y0, x1, y1;
        if (!u->active || unit_types[u->type].kind != UK_GUN)
            continue;
        t = &unit_types[u->type];
        mount_point(u, t, &mx, &my);
        /* a wrecked gun's barrel droops */
        a = u->alive ? u->aim : (u->dir > 0 ? ANG(12) : ANG(168));
        ex = mx + ((fx_cos(a) * t->barrel) >> 6);
        ey = my - ((fx_sin(a) * t->barrel) >> 6);
        x0 = FX_INT(mx) - cam_x;
        y0 = FX_INT(my) - cam_y;
        x1 = FX_INT(ex) - cam_x;
        y1 = FX_INT(ey) - cam_y;
        if (x0 < -30 || x0 > VIEW_W + 30 || y0 < -30 || y0 > VIEW_H + 30)
            continue;
        gfx_line(x0, y0, x1, y1, u->alive ? PAL_METAL + 6 : PAL_SCORCH + 4);
        if (t->barrel >= 10)
            gfx_line(x0, y0 + 1, x1, y1 + 1, u->alive ? PAL_METAL + 7 : PAL_SCORCH + 5);
    }
}
