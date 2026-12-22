/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* display_host.c -- the display seam over the fake VIC-II */

#include <stdio.h>
#include "../game/display.h"
#include "vicii.h"

static vicii_t vic;
static u8 rgb[320 * 200 * 3];

void disp_init(void) {
    vicii_init(&vic);
    vicii_poke(&vic, 0xDD00, 0x00);         /* bank 3, as hw_init() */
}

void disp_poke(u16 addr, u8 val) { vicii_poke(&vic, addr, val); }
u8 disp_peek(u16 addr) { return vicii_peek(&vic, addr); }
void disp_ram_begin(void) { vic.ram_under_io = 1; }
void disp_ram_end(void) { vic.ram_under_io = 0; }
void disp_advance(u32 cycles) { vicii_advance(&vic, cycles); }

int disp_write_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    int ok;
    if (!f)
        return 0;
    vicii_render(&vic, rgb);
    fprintf(f, "P6\n320 200\n255\n");
    ok = fwrite(rgb, 1, sizeof(rgb), f) == sizeof(rgb);
    return fclose(f) == 0 && ok;
}
