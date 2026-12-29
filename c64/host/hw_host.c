/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * hw_host.c -- hw.h for the host: input comes from a recording, a text
 * file with one line per change: "<tick> <in_bits> <in_presses> <in_keys>",
 * in_* in hex. Presses count for that tick only; the rest is held.
 * tools/vicedrive.py plays the same files in VICE.
 * A line "! <tick> <name> <value>" sets a variable of simstate.h (decimal)
 * at the start of that tick, so a test can begin in the air.
 */

#include <stdio.h>
#include "../game/display.h"
#include "../game/hw.h"
#include "hw_host.h"

u8 in_bits, in_presses, in_keys, late_ticks, lost_frames, in_late;

static FILE *rec;
static long now, next_tick = -1;
static unsigned next_bits, next_presses, next_keys;

static int read_next(void) {
    char line[256];
    while (rec && fgets(line, sizeof(line), rec)) {
        if (line[0] == '#' || line[0] == '!' || line[0] == '\n')
            continue;
        if (sscanf(line, "%ld %x %x %x", &next_tick, &next_bits, &next_presses, &next_keys) != 4)
            return 0;
        return 1;
    }
    next_tick = -1;
    return 1;
}

int host_input_open(const char *path) {
    if (rec)
        fclose(rec);
    now = 0;
    next_tick = -1;
    in_bits = in_presses = in_keys = 0;
    rec = path ? fopen(path, "r") : NULL;
    return path ? rec != NULL && read_next() : 1;
}

u8 hw_init(void) {
    disp_init();
    return 1;
}

void hw_sync(void) { late_ticks = 0; }

void hw_wait_flip(void) { }
void hw_wait_input(void) { }
void hw_wait_tick(void) { disp_advance(2UL * 312 * 63); }

void tick_input(void) {
    in_presses = 0;
    while (next_tick == now) {
        in_bits = (u8)next_bits;
        in_presses = (u8)next_presses;
        in_keys = (u8)next_keys;
        if (!read_next())
            next_tick = -1;
    }
    ++now;
}
