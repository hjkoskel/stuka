/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* replay.h -- recording and playing back a sortie.

   The simulation is deterministic, so a sortie is fully described by how
   it started (mission, aircraft, the settings the simulation reads) and
   the input of every tick. Only changes are stored. A checksum of the
   final state shows whether a playback reproduced the sortie exactly.

   The file is text:
     # Stuka replay
     version 1
     mission 1-01          plane ju87b2
     difficulty 0          autopull 1          aim_aid 0
     defences 1            air -1 0            wave -
     ticks 2400            crc 1a2b3c4d
     i <tick> <held> <pressed>      (hex; held lasts, pressed is one tick)
     v <tick> <width>               (the simulated view width from here)  */

#ifndef STUKA_REPLAY_H
#define STUKA_REPLAY_H

#include "types.h"
#include "plat.h"

#define REPLAY_VERSION    1
#define MAX_REPLAY_EVENTS 30000

/* the flight controls, and the menu keys of the aircraft dialog after a
   landing (the simulation reads them nowhere else) */
#define REPLAY_INPUT_MASK (ACT_PULL | ACT_PUSH | ACT_FLIP | ACT_THR_UP | ACT_THR_DOWN | ACT_FIRE | \
                           ACT_BOMB | ACT_BRAKES | ACT_PAUSE | ACT_AUTOPULL | ACT_DEBUG2 | ACT_DEBUG3 | \
                           ACT_UP | ACT_DOWN | ACT_CONFIRM | ACT_MENU)

typedef struct {
    u32 tick;
    u8 kind;             /* 'i' input, 'v' view width */
    u32 a, b;
} ReplayEvent;

typedef struct {
    /* how the sortie started */
    char mission[16];
    char plane[16];
    int difficulty, autopull, aim_aid;
    int defences;        /* 0: --no-defences */
    int air_x, air_alt;  /* air_x < 0: on the runway */
    char wave[48];       /* "" = none */
    /* what happened */
    u32 ticks;
    u32 crc;
    int nevents;
    int truncated;       /* ran out of room: cannot be played to the end */
    ReplayEvent ev[MAX_REPLAY_EVENTS];
} Replay;

/* the last recorded sortie, and the one being played */
extern Replay replay_last;

/* a checksum of the simulation's state */
u32  replay_checksum(void);

/* recording into replay_last; the header fields are filled by the caller */
void replay_record_begin(void);
void replay_record_tick(u32 held, u32 pressed, int view_w);
void replay_record_end(void);       /* stores ticks and the checksum */
int  replay_recording(void);

/* playback of r: replay_play_tick() gives the input of the next tick and
   the view width to simulate; 0 once every tick has been played */
void replay_play_begin(const Replay *r);
int  replay_play_tick(InputState *in, int *view_w);
int  replay_playing(void);
u32  replay_play_done(void);        /* ticks played so far */
void replay_play_end(void);

int  replay_save(const Replay *r, const char *path);
int  replay_load(Replay *r, const char *path);

#endif
