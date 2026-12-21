/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "replay.h"
#include "plat.h"
#include "rng.h"
#include "game.h"
#include "player.h"
#include "units.h"
#include "fighters.h"
#include "infantry.h"
#include "weapons.h"
#include "mission.h"
#include "gunner.h"

Replay replay_last;

/* ---------------------------------------------------------------- checksum */

/* CRC-32 (IEEE), bitwise: only a few hundred values per checksum */
static u32 crc;

static void crc_byte(u32 b) {
    int k;
    crc ^= b & 0xffu;
    for (k = 0; k < 8; k++)
        crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
}

static void crc_u32(u32 v) {
    crc_byte(v);
    crc_byte(v >> 8);
    crc_byte(v >> 16);
    crc_byte(v >> 24);
}

static void crc_flight(const Flight *f) {
    crc_u32((u32)f->x);
    crc_u32((u32)f->y);
    crc_u32((u32)f->speed);
    crc_u32((u32)f->angle);
    crc_u32((u32)f->fuel);
    crc_u32((u32)f->upside_down | ((u32)f->on_ground << 1) | ((u32)f->stalled << 2) | ((u32)f->brakes << 3));
}

u32 replay_checksum(void) {
    int i;
    crc = 0xffffffffu;
    crc_u32((u32)game.tick);
    crc_u32(rng_state());
    crc_u32((u32)game.result);
    crc_u32((u32)player.score);
    crc_u32((u32)game.bonus);
    crc_u32((u32)player.state);
    crc_flight(&player.fl);
    crc_u32((u32)player.hp_airframe);
    crc_u32((u32)player.hp_engine);
    crc_u32((u32)player.hp_gunner);
    crc_u32((u32)player.gun_ammo);
    crc_u32((u32)player.wing_bombs);
    crc_u32((u32)gunner.ammo);
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        if (!u->active)
            continue;
        crc_u32((u32)i);
        crc_u32((u32)u->fx);
        crc_u32((u32)u->hp);
        crc_u32((u32)u->alive | ((u32)u->hidden << 1));
        crc_u32((u32)u->aim);
    }
    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *f = &fighters[i];
        if (!f->active)
            continue;
        crc_u32((u32)i);
        crc_flight(&f->fl);
        crc_u32((u32)f->hp);
        crc_u32((u32)f->state);
    }
    for (i = 0; i < MAX_SOLDIERS; i++) {
        const Soldier *s = &soldiers[i];
        if (!s->active)
            continue;
        crc_u32((u32)s->fx);
        crc_u32((u32)s->state);
    }
    for (i = 0; i < MAX_PROJ; i++)
        if (proj[i].type) {
            crc_u32((u32)proj[i].x);
            crc_u32((u32)proj[i].y);
        }
    for (i = 0; i < mission.nobjectives; i++)
        crc_u32((u32)mission.objectives[i].state);
    return ~crc;
}

/* ---------------------------------------------------------------- recording */

static int recording = 0;
static u32 rec_tick, rec_held;
static int rec_view;

static void add_event(Replay *r, u32 tick, int kind, u32 a, u32 b) {
    ReplayEvent *e;
    if (r->nevents >= MAX_REPLAY_EVENTS) {
        r->truncated = 1;
        return;
    }
    e = &r->ev[r->nevents++];
    e->tick = tick;
    e->kind = (u8)kind;
    e->a = a;
    e->b = b;
}

void replay_record_begin(void) {
    replay_last.ticks = 0;
    replay_last.crc = 0;
    replay_last.nevents = 0;
    replay_last.truncated = 0;
    recording = 1;
    rec_tick = 0;
    rec_held = 0;
    rec_view = -1;
}

void replay_record_tick(u32 held, u32 pressed, int view_w) {
    if (!recording)
        return;
    held &= REPLAY_INPUT_MASK;
    pressed &= REPLAY_INPUT_MASK;
    if (view_w != rec_view) {
        add_event(&replay_last, rec_tick, 'v', (u32)view_w, 0);
        rec_view = view_w;
    }
    if (held != rec_held || pressed) {
        add_event(&replay_last, rec_tick, 'i', held, pressed);
        rec_held = held;
    }
    rec_tick++;
}

void replay_record_end(void) {
    if (!recording)
        return;
    recording = 0;
    replay_last.ticks = rec_tick;
    replay_last.crc = replay_checksum();
}

int replay_recording(void) {
    return recording;
}

/* ---------------------------------------------------------------- playback */

static const Replay *play = NULL;
static u32 play_tick, play_held;
static int play_next, play_view;

void replay_play_begin(const Replay *r) {
    play = r;
    play_tick = 0;
    play_held = 0;
    play_next = 0;
    play_view = 320;
}

