/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* checksum.c -- CRC-32 over simstate.h, little-endian as in C64 memory */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../game/effects64.h"
#include "../game/aa64.h"
#include "../game/aim.h"
#include "../game/arms64.h"
#include "../game/crater.h"
#include "../game/display.h"
#include "../game/fighters.h"
#include "../game/game.h"
#include "../game/math64.h"
#include "../game/men64.h"
#include "../game/player64.h"
#include "../game/sound64.h"
#include "../game/rules.h"
#include "../game/units64.h"
#include "../game/vehicles.h"
#include "../game/view.h"
#include "../game/weapons64.h"
#include "hw_host.h"

static unsigned long crc_bytes(unsigned long crc, unsigned long value, int size) {
    int i, b;
    for (i = 0; i < size; i++) {
        crc ^= value & 0xFF;
        value >>= 8;
        for (b = 0; b < 8; b++)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320UL : 0);
    }
    return crc;
}

unsigned long host_checksum(void) {
    unsigned long crc = 0xFFFFFFFFUL;
    int i;
#define SIM_VAR(type, name, count) \
    for (i = 0; i < (count); i++) \
        crc = crc_bytes(crc, (unsigned long)((const type *)&name)[i], sizeof(type));
#include "../game/simstate.h"
#undef SIM_VAR
    return crc ^ 0xFFFFFFFFUL;
}

void host_dump(void) {
    int i, b;
#define SIM_VAR(type, name, count) \
    for (i = 0; i < (count); i++) \
        for (b = 0; b < (int)sizeof(type); b++) \
            printf("%02x", (unsigned)(((const type *)&name)[i] >> (8 * b)) & 0xFF);
#include "../game/simstate.h"
#undef SIM_VAR
    printf("\n");
}

int host_pokes(const char *path, long tick) {
    char line[128], name[64];
    long t, v, k;
    char *plus;
    FILE *f = path ? fopen(path, "r") : NULL;
    while (f && fgets(line, sizeof(line), f)) {
        if (sscanf(line, "! %ld %63s %ld", &t, name, &v) != 3 || t != tick)
            continue;
        plus = strchr(name, '+');           /* an array's element: name+3 */
        k = plus ? atol(plus + 1) : 0;
        if (plus)
            *plus = 0;
#define SIM_VAR(type, var, count) \
        if (!strcmp(name, #var)) { \
            ((type *)&var)[k] = (type)v; \
            name[0] = 0; \
        }
#include "../game/simstate.h"
#undef SIM_VAR
        if (name[0])
            return fprintf(stderr, "stuka64_host: no variable %s\n", name), 0;
    }
    if (f)
        fclose(f);
    return 1;
}

/* The pixels of both screens: each cell's glyph, and the panel's characters.
 * The character numbers themselves do not matter here. */
unsigned long picture_checksum(void) {
    unsigned long crc = 0xFFFFFFFFUL;
    int s, i, k;
    for (s = 0; s < 2; s++)
        for (i = 0; i < 24 * 40; i++) {
            u8 c = disp_peek((u16)((s ? SCREEN_B : SCREEN_A) + i));
            if (i >= HUD_ROW * 40)
                crc = crc_bytes(crc, c, 1);
            else if (i % 40 < 39)
                for (k = 0; k < 8; k++)
                    crc = crc_bytes(crc, disp_peek((u16)(FIELD_CHR + c * 8 + k)), 1);
        }
    return crc ^ 0xFFFFFFFFUL;
}
