/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * save.h -- options, progress and high scores: the file "save" (C64PORTPLAN.md
 * section 13.3). It lies in the hidden screen while the menu runs; the menu
 * reads it whenever it is loaded.
 */

#ifndef STUKA64_SAVE_H
#define STUKA64_SAVE_H

#include "types64.h"

#define SAVE_AT      0xC400u
#define SAVE_MISSIONS 14
#define SAVE_SCORES  5
#define SAVE_VERSION 1          /* anything else: an empty file */

#define BEST_NONE    0
#define BEST_FAILED  1
#define BEST_PARTIAL 2
#define BEST_WON     3

typedef struct {                /* bytes only: the host has it, too */
    u8 version, flags;          /* OPT_* (game.h) */
    u8 name[3];                 /* the last initials */
    u8 best[SAVE_MISSIONS];
    u8 lo[SAVE_MISSIONS * SAVE_SCORES], hi[SAVE_MISSIONS * SAVE_SCORES];
    u8 who[SAVE_MISSIONS * SAVE_SCORES * 3];
} Save;

#ifdef __CC65__
#define sv (*(Save *)SAVE_AT)
#else
extern Save sv;
#endif

u8 save_read(void);             /* 0: no error. hw_init() must follow */
u8 save_write(void);            /* with the KERNAL: drive_start() and hw_init() must follow */

#endif
