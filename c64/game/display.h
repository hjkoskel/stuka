/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * display.h -- the game's only way to the VIC-II (after MELEE64's display
 * seam). On the C64 these are plain loads and stores; on the host they go
 * to the fake VIC-II (host/vicii.c), which has the same address space.
 */

#ifndef STUKA64_DISPLAY_H
#define STUKA64_DISPLAY_H

#include "types64.h"

#ifdef __CC65__
#define disp_poke(addr, val) (*(volatile u8 *)(addr) = (u8)(val))
#define disp_peek(addr)      (*(volatile u8 *)(addr))
/* Between begin and end, $D000-$DFFF is RAM. Interrupts stay on: the
 * handler banks I/O in for itself and restores $01. */
#define disp_ram_begin()     (*(volatile u8 *)0x01 = 0x34)
#define disp_ram_end()       (*(volatile u8 *)0x01 = 0x35)
#else
void disp_init(void);
void disp_poke(u16 addr, u8 val);
u8   disp_peek(u16 addr);
void disp_ram_begin(void);
void disp_ram_end(void);
void disp_advance(u32 cycles);
int  disp_write_ppm(const char *path);
#endif

/* memory map (C64PORTPLAN.md section 8) */
#define SCREEN_A   0xC000u
#define SCREEN_B   0xC400u
#define FIELD_CHR  0xC800u
#define FONT_CHR   0xF800u
#define COLOUR_RAM 0xD800u

#endif
