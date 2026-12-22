/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* sound_host.c -- reference of game/sound.s: -- the engine, the siren, the whistle, the horn
 * (audio_tick() in src/audio.c) */

#include "camera.h"
#include "flight64.h"
#include "game.h"
#include "math64.h"
#include "player64.h"
#include "sound64.h"
#include "tables.h"
#include "weapons64.h"

static u16 revs;
u16 snd_wail;

void sound_start(void) {
    revs = 1120;
    snd_wail = 0;
    snd_engine = snd_siren = snd_fall = snd_horn = 0;
    snd_new = 1;
}

void sound_off(void) {
    snd_engine = snd_siren = snd_fall = snd_horn = 0;
    snd_new = 1;
}

void sound_tick(void) {
    u16 want = 0, v;
    u8 i, age = 0;

    snd_new = 0;
    /* a constant-speed propeller: 66 Hz idling, 103 Hz at full throttle */
    v = 1120 + fl_throttle * 5 / 2;
    if (revs < v)
        revs += ((u16)(v - revs) >> 2) + 1;
    else if (revs > v)
        revs -= ((u16)(revs - v) >> 2) + 1;
    snd_engine = pl_dead || !fl_fuel || !fl_power ? 0 : revs;

    if (fd.siren && !fl_ground && !pl_dead && pl_dive > 25 && fl_speed > 2200) {
        want = fl_speed - 2200;
        want = want > 1536 ? 2048 : want + (want >> 2) + (want >> 4);   /* 8 / 6 */
    }
    snd_wail = (snd_wail >> 1) + (want >> 1);
    /* the PC's 330 Hz times (150 + siren * 3 / 4) / 256 */
    snd_siren = snd_wail > 240 ? 3293 + snd_wail * 2 + (snd_wail >> 4) : 0;

    v = 0;
    for (i = 26; i < N_PROJ; ++i)
        if (pr_type[i] == PR_BOMB && pr_age[i] > 7 && (!v || pr_age[i] < age)) {
            age = pr_age[i];
            v = age > 80 ? 8800 : 21500 - age * 160u;
        }
    snd_fall = v;

    snd_horn = 0;
    if (!pl_dead) {
        if (pl_warn & WARN_PULLUP)
            snd_horn = ((u8)g_tick & 4) ? 7150 : 0;
        else if (pl_warn & WARN_STALL)
            snd_horn = ((u8)g_tick & 8) ? 5300 : 0;
    }
    snd_new = 1;
}
