/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* main_c64.c -- C64 entry point: menu, mission, menu, ... */

#include "disk.h"
#include "display.h"
#include "game.h"
#include "hw.h"
#include "menu.h"

u8 menu_error = 0, menu_flown = 0, menu_mission = 0;
u16 menu_unsaved = 0;
u8 opt_flags = 0;
u16 g_seed = 0x5A3C;             /* the tests' */

int main(void) {
    disk_boot();
    for (;;) {
        do {
            flow_menu();                /* tools/vicedrive.py cuts in here */
            menu_error = flow_load();
        } while (menu_error);
        game_init();
        game_show();
        hw_sync();
        do {
            hw_wait_tick();
            game_world();
            hw_wait_input();
            tick_input();
            game_tick();
            game_draw();
        } while (!g_over);
        disp_poke(0xD418, 0);           /* silence */
        disp_poke(0xD011, 0x0B);
        menu_flown = 1;
    }
    return 0;
}
