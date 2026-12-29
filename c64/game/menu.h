/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * menu.h -- the screens between two missions. The code (menu.c, text.c) is
 * loaded into the mission's window at $A000 and is overwritten when a
 * mission or an aircraft is loaded; what it remembers is resident.
 */

#ifndef STUKA64_MENU_H
#define STUKA64_MENU_H

#include "types64.h"

extern u8 menu_error;           /* of the last flow_load() */
extern u8 menu_flown;           /* a mission is over: show its results */
extern u8 menu_mission;         /* the number of the one chosen last */
#define TUNE_MENU   0           /* game/music.s; the PC's MUS_* */
#define TUNE_WON    1
#define TUNE_LOST   2
#define TUNE_NONE   0xFF
void __fastcall__ music_start(u8 tune); /* goes on if it plays already */

extern u16 menu_unsaved;        /* could not be saved: a bit per mission that was won */

/* Returns when mission and aircraft are chosen (disk.h). pal: from hw_init() */
void __fastcall__ menu_main(u8 pal);

#endif
