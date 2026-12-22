/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * strip.h -- the panel's third row: news of the mission, page by page, and
 * else a map of the whole mission with home, targets, guns and the
 * aircraft. C64: game/strip.s. Host: host/strip_host.c.
 */

#ifndef STUKA64_STRIP_H
#define STUKA64_STRIP_H

#include "types64.h"

#define STRIP_W 38

void strip_start(void);
void strip_draw(void);                  /* called every 2 ticks */
void __fastcall__ news(u16 at);         /* a message in the mission file */

#endif
