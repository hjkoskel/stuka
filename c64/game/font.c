/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* font.c -- characters 0-63 of the panel and the menus; game/himem.s
 * copies them to $F800 */

#ifdef __CC65__
#pragma rodata-name (push, "FONT")
#endif
#include "font.h"
