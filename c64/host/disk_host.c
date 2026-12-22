/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* disk_host.c -- disk.h for the host: the files as they are in build/ */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../game/disk.h"
#include "../game/display.h"
#include "../game/fighters.h"
#include "../game/flight64.h"
#include "../game/game.h"
#include "../game/hw.h"
#include "../game/menu.h"
#include "../game/mission64.h"
#include "../game/save.h"
#include "../game/view.h"
#include "hw_host.h"

char load_mission[8], load_aircraft[4] = "a";
u8 disk_fast, load_plane, aircraft_at_hand = 0xFF, menu_error, menu_flown, menu_mission;
u16 menu_unsaved;
Save sv;
u8 opt_flags;
u16 g_seed = 0x5A3C;
const char *host_mission_path = "build/missions/1-01.bin";
u8 host_frames[4096];
extern const unsigned char hud_font[512];

static long read_file(const char *path, u8 *to, size_t max) {
    FILE *f = fopen(path, "rb");
    long n;
    if (!f)
        return -1;
    n = (long)fread(to, 1, max, f);
    fclose(f);
    return n;
}

static void die(const char *path) {
    fprintf(stderr, "stuka64_host: cannot read %s\n", path);
    exit(1);
}

u8 disk_load(const char *name) {
    static u8 data[8192];
    char path[64];
    long i, n;
    sprintf(path, "build/missions/%.8s.%s", name + 1, name[0] == 'b' ? "brf" : "bin");
    for (i = 15; path[i]; i++)
        path[i] = (char)tolower((unsigned char)path[i]);
    n = read_file(path, data, sizeof(data));
    for (i = 0; i < n; i++)
        disp_poke((u16)((name[0] == 'b' ? 0xE000 : 0xA000) + i), data[i]);
    return n < 0 ? 4 : 0;
}

void drive_start(void) {
}

void drive_stop(void) {
}

void music_start(u8 tune) {
    (void)tune;
}

u8 save_read(void) {
    return 4;
}

u8 save_write(void) {
    return 0;
}

/* the mission in host_mission_path and its aircraft, or load_plane if plane >= 0 */
void host_load(int plane) {
    char path[64];
    int i, k, n;
    if (read_file(host_mission_path, mission_mem, MISSION_SIZE) < 256)
        die(host_mission_path);
    load_plane = plane >= 0 ? (u8)plane : M8(MF_PLANE);
    sprintf(path, "build/aircraft/%02d.bin", load_plane);
    if (read_file(path, host_frames, sizeof(host_frames)) != 4096)
        die(path);
    fd = plane_data[load_plane];
    aircraft_at_hand = load_plane;
    disp_ram_begin();
    for (i = 0; i < 4096; i++)
        disp_poke((u16)(0xD000 + i), host_frames[i]);
    disp_ram_end();
    /* the enemies' frames: 32 headings each, or 16 */
    for (k = 0; k < M8(MF_FTYPES); k++) {
        n = M8(MF_FSET) & 0x80 ? 0x400 : 0x800;
        sprintf(path, "build/fighters/%c%02d.bin", n == 0x400 ? 'f' : 'e', M8(M16(MF_FTYPE_AT) + k * FT_SIZE));
        if (read_file(path, host_frames, sizeof(host_frames)) != n)
            die(path);
        for (i = 0; i < n; i++)
            disp_poke((u16)(0xE000 + k * n + i), host_frames[i]);
    }
}

/* what game/himem.s does */
void host_font(void) {
    int i;
    for (i = 0; i < 512; i++)
        disp_poke((u16)(FONT_CHR + i), hud_font[i]);
}

void fighters_load(void) {
    int i;
    for (i = 0; i < HUD_ROW * 40; i++)
        disp_poke((u16)(SCREEN_B + i), 0);
}
