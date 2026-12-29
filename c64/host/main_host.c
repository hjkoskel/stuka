/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * main_host.c -- the game on the PC, without a window:
 *   stuka64_host [--ticks N] [--trace N] [--input FILE] [--every N] [--shot FILE.ppm]
 *                [--screen FILE] [--mission FILE] [--plane N] [--menu 1]
 * --menu 1 begins in the menu, which gets the first ticks of the input.
 * --trace N prints the flight every N ticks.
 * --dump N prints all simulation variables in hex from tick N on.
 * --every N prints "tick checksum picture" every N ticks, as vicedrive.py does.
 * --screen writes screens A and B, the characters and the mission memory.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../game/display.h"
#include "../game/game.h"
#include "../game/hw.h"
#include "../game/camera.h"
#include "../game/fighters.h"
#include "../game/flight64.h"
#include "../game/ground.h"
#include "../game/player64.h"
#include "../game/arms64.h"
#include "../game/crater.h"
#include "../game/disk.h"
#include "../game/menu.h"
#include "../game/mission64.h"
#include "../game/sound64.h"
#include "../game/weapons64.h"
#include "hw_host.h"

static int flying(void) {
    int i, n = 0;
    for (i = 0; i < N_PROJ; i++)
        n += pr_type[i] != 0;
    return n;
}

int main(int argc, char **argv) {
    const char *input = NULL, *shot = NULL, *screen = NULL;
    static char chosen[64];
    long ticks = 100, every = 0, trace = 0, dump = 0, plane = -1, menu = 0, t;
    int i, n;

    for (i = 1; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "--ticks"))
            ticks = atol(argv[i + 1]);
        else if (!strcmp(argv[i], "--every"))
            every = atol(argv[i + 1]);
        else if (!strcmp(argv[i], "--trace"))
            trace = atol(argv[i + 1]);
        else if (!strcmp(argv[i], "--dump"))
            dump = atol(argv[i + 1]);
        else if (!strcmp(argv[i], "--input"))
            input = argv[i + 1];
        else if (!strcmp(argv[i], "--shot"))
            shot = argv[i + 1];
        else if (!strcmp(argv[i], "--screen"))
            screen = argv[i + 1];
        else if (!strcmp(argv[i], "--mission"))
            host_mission_path = argv[i + 1];
        else if (!strcmp(argv[i], "--plane"))
            plane = atol(argv[i + 1]);
        else if (!strcmp(argv[i], "--menu"))
            menu = atol(argv[i + 1]);
        else
            break;
    }
    if (i < argc) {
        fprintf(stderr, "stuka64_host: bad option %s\n", argv[i]);
        return 2;
    }
    if (!host_input_open(input)) {
        fprintf(stderr, "stuka64_host: cannot read %s\n", input);
        return 2;
    }
    hw_init();
    host_font();
    if (menu) {
        menu_main(1);
        for (i = 0; load_mission[i + 1]; i++)
            load_mission[i] = (char)tolower((unsigned char)load_mission[i + 1]);
        load_mission[i] = 0;
        sprintf(chosen, "build/missions/%.7s.bin", load_mission);
        host_mission_path = chosen;
        plane = load_plane;
    }
    host_load((int)plane);
    game_init();
    game_show();
    hw_sync();
    for (t = 1; t <= ticks && !g_over; t++) {
        hw_wait_tick();
        game_world();
        hw_wait_input();
        tick_input();
        if (!host_pokes(input, t - 1))
            return 2;
        game_tick();
        game_draw();
        for (i = n = 0; i < N_FI; i++)
            n += fi_st[i] != FS_FREE;
        if (n != fi_n) {
            fprintf(stderr, "stuka64_host: tick %ld: %d fighters, but fi_n is %d\n", t, n, fi_n);
            return 1;
        }
        if (trace && t % trace == 0)
            printf("t=%ld x=%d alt=%d kmh=%d ang=%d dive=%d g=%.1f bo=%d thr=%d ud=%d gnd=%d st=%d br=%d ap=%d hp=%d dead=%d cam=%d,%d rds=%d bombs=%d+%d proj=%d score=%d cols=%d chars=%d sfx=%d\n",
                   t, fl_x, flight_alt(), fl_speed / 6, (int)(fl_ang * 360L >> 16), pl_dive, fl_g / 256.0, fl_blackout,
                   fl_throttle, fl_ud, fl_ground, fl_stalled, fl_brakes, pl_autopull, pl_airframe, pl_dead, cam_x, cam_y,
                   ar_rounds[0], ar_centre != NONE, ar_wings, flying(), pl_score, cr_next - cr_first, dc_n, host_last_sfx);
        for (i = 0; trace && t % trace == 0 && i < N_FI; i++)
            if (fi_st[i] != FS_FREE)
                printf("  fighter %d: type %d state %d x=%d alt=%d ang=%d speed=%d hp=%d ammo=%d target=%d dist=%d\n", i, fi_type[i],
                       fi_st[i], fi_xl[i] | fi_xh[i] << 8,
                       ground_y((s16)(fi_xl[i] | fi_xh[i] << 8)) - (fi_yl[i] | fi_yh[i] << 8), fi_ang[i],
                       fi_sl[i] | fi_sh[i] << 8, fi_hp[i], fi_ammo[i], fi_tgt[i], fi_dist[i]);
        if (dump && t >= dump)
            host_dump();
        if (every && (t % every == 0 || g_over))
            printf("%ld %08lx %08lx\n", t, host_checksum(), picture_checksum());
    }
    if (shot && !disp_write_ppm(shot))
        return 1;
    if (screen) {
        FILE *f = fopen(screen, "wb");
        if (!f)
            return 1;
        for (i = 0; i < 4096; i++)
            fputc(disp_peek((u16)(SCREEN_A + i)), f);
        fwrite(mission_mem, 1, MISSION_SIZE, f);
        fclose(f);
    }
    return 0;
}
