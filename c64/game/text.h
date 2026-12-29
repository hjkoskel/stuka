/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* text.h -- hires text with the HUD font (screen codes 0-63), for the
 * menus. C64: game/text.s, in the menu's file. Host: host/text_host.c. */

#ifndef STUKA64_TEXT_H
#define STUKA64_TEXT_H

#include "types64.h"

#define AT(col, row) ((row) * 40 + (col))

extern u8 text_c;                           /* the colour of what follows */

void text_mode(void);                       /* a black text screen, off until text_on() */
void text_on(void);
void __fastcall__ text_at(u16 at);          /* AT(column, row) */
void __fastcall__ text_row(u8 row);         /* column 1 of this row */
void __fastcall__ text_tab(u8 col);         /* a column of the row set last */
void __fastcall__ text_puts(const char *s);
void __fastcall__ text_char(u8 c);
/* text at an address of the C64 up to a 0 or a 1; returns what follows it */
u16 __fastcall__ text_from(u16 from);
void __fastcall__ text_num(u16 value);      /* 5 columns, blanks in front */
void __fastcall__ text_clear(u8 rows);      /* from the beginning of this row on */

u8 menu_keys(void);                         /* cursor keys and RETURN as IN_* bits */

#endif
