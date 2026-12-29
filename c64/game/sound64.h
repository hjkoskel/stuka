/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * sound64.h -- sound effects. Voice 1: engine or dive siren, voice 2:
 * guns and small sounds, voice 3: explosions, bomb whistle, warning horn.
 * The driver is game/sfx.s, run by the 50 Hz interrupt.
 */

#ifndef STUKA64_SOUND64_H
#define STUKA64_SOUND64_H

#include "types64.h"

#define SFX_MG          0
#define SFX_CANNON      1
#define SFX_RELEASE     2
#define SFX_BRAKES      3
#define SFX_HIT         4
#define SFX_SPLASH      5
#define SFX_EXPLO_SMALL 6
#define SFX_EXPLO_BIG   7
#define SFX_EXPLO_HUGE  8
#define SFX_CRASH       9
#define SFX_AA_MG       10
#define SFX_AA_GUN      11
#define SFX_FLAK        12
#define SFX_RIFLE       13
#define SFX_DIE         14      /* a soldier is hit */
#define N_SFX           15

void sfx_init(void);
void __fastcall__ sfx(u8 id);           /* starts at the next frame */
void __fastcall__ sfx_at(u8 id);        /* only if g_x is near the view */

/* the running sounds, as SID frequencies; 0 = silent. The interrupt
 * takes them over when snd_new is set. */
extern u16 snd_engine, snd_siren, snd_fall, snd_horn;
extern u8 snd_new;

extern u16 snd_wail;                    /* the siren, 0-2048; soldiers hear it too */

void sound_start(void);
void sound_tick(void);
void sound_off(void);                  /* every other tick */

#endif
