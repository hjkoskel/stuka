/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * hw.h -- machine set-up, tick timing and input.
 * C64: game/irq.s. Host: host/hw_host.c, input from a recording.
 */

#ifndef STUKA64_HW_H
#define STUKA64_HW_H

#include "types64.h"

/* in_bits: the joystick in port 2 */
#define IN_UP    0x01
#define IN_DOWN  0x02
#define IN_LEFT  0x04
#define IN_RIGHT 0x08
#define IN_FIRE  0x10

/* in_keys: only keyboard columns 5-7, which the joystick never pulls */
#define KEY_PLUS  0x01
#define KEY_MINUS 0x02
#define KEY_SPACE 0x04
#define KEY_CBM   0x08
#define KEY_STOP  0x10
#define KEY_1     0x20
#define KEY_Q     0x40

/* Simulation input. Written only by tick_input(), once per tick. */
extern u8 in_bits;
extern u8 in_presses;     /* fire presses since the last tick, 0-2 */
extern u8 in_keys;
extern u8 in_late;        /* the last tick took too long: save work that only shows. 2: by a
                           whole tick, no picture this time */
#ifdef __CC65__
#pragma zpsym("in_bits")
#pragma zpsym("in_presses")
#pragma zpsym("in_keys")
#endif

extern u8 late_ticks;     /* ticks that ended after their 2 frames */
extern u8 lost_frames;    /* and could not be made up for */

/* Switches the ROMs off, VIC bank 3 on, starts the 50 Hz interrupt.
 * Returns 0 on an NTSC machine (and starts no interrupt). */
u8 hw_init(void);

/* Restarts the tick clock, after set-up or a load. */
void hw_sync(void);

/* Waits until 2 PAL frames after the start of the last tick; not at all
 * when that is over: the next tick catches up. */
void hw_wait_tick(void);

/* Waits until the last picture is on the screen. Before any drawing. */
void hw_wait_flip(void);

/* Waits until just enough of the tick is left for flying and drawing, as
   measured lately: the stick is read as late as possible before the
   picture that shows it. */
void hw_wait_input(void);

void tick_input(void);

#endif
