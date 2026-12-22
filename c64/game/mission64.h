/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* mission64.h -- the mission file at $A000 (written by tools/mkmission.py) */

#ifndef STUKA64_MISSION64_H
#define STUKA64_MISSION64_H

#include "types64.h"

#define MISSION_SIZE 8192

#ifdef __CC65__
#define mission_mem ((u8 *)0xA000)
#define MISSION_AT 0xA000u
#define M16(o) (*(u16 *)(0xA000 + (o)))
#else
extern u8 mission_mem[MISSION_SIZE];
#define MISSION_AT 0u
#define M16(o) ((u16)(mission_mem[o] | mission_mem[(o) + 1] << 8))
#endif
#define M8(o) (mission_mem[o])

#define MF_NCOLS      1
#define MF_BAND_TOP   2
#define MF_BAND_ROWS  3
#define MF_WIDTH      4
#define MF_DEEP       6
#define MF_NCLOUDS    7
#define MF_CLOUD_COL  8
#define MF_GROUND_COL 10
#define MF_SURFACE    12
#define MF_NBANDS     13
#define MF_ZONE_Y     14
#define MF_START_X    16
#define MF_HOME_X0    18
#define MF_HOME_X1    20
#define MF_MAP        22
#define MF_CHARS      24
#define MF_COLS       26
#define MF_HEIGHTS    28
#define MF_FLAGS      30
#define MF_CLOUDS     32
#define MF_SHAPES     34
#define MF_NCHARS     36
#define MF_BANDS      38
#define MF_NOBJECTS   59
#define MF_OBJECTS    60
#define MF_FREE_COL   62        /* free columns from here to MF_NCOLS */
#define MF_PLANE      63
#define MF_NVEH       64
#define MF_VEHICLES   65
#define MF_NMEN       67
#define MF_MEN        68
#define MF_NEVENTS    70        /* rules.h */
#define MF_NGOALS     71
#define MF_STRIP      72
#define MF_SAY_START   73
#define MF_SAY_RETURN  75
#define MF_SAY_WON     77
#define MF_SAY_LOST    79
#define MF_SAY_PARTIAL 81
#define MF_WATER      83        /* characters from here to 115 are waves */
#define MF_GO_TYPE    84        /* arrays of 4; words: all low bytes first */
#define MF_GO_TAG     88
#define MF_GO_COUNT   92
#define MF_GO_X0      96
#define MF_FTYPES     104       /* fighters.h */
#define MF_FTYPE_AT   105
#define MF_ESCORT     107
#define MF_BARE       108
#define MF_FSET       110       /* their pictures: 0 none, or a set (tools/fighters64.py); bit 7:
                                   16 headings, not 32 */
#define MF_FPARKED    111
#define MF_GO_DONE    112
#define MF_GO_FAILED  120
#define MF_EV_TRIGGER 128       /* arrays of 16 */
#define MF_EV_A       144
#define MF_EV_B       176
#define MF_EV_ACTION  208
#define MF_EV_ARG     224


#endif
