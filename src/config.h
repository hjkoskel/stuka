/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* config.h -- global constants */

#ifndef STUKA_CONFIG_H
#define STUKA_CONFIG_H

#define SCREEN_W 320
#define SCREEN_H 200
#define HUD_H    16              /* the panel, in UI pixels */
/* VIEW_W, VIEW_H (the world view) depend on the display mode: gfx.h */

#define TICK_HZ  30

/* World: scrolls on both axes. Only the bottom STRIP_H rows hold terrain. */
#define WORLD_H     1024
#define STRIP_H     256
#define STRIP_TOP   (WORLD_H - STRIP_H)
#define MAX_LEVEL_W 16000

/* The altimeter shows ALT_SCALE metres per world pixel (vertical only). */
#define ALT_SCALE 6

/* speed units -> km/h for display */
#define KMH_DIV 6

#define DATA_DIR "data/"

/* the release, from the file VERSION (make and tools/release.sh pass it) */
#ifndef STUKA_VERSION
#define STUKA_VERSION "dev"
#endif

#endif
