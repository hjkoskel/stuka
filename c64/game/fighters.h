/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * fighters.h -- Soviet fighters, the Il-2, German escorts, and the
 * Stuka's rear gunner (src/fighters.c, src/gunner.c on the PC).
 *
 * A fighter moves every tick, turns and accelerates every 2nd and thinks
 * every 4th: then it chooses where to point (fi_want), and may fire. Its
 * flight numbers are tables over the speed, in the mission file, made by
 * tools/fighters64.py. Angles are bytes: 0 right, 64 up. It always flies
 * belly down. Fighter against fighter is decided by dice; only what flies
 * between them and the Stuka are real rounds.
 */

#ifndef STUKA64_FIGHTERS_H
#define STUKA64_FIGHTERS_H

#include "types64.h"

#define N_FI 6

#define FS_FREE    0
#define FS_TAKEOFF 1
#define FS_CLIMB   2
#define FS_CHASE   3
#define FS_EXTEND  4            /* breaks off after a pass */
#define FS_LEAVE   5            /* out of ammunition, or nobody left to fight */
#define FS_FALLING 6            /* shot down */
#define FS_ESCORT  7            /* in formation with the player */
#define FS_STRIKE  8            /* Il-2: against our ground units */

#define FF_STALL  0x01          /* the nose goes down until it is fast again */
#define FF_COMMIT 0x02          /* on its attack run: no more care about the gunner */
#define FF_CLIMB  0x04          /* broke off above the Stuka: climbs clear */
#define FF_LEFT   0x08          /* circles to the left now */
#define FF_GROUND 0x40
#define FF_GERMAN 0x80

/* a type's record in the mission file */
#define FT_FILE   0
#define FT_HP     1
#define FT_POINTS 2
#define FT_TACTIC 3             /* 0 turning fight, 1 diving passes, 2 ground attack */
#define FT_SHOTS  4
#define FT_DAMAGE 5
#define FT_VSTALL 6
#define FT_BOMBS  8
#define FT_GERMAN 9
#define FT_DOWN   10            /* messages: shot down by the player, */
#define FT_LOST   12            /* by others */
#define FT_FULL   16            /* by speed / 128: acceleration / 2 at full throttle, */
#define FT_DRAG   58            /* without, */
#define FT_RATE   100           /* and what it can turn in 2 ticks */
#define FT_SIZE   142
#define FT_SPEEDS 42

extern u8 fi_n;                 /* how many there are */
extern u8 fi_st[N_FI], fi_type[N_FI], fi_flags[N_FI];
extern u8 fi_xf[N_FI], fi_xl[N_FI], fi_xh[N_FI];        /* 16.8, as projectiles */
extern u8 fi_yf[N_FI], fi_yl[N_FI], fi_yh[N_FI];
extern u8 fi_vxl[N_FI], fi_vxh[N_FI], fi_vyl[N_FI], fi_vyh[N_FI];
extern u8 fi_sl[N_FI], fi_sh[N_FI];     /* speed, in the PC's units */
extern u8 fi_ang[N_FI], fi_want[N_FI], fi_thr[N_FI];
extern u8 fi_hp[N_FI], fi_ammo[N_FI], fi_burst[N_FI], fi_pause[N_FI];
extern u8 fi_t[N_FI];           /* thoughts (4 ticks) in this state */
extern u8 fi_tgt[N_FI];         /* the fighter, or unit, it is after; NONE: the player */
extern u8 fi_unit[N_FI];        /* parked, it was this unit; else NONE */
extern u8 fi_dist[N_FI];        /* to its target, at most 255 */
extern u8 fi_near[N_FI];        /* 1: close to the player */
extern u8 fi_pass[N_FI];        /* shots of this pass */
extern u8 fi_cone[N_FI];        /* thoughts before the rear gun */
extern u8 fi_slot[N_FI], fi_bombs[N_FI], fi_wait[N_FI], fi_flash[N_FI];
extern u8 fi_kills;             /* the player's */
extern u8 rg_ammo;              /* the rear gunner's bursts */

void fighters_start(void);
void fighters_tick(void);
void fighters_draw(void);       /* before fx_draw(), which gets the other sprites */
void fighters_hits(void);       /* the player's rounds, after proj_step() */
u8   __fastcall__ fighters_wave(u16 what);      /* an event's; 0: no room for all now */

#endif
