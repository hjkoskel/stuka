/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* text_host.c -- C reference of game/text.s */

#include "../game/display.h"
#include "../game/text.h"

u8 text_c = 1;
static u16 at, from;

void text_mode(void) {
    disp_poke(0xD011, 0x0B);                /* off while drawing */
    disp_poke(0xD020, 0);
    disp_poke(0xD021, 0);
    at = 0;
    text_clear(25);
    disp_poke(0xD016, 0xC8);
    disp_poke(0xD018, 0x0E);                /* screen $C000, font $F800 */
}

u8 menu_keys(void) {
    return 0;
}

void text_on(void) {
    disp_poke(0xD011, 0x1B);
}

void text_at(u16 where) {
    at = where;
}

void text_row(u8 row) {
    from = row * 40;
    at = from + 1;
}

void text_tab(u8 col) {
    at = from + col;
}

void text_char(u8 c) {
    disp_poke((u16)(SCREEN_A + at), c & 0x3F);
    disp_poke((u16)(COLOUR_RAM + at), text_c);
    at++;
}

void text_clear(u8 rows) {
    u16 old = at, i;
    for (i = 0; i < rows * 40; i++)
        text_char(' ');
    at = old;
}

void text_puts(const char *s) {
    while (*s)
        text_char((u8)*s++);
}

u16 text_from(u16 a) {
    while (disp_peek(a) > 1)
        text_char(disp_peek(a++));
    return (u16)(a + 1);
}

void text_num(u16 value) {
    u16 tens = 10000;
    u8 any = 0;
    for (; tens; tens /= 10) {
        u8 d = (u8)(value / tens % 10);
        any |= d || tens == 1;
        text_char(any ? '0' + d : ' ');
    }
}
