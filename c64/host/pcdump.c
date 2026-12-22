/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * pcdump.c -- runs the PC game's own loader and terrain generator without
 * a window and writes the result for mkmission.py, so the C64 ground is
 * the PC's ground. Run from the repository root:
 *   pcdump MISSION OUT
 *
 * OUT: "STUKADUMP w season light start_x home_x0 home_x1 horizon nclouds\n",
 * (start_x: bit 15 = facing left)
 *   strip     u8  [256][w]  palette index, structures not included
 *   solid     u8  [256][w]  palette index of structures and scenery, or 0
 *   wrecked   u8  [256][w]  the same with every structure destroyed
 *   surface   s16 [w]       ground without trees, world y
 *   surf_type u8  [w]      bit 7: the airfield's own buildings, not solid
 *   per cloud: s16 x, y, w, h; u8 [h][w]
 *   s16 count, then per structure that can be destroyed:
 *     char[16] type; s16 left, top, w, h; s16 flags (1 target, 2 Soviet,
 *     4 facing left), tags (the PC's bits)
 *   s16 count, then per vehicle, train car, gun and parked aircraft:
 *     char[16] type; s16 x (its middle), flags (as above), kind (1 vehicle,
 *     2 train, 3 gun, 4 parked aircraft), route mode, route x0, x1,
 *     leader (index in this list or -1), alive, width of the PC's picture,
 *     tags, event that brings it (index + 1, 0: there from the start)
 *   s16 count, then per soldier: s16 x, his gun (index in the list) or -1
 *   s16 count, then per objective: s16 type, tags, count, x0, x1; char[56] text
 *   s16 count, then per event: s16 trigger, seconds, tags, count, x0, x1;
 *     char[160] action
 *   char[48] title, char[32] date, char[2048] briefing, char[32] escort
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/types.h"
#include "../../src/config.h"
#include "../../src/palette.h"
#include "../../src/sprite.h"
#include "../../src/world.h"
#include "../../src/units.h"
#include "../../src/infantry.h"
#include "../../src/mission.h"
#include "../../src/airfield.h"
#include "../../src/game.h"

static u8 *solid, *wrecked;
static int scenery;
static int listed[MAX_UNITS], wave[MAX_UNITS];

static void stamp(u8 *to, const Image8 *img, int x0, int y0) {
    int x, y;
    for (y = 0; y < img->h; y++)
        for (x = 0; x < img->w; x++) {
            int wx = x0 + x, sy = y0 + y - STRIP_TOP;
            u8 p = img->pix[y * img->w + x];
            if (p && wx >= 0 && wx < world.w && sy >= 0 && sy < STRIP_H)
                to[sy * world.w + wx] = p;
        }
    for (x = x0; scenery && x < x0 + img->w; x++)
        if (x >= 0 && x < world.w)
            world.surf_type[x] |= 0x80;
}

static void w16(FILE *f, int v) {
    fputc(v & 0xFF, f);
    fputc((v >> 8) & 0xFF, f);
}

static void stamp_scenery(void) {
    int i, k;
    for (i = 0; i < airfield_count(); i++) {
        const char *name;
        const Sprite *s;
        int x, side, y = 0, hw;
        airfield_item(i, &name, &x, &side);
        s = sprite_get(name);
        hw = s ? s->img->w / 2 : 1;
        /* the same foot as airfield.c footing(): the lowest ground */
        for (k = x - hw; k <= x + hw; k++)
            if (k >= 0 && k < world.w && world.surface[k] >= y)
                y = world.surface[k] + 1;
        if (s)
            stamp(solid, s->img, x - s->px, y - s->py);
        else
            for (k = y - 30; k < y; k++) {      /* flagpole */
                int c;
                const Sprite *fl = sprite_get(side ? "flag_su0" : "flag_de0");
                for (c = 0; c < 2; c++)
                    solid[(k - STRIP_TOP) * world.w + x + c] = PAL_METAL + 2;
                if (fl && k == y - 30)
                    stamp(solid, fl->img, x + 2, k + 1);
            }
    }
}

int main(int argc, char **argv) {
    FILE *f;
    int i, y, n = 0;

    if (argc != 3)
        return 2;
    if (!game_load_assets() || !game_start(argv[1], NULL)) {
        fprintf(stderr, "pcdump: cannot load mission %s\n", argv[1]);
        return 1;
    }
    solid = (u8 *)calloc((size_t)world.w * STRIP_H, 1);
    f = fopen(argv[2], "wb");
    wrecked = (u8 *)calloc((size_t)world.w * STRIP_H, 1);
    if (!solid || !wrecked || !f)
        return 1;
    scenery = 1;
    stamp_scenery();
    scenery = 0;
    memcpy(wrecked, solid, (size_t)world.w * STRIP_H);
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        const UnitType *t = &unit_types[u->type];
        if (u->active && t->kind == UK_STRUCTURE && !t->flies[0]) {
            stamp(solid, u->alive ? t->img[u->dir < 0] : t->wreck[u->dir < 0], u->x - t->px, u->y - t->py);
            stamp(wrecked, t->wreck[u->dir < 0], u->x - t->px, u->y - t->py);
            n += u->alive != 0;
        }
    }
    fprintf(f, "STUKADUMP %d %d %d %d %d %d %d %d %s\n", world.w, mission.season, mission.light,
            mission.start_x | (mission.start_left ? 0x8000 : 0), mission.home_x0, mission.home_x1, world.horizon_y, world.ncl,
            mission.plane);
    fwrite(world.strip, 1, (size_t)world.w * STRIP_H, f);
    fwrite(solid, 1, (size_t)world.w * STRIP_H, f);
    fwrite(wrecked, 1, (size_t)world.w * STRIP_H, f);
    for (i = 0; i < world.w; i++)
        w16(f, world.surface[i]);
    fwrite(world.surf_type, 1, (size_t)world.w, f);
    for (i = 0; i < world.ncl; i++) {
        const Cloud *c = &world.clouds[i];
        w16(f, c->x);
        w16(f, c->y);
        w16(f, c->img->w);
        w16(f, c->img->h);
        for (y = 0; y < c->img->h; y++)
            fwrite(c->img->pix + y * c->img->w, 1, (size_t)c->img->w, f);
    }
    w16(f, n);
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        const UnitType *t = &unit_types[u->type];
        if (!u->active || !u->alive || t->kind != UK_STRUCTURE || t->flies[0])
            continue;
        fwrite(t->id, 1, 16, f);
        w16(f, u->x - t->px);
        w16(f, u->y - t->py);
        w16(f, t->img[0]->w);
        w16(f, t->img[0]->h);
        w16(f, ((u->tag & UTAG_TARGET) ? 1 : 0) | (u->side == SIDE_SOVIET ? 2 : 0) | (u->dir < 0 ? 4 : 0));
        w16(f, u->tag);
    }
    for (y = 0; y < mission.nevents; y++)       /* what events bring later */
        if (!strncmp(mission.events[y].action, "spawn ", 6)) {
            u8 old[MAX_UNITS];
            for (i = 0; i < MAX_UNITS; i++)
                old[i] = (u8)units[i].active;
            mission_spawn_line(mission.events[y].action + 6);
            for (i = 0; i < MAX_UNITS; i++)
                if (units[i].active && !old[i])
                    wave[i] = y + 1;
        }
    for (i = n = 0; i < MAX_UNITS; i++)
        listed[i] = units[i].active && (unit_types[units[i].type].kind != UK_STRUCTURE ||
                                        unit_types[units[i].type].flies[0]) ? n++ : -1;
    w16(f, n);
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        const UnitType *t = &unit_types[u->type];
        if (listed[i] < 0)
            continue;
        fwrite(t->id, 1, 16, f);
        w16(f, u->x);
        w16(f, ((u->tag & UTAG_TARGET) ? 1 : 0) | (u->side == SIDE_SOVIET ? 2 : 0) | (u->dir < 0 ? 4 : 0));
        w16(f, t->flies[0] ? 4 : t->kind);
        w16(f, u->mode);
        w16(f, u->route_x0);
        w16(f, u->route_x1);
        w16(f, u->leader >= 0 ? listed[u->leader] : -1);
        w16(f, u->alive);
        w16(f, t->img[0]->w);
        w16(f, u->tag);
        w16(f, wave[i]);
    }
    w16(f, infantry_alive());
    for (i = 0; i < MAX_SOLDIERS; i++)
        if (soldiers[i].active) {
            w16(f, soldiers[i].x);
            w16(f, soldiers[i].gun >= 0 ? listed[soldiers[i].gun] : -1);
        }
    w16(f, mission.nobjectives);
    for (i = 0; i < mission.nobjectives; i++) {
        const Objective *o = &mission.objectives[i];
        w16(f, o->type);
        w16(f, o->tag);
        w16(f, o->count);
        w16(f, o->x0);
        w16(f, o->x1);
        fwrite(o->text, 1, sizeof(o->text), f);
    }
    w16(f, mission.nevents);
    for (i = 0; i < mission.nevents; i++) {
        const MissionEvent *e = &mission.events[i];
        w16(f, e->trigger);
        w16(f, e->t);
        w16(f, e->tag);
        w16(f, e->count);
        w16(f, e->x0);
        w16(f, e->x1);
        fwrite(e->action, 1, sizeof(e->action), f);
    }
    fwrite(mission.title, 1, sizeof(mission.title), f);
    fwrite(mission.date, 1, sizeof(mission.date), f);
    fwrite(mission.briefing, 1, sizeof(mission.briefing), f);
    fwrite(mission.escort, 1, sizeof(mission.escort), f);
    return fclose(f) != 0;
}
