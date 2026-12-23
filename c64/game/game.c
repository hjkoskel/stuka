/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* game.c -- a mission: set-up, one tick, one picture */

#include "aa64.h"
#include "aim.h"
#include "blast.h"
#include "camera.h"
#include "crater.h"
#include "disk.h"
#include "display.h"
#include "effects64.h"
#include "fighters.h"
#include "flight64.h"
#include "game.h"
#include "ground.h"
#include "hud64.h"
#include "hw.h"
#include "math64.h"
#include "men64.h"
#include "mission64.h"
#include "overlay.h"
#include "player64.h"
#include "rules.h"
#include "sound64.h"
#include "units64.h"
#include "vehicles.h"
#include "view.h"
#include "weapons64.h"

u16 g_tick;
u8 g_busy, g_over;
static u8 paused, held;

#ifdef __CC65__
#pragma code-name (push, "START")
#endif
void game_init(void) {
    g_tick = 0;
    g_over = paused = 0;
    held = 0xFF;
    rng_s = g_seed;
    sprites_start();
    ground_start();
    crater_start();
    units_start();
    rules_start();
    men_start();
    aa_start();
    fighters_start();
    weapons_start();
    aim_start();
    blast_start();
    sfx_init();
    sound_start();
    camera_start();
    pl_score = pl_hits = 0;
    pl_bombs = pl_bomb_hits = pl_lost = 0;
    pl_men = 0;
    player_start();
    camera_tick(1);
    view_x = cam_x;
    view_y = cam_y;
    view_start();
    fx_start();
    disp_poke(0xD01B, 0);
    hud_start();
}
#ifdef __CC65__
#pragma code-name (pop)
#endif

void game_show(void) {
    fighters_load();
    view_draw();
    view_flip();
    view_on();
}

/* pause, and the end of the mission. 1: no tick */
static u8 keys(void) {
    u8 k = in_keys & (u8)~held;
    held = in_keys;
    if (k & KEY_STOP) {
        paused ^= 1;
        hud_line(paused ? "PAUSED - Q: GIVE UP" : "");
        sound_off();
    }
    if ((k & KEY_Q) && (paused || ms_result))
        g_over = 1;
    if (ms_result && in_presses) {
        if (pl_dead) {
            if (pl_dead >= 60 && !ms_lost)
                g_over = 1;
        } else if (fl_ground && !fl_speed)
            g_over = 1;
    }
    return paused | g_over;
}

/* the answer of everything else to the last game_tick() */
static void world(void) {
    weapons_tick();
    fighters_hits();
    men_tick();
    aa_tick();
    fighters_tick();
    if (units_dying)            /* heavy or slow things take turns */
        units_tick();
    else if (g_tick & 1)
        blast_tick();
    else
        crater_tick();
    fx_tick();
    rules_tick();
    if (!(g_tick & 1))
        sound_tick();
}

/* What does not need the stick comes first, so that the stick can be read
   as late as possible before the picture (hw_wait_input) */
void game_world(void) {
    if (paused)
        return;
    if (g_tick)
        world();
    ++g_tick;
    veh_tick();
}

void game_tick(void) {
    u8 was_dead = pl_dead;
    if (keys())
        return;
    player_tick();
    aim_tick();
    camera_tick(was_dead && !pl_dead);
}

void game_draw(void) {
    s8 dy;
    u8 dark, fade = 0;
    if (in_late == 2 || paused) {       /* rather fewer pictures than a slower game */
        g_busy = 0;
        return;
    }
    hw_wait_flip();
    /* the PC's light is (256 - blackout) / 256: three darker steps, and
       black only near the end */
    if (!pl_dead) {
        dark = fl_blackout > 255 ? 255 : (u8)fl_blackout;
        if (dark >= 48)
            ++fade;
        if (dark >= 112)
            ++fade;
        if (dark >= 190)
            ++fade;
        if (dark >= 236)
            ++fade;
    }
    view_fade(fade);
    view_x = cam_x;
    view_y = cam_y;
    dy = fx_shake_dy();
    if (dy > 0 || cam_y > 1)
        view_y += dy;
    view_draw();
    ov_begin();
    veh_draw();
    men_draw();
    aa_draw();
    aim_draw();
    fighters_draw();
    fx_draw();
    proj_draw();
    player_draw();
    /* not after the units' turn in game_world(), which had an even g_tick */
    if (!(g_tick & 1) && !g_busy && (!in_late || (g_tick & 2)))
        hud_draw();
    g_busy = 0;
    view_flip();
}
