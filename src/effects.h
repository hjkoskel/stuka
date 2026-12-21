/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* effects.h -- explosions, smoke, fire, debris (purely visual).
   Effects use fx_rand(), never rng_*, so they cannot change the
   simulation. Positions are world 24.8. */

#ifndef STUKA_EFFECTS_H
#define STUKA_EFFECTS_H

#include "types.h"

#define MAX_EFFECTS 600

#define FX_EXPLOSION 1
#define FX_SMOKE     2
#define FX_DEBRIS    3
#define FX_FLAME     4
#define FX_SPLASH    5
#define FX_DUST      6
#define FX_FIRE      7     /* long-lived emitter: flames + smoke */
#define FX_FLASH     8     /* muzzle flash */
#define FX_SPARK     9
#define FX_FLAK     10     /* AA burst: flash, then a lingering black puff */
#define FX_LABEL    11     /* a word rising from a hit */
#define FX_RICOCHET 12     /* a shell glancing off armour */

#define LABEL_RICOCHET 1
#define LABEL_HIT      2
#define LABEL_KILL     3

void effects_clear(void);
void effects_tick(void);
void effects_draw(int cam_x, int cam_y);
void effects_draw_labels(int cam_x, int cam_y);   /* on the UI layer */
int  effects_count(int type);                     /* live effects of a type, 0 = any */

void fx_explosion(s32 x, s32 y, int size);     /* size = blast radius px */
void fx_smoke(s32 x, s32 y, int size, int dark);
void fx_debris(s32 x, s32 y, int count, int speed, u8 color);
void fx_splash(s32 x, s32 y, int size);
void fx_dust(s32 x, s32 y, int size);
void fx_fire(s32 x, s32 y, int width, int ticks);
void fx_flash(s32 x, s32 y);
void fx_spark(s32 x, s32 y);
void fx_label(s32 x, s32 y, int label);         /* LABEL_* */
void fx_ricochet(s32 x, s32 y, s32 vx, s32 vy); /* 24.8 per tick */
void fx_flak(s32 x, s32 y, int size);

/* screen shake and flash requests, read by the renderer */
extern int fx_shake;
extern int fx_flash_level;
extern int fx_hurt;          /* red tint after hits, 0..256 */

#endif
