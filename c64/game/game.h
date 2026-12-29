/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* game.h -- game flow, the same code on the C64 and the host */

#ifndef STUKA64_GAME_H
#define STUKA64_GAME_H

#include "types64.h"

#include "camera.h"
#include "flight64.h"
#include "player64.h"

extern u16 g_tick;
extern u8 g_over;               /* back to the menu */
extern u8 g_busy;               /* a costly tick: the HUD and new pictures of vehicles wait */

void game_show(void);           /* after it: the first picture */
void game_init(void);
void game_world(void);          /* all but the player; neither does anything in a pause */
void game_tick(void);
void game_draw(void);

/* the options (menu.c), for the whole game; 0: as it comes */
#define OPT_EASY    1           /* flak and fighters aim worse, hits do less damage */
#define OPT_MANUAL  2           /* no automatic pull-out */
#define OPT_AID     4           /* the aiming mark from the start */
#define OPT_ALL     8           /* all missions are open */
#define OPT_SILENT  16          /* no music */
extern u8 opt_flags;
extern u16 g_seed;              /* what the mission's random numbers begin with */

#endif
