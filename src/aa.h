/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* aa.h -- anti-aircraft guns: aiming with lead, firing, barrels. */

#ifndef STUKA_AA_H
#define STUKA_AA_H

#include "types.h"

extern int aa_enabled;          /* 0 = guns hold fire (tests) */

void aa_tick(void);
void aa_draw(int cam_x, int cam_y);

/* aiming error in px for a gun with base spread, at a target dist px
   away flying at speed in a dive of dive degrees */
int  aa_error(int spread, int dist, s32 speed, int dive);

#endif
