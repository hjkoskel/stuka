/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* sfx_host.c -- the host has no SID; --trace shows the last effect */

#include "../game/sound64.h"
#include "../game/camera.h"
#include "../game/ground.h"
#include "hw_host.h"

u16 snd_engine, snd_siren, snd_fall, snd_horn;
u8 snd_new;
int host_last_sfx = -1;

void sfx_init(void) { host_last_sfx = -1; }
void sfx(u8 id) { host_last_sfx = id; }

void sfx_at(u8 id) {
    int d = g_x - cam_x;
    if (d > -500 && d < 800)
        sfx(id);
}
