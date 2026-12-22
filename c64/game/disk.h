/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * disk.h -- files on the disk (C64PORTPLAN.md section 14.3), and what is
 * loaded when. C64: game/disk.s. Host: host/disk_host.c.
 */

#ifndef STUKA64_DISK_H
#define STUKA64_DISK_H

#include "types64.h"

/* file names, filled in by the menu; up to 6 characters */
extern char load_mission[8];            /* "m1-01" */
extern char load_aircraft[4];           /* "a00": its number, two digits */
extern u8 load_plane;                   /* the same number */
extern u8 aircraft_at_hand;             /* the one in memory, or 0xFF */

extern u8 disk_fast;                    /* the fast loader: 1 works, 0 not possible, 0xFF
                                           not yet tried */
void disk_boot(void);                   /* finds the drive we came from */
void drive_start(void);                 /* with the menu (drive.s): starts the fast loader; */
void drive_stop(void);                  /* ends it, for the KERNAL. hw_init() must follow */
/* Unpacks a file to its place (tools/pack.py); 0 = no error. hw_init() must
 * follow */
u8 __fastcall__ disk_load(const char *name);

void flow_menu(void);                   /* loads the menu and runs it */
u8 flow_load(void);                     /* mission, aircraft, enemies; 0 = ready to fly */
void fighters_load(void);               /* after game_init(), which was where
                                           their pictures go; before any drawing */

#endif
