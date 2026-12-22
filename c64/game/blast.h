/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* blast.h -- explosions: damage, crater, picture, sound
 * (game_explosion() in src/game.c) */

#ifndef STUKA64_BLAST_H
#define STUKA64_BLAST_H

#include "types64.h"

void blast_start(void);
/* game/impact.s; reference: host/impact_host.c. Places are g_x, g_y. */
void __fastcall__ blast(u8 radius);     /* damage: un_dmg */
/* a fuel or ammunition store goes up a moment later: chain reactions run
 * one per tick instead of recursing */
void __fastcall__ blast_later(u8 radius);
void blast_tick(void);
void __fastcall__ bomb_impact(u8 k);    /* the bomb hit_i[k] has hit hit_what[k] */

#endif
