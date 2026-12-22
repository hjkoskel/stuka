/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* hud64.h -- the three HUD rows. One field is redrawn
 * per call, every other tick. */

#ifndef STUKA64_HUD64_H
#define STUKA64_HUD64_H

#include "types64.h"

void hud_start(void);
void hud_draw(void);
void hud_line(const char *s);           /* at once */
void hud_message(const char *s);        /* shown for about 3 seconds */

#endif