int replay_play_tick(InputState *in, int *view_w) {
    u32 pressed = 0;
    if (!play || play_tick >= play->ticks)
        return 0;
    while (play_next < play->nevents && play->ev[play_next].tick == play_tick) {
        const ReplayEvent *e = &play->ev[play_next++];
        if (e->kind == 'i') {
            play_held = e->a;
            pressed = e->b;
        } else if (e->kind == 'v') {
            play_view = (int)e->a;
        }
    }
    in->held = play_held;
    in->pressed = pressed;
    *view_w = play_view;
    play_tick++;
    return 1;
}

int replay_playing(void) {
    return play != NULL;
}

u32 replay_play_done(void) {
    return play_tick;
}

void replay_play_end(void) {
    play = NULL;
}

/* ---------------------------------------------------------------- files */

int replay_save(const Replay *r, const char *path) {
    FILE *f = fopen(path, "w");
    int i;
    if (!f)
        return 0;
    fprintf(f, "# Stuka replay\nversion %d\nmission %s\nplane %s\n", REPLAY_VERSION, r->mission, r->plane);
    fprintf(f, "difficulty %d\nautopull %d\naim_aid %d\ndefences %d\nair %d %d\nwave %s\n",
            r->difficulty, r->autopull, r->aim_aid, r->defences, r->air_x, r->air_alt, r->wave[0] ? r->wave : "-");
    fprintf(f, "ticks %lu\ncrc %08lx\n", (unsigned long)r->ticks, (unsigned long)r->crc);
    for (i = 0; i < r->nevents; i++) {
        const ReplayEvent *e = &r->ev[i];
        if (e->kind == 'i')
            fprintf(f, "i %lu %lx %lx\n", (unsigned long)e->tick, (unsigned long)e->a, (unsigned long)e->b);
        else
            fprintf(f, "v %lu %lu\n", (unsigned long)e->tick, (unsigned long)e->a);
    }
    i = !ferror(f);
    fclose(f);
    return i;
}

static void copy_word(char *dst, size_t size, const char *src) {
    size_t n = 0;
    while (src[n] && src[n] != '\n' && src[n] != '\r' && n + 1 < size) {
        dst[n] = src[n];
        n++;
    }
    dst[n] = 0;
}

int replay_load(Replay *r, const char *path) {
    FILE *f = fopen(path, "r");
    char line[160];
    int version = 0;
    if (!f)
        return 0;
    memset(r, 0, sizeof(*r));
    r->autopull = 1;
    r->defences = 1;
    r->air_x = -1;
    while (fgets(line, sizeof(line), f)) {
        unsigned long t, a, b;
        if (line[0] == '#' || line[0] == '\n')
            continue;
        if (line[0] == 'i' && line[1] == ' ' && sscanf(line + 2, "%lu %lx %lx", &t, &a, &b) == 3) {
            add_event(r, (u32)t, 'i', (u32)a, (u32)b);
        } else if (line[0] == 'v' && line[1] == ' ' && sscanf(line + 2, "%lu %lu", &t, &a) == 2) {
            add_event(r, (u32)t, 'v', (u32)a, 0);
        } else if (!strncmp(line, "version ", 8)) {
            version = atoi(line + 8);
        } else if (!strncmp(line, "mission ", 8)) {
            copy_word(r->mission, sizeof(r->mission), line + 8);
        } else if (!strncmp(line, "plane ", 6)) {
            copy_word(r->plane, sizeof(r->plane), line + 6);
        } else if (!strncmp(line, "difficulty ", 11)) {
            r->difficulty = atoi(line + 11);
        } else if (!strncmp(line, "autopull ", 9)) {
            r->autopull = atoi(line + 9);
        } else if (!strncmp(line, "aim_aid ", 8)) {
            r->aim_aid = atoi(line + 8);
        } else if (!strncmp(line, "defences ", 9)) {
            r->defences = atoi(line + 9);
        } else if (!strncmp(line, "air ", 4)) {
            sscanf(line + 4, "%d %d", &r->air_x, &r->air_alt);
        } else if (!strncmp(line, "wave ", 5)) {
            copy_word(r->wave, sizeof(r->wave), line + 5);
            if (!strcmp(r->wave, "-"))
                r->wave[0] = 0;
        } else if (!strncmp(line, "ticks ", 6)) {
            r->ticks = (u32)strtoul(line + 6, NULL, 10);
        } else if (!strncmp(line, "crc ", 4)) {
            r->crc = (u32)strtoul(line + 4, NULL, 16);
        }
    }
    fclose(f);
    return version == REPLAY_VERSION && r->mission[0] && r->plane[0] && !r->truncated;
}
