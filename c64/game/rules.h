/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * rules.h -- the mission's goals and events (src/mission.c on the PC).
 * Units are counted by tag when they arrive and when they are lost, so the
 * goals only compare numbers. C64: game/rules.s. Host: host/rules_host.c.
 */

#ifndef STUKA64_RULES_H
#define STUKA64_RULES_H

#include "types64.h"

#define RES_NONE    0
#define RES_WON     1
#define RES_PARTIAL 2           /* everything done, but the aircraft is lost */
#define RES_FAILED  3

#define N_GOALS  4
#define N_EVENTS 16
#define GOAL_DESTROY 0
#define GOAL_STOP    1
#define GOAL_PROTECT 2
#define GOAL_LAND    4

extern u8 ms_result, ms_lost;           /* RES_*; it ended with the loss of the aircraft */
extern u8 ms_goal[N_GOALS];             /* 0 open, 1 done, 2 failed */
extern u8 ms_fired[N_EVENTS];
extern u8 ms_alarm;                     /* the enemy has been attacked */
extern u8 ms_told, ms_scan, ms_stop;
extern u8 tg_total[8], tg_dead[8];      /* units by tag; tag 0: targets */
extern u8 ms_kills;                     /* Soviet units */

void rules_start(void);                 /* after units_start() */
void rules_tick(void);
void __fastcall__ rules_lost(u8 unit);
void rules_go_on(void);                 /* with another aircraft: it is not over yet */

#endif
