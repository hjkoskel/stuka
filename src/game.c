/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <string.h>
#include "game.h"
#include "config.h"
#include "palette.h"
#include "gfx.h"
#include "sprite.h"
#include "world.h"
#include "flight.h"
#include "player.h"
#include "weapons.h"
#include "units.h"
#include "effects.h"
#include "audio.h"
#include "hud.h"
#include "fixmath.h"
#include "rng.h"
#include "aa.h"
#include "infantry.h"
#include "mission.h"
#include "fighters.h"
#include "save.h"
#include "gunner.h"
#include "airfield.h"

Game game;

static void update_camera(int snap);

static int impact_dive = 0;     /* dive angle of the bomb being resolved */

/* ---------------------------------------------------------------- assets */

int game_load_assets(void) {
    palette_init();
    gfx_init();
    if (!sprites_load(DATA_DIR "gfx/sprites.spr"))
        return 0;
    if (!planes_load(DATA_DIR "planes.txt"))
        return 0;
    if (!units_load_types(DATA_DIR "units.txt"))
        return 0;
    if (!weapons_init())
        return 0;
    if (!infantry_init())
        return 0;
    if (!fighters_init())
        return 0;
    audio_init();
    return 1;
}

void game_free_assets(void) {
    game_end();
    weapons_free();
    infantry_free();
    fighters_free();
    units_free_types();
    player_free_sprites();
    sprites_free();
}

/* ---------------------------------------------------------------- level */

int game_start(const char *mission_id, const char *plane_override) {
    const PlaneDef *def;
    static char id[16];

    strncpy(id, mission_id, sizeof(id) - 1);     /* mission_id may point into mission */
    if (!mission_load(id))
        return 0;
    def = plane_def(plane_override ? plane_override : mission.plane);
    if (!def) {
        fprintf(stderr, "stuka: unknown aircraft '%s'\n", plane_override ? plane_override : mission.plane);
        return 0;
    }
    memset(&game, 0, sizeof(game));
    game.mission_id = id;
    game.plane_id = def->id;
    game.home_x0 = mission.home_x0;
    game.home_x1 = mission.home_x1;
    game.bomb_cam = -1;
    game.sim_view_w = SCREEN_W;

    palette_season(mission.season);
    palette_light(mission.light);
    if (!world_build(&mission.terrain))
        return 0;
    airfield_build(mission.home_x0, mission.home_x1);
    rng_seed(7);
    effects_clear();
    weapons_clear();
    units_clear();
    infantry_clear();
    fighters_clear();
    mission_spawn();
    game.targets_total = units_alive_with_tag(UTAG_TARGET);

    if (!player_load_sprites(def))
        return 0;
    player_spawn_ground(def, mission.start_x, mission.start_left);
    player.autopull = save.settings.autopull;
    game.aim_aid = save.settings.aim_aid;

    update_camera(1);
    {
        char msg[64], thr[16];
        strncpy(thr, player_key(ACT_THR_UP), sizeof(thr) - 1);
        thr[sizeof(thr) - 1] = 0;
        sprintf(msg, "THROTTLE UP (%s) AND PULL (%s) TO TAKE OFF", thr, player_key(ACT_PULL));
        game_message(msg, 150);
    }
    return 1;
}

void game_end(void) {
    audio_silence();
    world_free();
}

void game_snap_camera(void) {
    update_camera(1);
}

/* Flying high, the retro view cannot show both the aircraft and the
   ground: the camera keeps the aircraft 30 px below the top edge, and
   from about 140 px (840 m) above the ground it stays there. The view
   zooms out 2:1 from that height, and back in only well below it, so
   flying along the threshold does not switch it back and forth. */
#define ZOOM_OUT_ALT  140      /* px above the ground under the aircraft */
#define ZOOM_IN_ALT   100

int game_view_zoom(void) {
    int alt = flight_altitude(&player.fl);
    if (!game.zoomed && alt > ZOOM_OUT_ALT && player.state != PS_DEAD)
        game.zoomed = 1;
    else if (game.zoomed && alt < ZOOM_IN_ALT)
        game.zoomed = 0;
    return game.zoomed ? 2 : 1;
}

void game_view_resized(int old_w, int old_h) {
    game.cam_fx += TO_FX(old_w / 2 - VIEW_W / 2);
    game.cam_fy += TO_FX(old_h / 2 - VIEW_H / 2);
    game.cam_x = FX_INT(game.cam_fx);
    game.cam_y = FX_INT(game.cam_fy);
}

void game_follow_bomb(int proj_index) {
    game.bomb_cam = proj_index;
    game.bomb_cam_hold = 0;
}

void game_message(const char *msg, int ticks) {
    strncpy(game.message, msg, sizeof(game.message) - 1);
    game.message[sizeof(game.message) - 1] = 0;
    game.message_timer = ticks;
}

/* ---------------------------------------------------------------- hooks */

void game_explosion(int x, int y, int radius, int damage, int skip_unit) {
    Flight *f = &player.fl;
    (void)skip_unit;

    fx_explosion(TO_FX(x), TO_FX(y), radius);
    world_crater(x, y, MAX(3, radius * 2 / 5));
    units_blast(x, y, radius, damage);
    infantry_blast(x, y, radius);
    audio_play(radius >= 28 ? SND_EXPLO_HUGE : radius >= 20 ? SND_EXPLO_BIG : SND_EXPLO_SMALL, x, y);

    /* caught in the blast: the reason for a minimum release altitude */
    if (player.state != PS_DEAD) {
        int d = fx_dist(FX_INT(f->x) - x, FX_INT(f->y) - y);
        int reach = radius * 2;
        if (d < reach) {
            player_damage((reach - d) * damage / reach / 6, 0);
            if (d < reach / 2)
                player_damage((reach - d) / 3, 1);
            fx_shake = MAX(fx_shake, 6);
        }
    }
}

/* a Soviet bomb (Il-2): the same blast, but nothing it does counts for
   the player, and the bomb camera and accuracy are left alone */
void game_enemy_bomb_impact(int x, int y, int bomb_type, int unit, int water) {
    const BombType *bt = &bomb_types[bomb_type];
    units_ground_fire = 1;
    if (unit >= 0)
        unit_damage(unit, bt->damage / 2);
    if (water) {
        fx_splash(TO_FX(x), TO_FX(y), bt->radius / 2 + 4);
        audio_play(SND_SPLASH, x, y);
        units_blast(x, y, bt->radius / 2, bt->damage / 3);
    } else {
        game_explosion(x, y, bt->radius, bt->damage, unit);
    }
    units_ground_fire = 0;
}

void game_bomb_impact(int x, int y, int bomb_type, int unit, int water, int dive) {
    const BombType *bt = &bomb_types[bomb_type];
    impact_dive = MAX(1, dive);
    game.bomb_kill = 0;
    units_blast_hits = 0;
    if (game.bomb_cam >= 0 && proj[game.bomb_cam].type == 0) {
        /* the followed bomb has landed: look at the result for a moment */
        game.bomb_cam = -1;
        game.bomb_cam_hold = 40;
        game.impact_x = x;
        game.impact_y = y;
    }
    mission_alarm();
    if (unit >= 0)
        unit_damage(unit, bt->damage / 2);         /* direct hit bonus */
    if (water) {
        fx_splash(TO_FX(x), TO_FX(y), bt->radius / 2 + 4);
        audio_play(SND_SPLASH, x, y);
        units_blast(x, y, bt->radius / 2, bt->damage / 3);
    } else {
        game_explosion(x, y, bt->radius, bt->damage, unit);
    }
    if (unit >= 0 || units_blast_hits > 0)
        game.bomb_hits++;
    impact_dive = 0;
}

void game_unit_destroyed(int i) {
    const UnitType *t = &unit_types[units[i].type];
    int pts = t->points;
    if (impact_dive >= 70) {
        pts += pts / 2;
        game_message("DIRECT HIT - STEEP DIVE BONUS", 60);
    }
    if (units_ground_fire) {
        /* the ground war: no score, but our losses are told */
        if (units[i].side == SIDE_GERMAN) {
            char msg[48], *c;
            sprintf(msg, "WE HAVE LOST A %.20s", t->name[0] ? t->name : t->id);
            for (c = msg; *c; c++)
                if (*c >= 'a' && *c <= 'z')
                    *c = (char)(*c - 'a' + 'A');
            game_message(msg, 60);
        }
        return;
    }
    if (units[i].side == SIDE_SOVIET) {
        player.score += pts;
        game.units_destroyed++;
        if (impact_dive)
            game.bomb_kill = 1;
    } else {
        player.score -= pts * 2;          /* friendly fire */
        game_message("FRIENDLY UNIT DESTROYED!", 90);
    }
}

/* a tank or anti-tank gun fires on the ground */
void game_ground_gun(int x, int y) {
    audio_play(SND_CANNON, x, y);
}

void game_bullet_hit_unit(int u, int damage, int pen, s32 vx, s32 vy) {
    const UnitType *t = &unit_types[units[u].type];
    int armoured = t->armour[ARM_FRONT] + t->armour[ARM_TOP] + t->armour[ARM_REAR] > 3;
    int r;
    s32 lx = TO_FX(units[u].x), ly = TO_FX(units[u].y - t->img[0]->h - 12);
    mission_alarm();
    r = unit_hit(u, damage, pen, vx, vy);
    /* cannon hits on armour say what they did */
    if (pen >= 4 && armoured)
        fx_label(lx, ly, r == UH_RICOCHET ? LABEL_RICOCHET : r == UH_KILL ? LABEL_KILL : LABEL_HIT);
}

int game_point_hits_player(s32 x, s32 y) {
    const Flight *f = &player.fl;
    s32 dx, dy, lx, ly;
    if (player.state == PS_DEAD)
        return 0;
    dx = FX_INT(x - f->x);
    dy = FX_INT(y - f->y);
    if (ABS(dx) > 20 || ABS(dy) > 20)
        return 0;
    /* into the aircraft's own axes: forward is (cos, -sin) */
    lx = (dx * fx_cos(f->angle) - dy * fx_sin(f->angle)) >> 14;
    ly = (dx * fx_sin(f->angle) + dy * fx_cos(f->angle)) >> 14;
    return lx >= -17 && lx <= 18 && ly >= -5 && ly <= 6;
}

int game_bullet_hits_player(s32 x, s32 y, int damage) {
    if (!game_point_hits_player(x, y))
        return 0;
    player_hit(damage);
    fx_spark(x, y);
    audio_play(SND_HIT, FX_INT(x), FX_INT(y));
    return 1;
}

void game_flak_burst(s32 x, s32 y, int radius, int damage, int contact) {
    const Flight *f = &player.fl;
    int d;
    fx_flak(x, y, radius + 6);
    audio_play(SND_FLAK, FX_INT(x), FX_INT(y));
    if (player.state == PS_DEAD)
        return;
    d = contact ? 0 : fx_dist(FX_INT(x - f->x), FX_INT(y - f->y));
    if (d < radius + 8) {
        /* fragments: more and harder hits the closer the burst */
        int reach = radius + 8, n = 1 + (reach - d) * 3 / reach, k;
        int dmg = damage * (reach - d) / reach;
        for (k = 0; k < n; k++)
            player_hit(MAX(1, dmg / n));
        fx_shake = MAX(fx_shake, 3);
        audio_play(SND_HIT, FX_INT(f->x), FX_INT(f->y));
    }
}

void game_set_result(int result, const char *reason) {
    if (game.result != RESULT_NONE)
        return;
    game.result = result;
    game.result_timer = 0;
    /* mission bonus: 100 per objective achieved, 150 for bringing the
       aircraft home, -150 for losing it */
    {
        int i, b = 0;
        for (i = 0; i < mission.nobjectives; i++)
            if (mission.objectives[i].state == OS_DONE)
                b += 100;
        if (result == RESULT_WON)
            b += 150;
        if (player.state == PS_DEAD)
            b -= 150;
        game.bonus += b;
        game.result_bonus = b;
    }
    strncpy(game.result_reason, reason, sizeof(game.result_reason) - 1);
}

int game_can_continue(void) {
    return game.result_lost && game.result != RESULT_NONE && player.state == PS_DEAD &&
           game.result_timer > 30;
}

void game_continue(void) {
    const PlaneDef *def = player.fl.def;
    int score = player.score, hits = player.hits_taken, bombs = player.bombs_dropped;
    /* undo the result: the mission is not over after all */
    game.bonus -= game.result_bonus;
    game.result_bonus = 0;
    game.result = RESULT_NONE;
    game.result_timer = 0;
    game.result_lost = 0;
    game.result_reason[0] = 0;
    /* the lost aircraft still costs what it did */
    game.bonus -= 150;
    game.aircraft_lost++;
    game.flown = 0;
    game.bomb_cam = -1;
    game.bomb_cam_hold = 0;
    player_spawn_ground(def, mission.start_x, mission.start_left);
    player.score = score;
    player.hits_taken = hits;
    player.bombs_dropped = bombs;
    player.autopull = save.settings.autopull;
    update_camera(1);
    game_message("A NEW AIRCRAFT IS READY ON THE RUNWAY - TAKE OFF", 150);
    /* the replacement may be of another type: choose it before take-off
       (Esc or Enter at once keeps the type that was lost) */
    game.plane_dialog = 1;
    game.plane_sel = MAX(0, player_plane_index(def->id));
}

/* ---------------------------------------------------------------- aircraft change */

/* another aircraft on the same spot of the home runway, facing the same
   way, armed and fuelled; the score and the counts carry over */
static void change_aircraft(const PlaneDef *def) {
    const Flight *f = &player.fl;
    int x = FX_INT(f->x), left = f->vx < 0 || (f->vx == 0 && fx_cos(f->angle) < 0);
    int score = player.score, hits = player.hits_taken, bombs = player.bombs_dropped;
    if (!player_load_sprites(def))
        return;
    player_spawn_ground(def, x, left);
    player.score = score;
    player.hits_taken = hits;
    player.bombs_dropped = bombs;
    player.autopull = save.settings.autopull;
    game.plane_id = def->id;
    update_camera(1);
}

/* standing still on the home runway, the mission going on: Enter opens
   the aircraft dialog to change type before taking off again */
static int can_change_aircraft(void) {
    const Flight *f = &player.fl;
    return game.result == RESULT_NONE && player.state != PS_DEAD && f->on_ground && f->speed == 0 &&
           FX_INT(f->x) >= game.home_x0 && FX_INT(f->x) <= game.home_x1;
}

static void plane_dialog_tick(const InputState *in) {
    if (in->pressed & ACT_UP)
        game.plane_sel = (game.plane_sel + N_PLAYER_PLANES - 1) % N_PLAYER_PLANES;
    if (in->pressed & ACT_DOWN)
        game.plane_sel = (game.plane_sel + 1) % N_PLAYER_PLANES;
    if (in->pressed & (ACT_CONFIRM | ACT_BOMB)) {
        const PlaneDef *def = plane_def(player_planes[game.plane_sel]);
        game.plane_dialog = 0;
        if (def && def != player.fl.def) {
            char msg[64];
            change_aircraft(def);
            sprintf(msg, "%.20s READY - TAKE OFF", def->name);
            game_message(msg, 120);
        }
    } else if (in->pressed & ACT_MENU) {
        game.plane_dialog = 0;          /* keep the aircraft */
        game.menu_used = 1;
    }
}

static void check_result(void) {
    if (game.result != RESULT_NONE) {
        game.result_timer++;
        return;
    }
    mission_tick();
}

/* ---------------------------------------------------------------- tick */

static void update_camera(int snap) {
    Flight *f = &player.fl;
    s32 tx, ty;
    int dive = flight_dive_angle(f);

    /* look ahead in the direction of flight */
    tx = f->x + f->vx * 22 - TO_FX(VIEW_W / 2);
    if (!f->on_ground && dive > 20) {
        /* in a dive the target matters more than the sky: the aircraft
           moves towards the top of the view */
        ty = f->y + f->vy * 8 - TO_FX(MAX(34, VIEW_H / 2 - (dive - 20) * 4 / 5));
    } else {
        s32 gy = TO_FX(world_surface_y(FX_INT(f->x + f->vx * 22)) - VIEW_H + 16);
        ty = f->y + f->vy * 6 - TO_FX(VIEW_H / 2);
        /* flying low: keep the ground, and whoever is shooting from it,
           in view, as long as the aircraft stays clear of the top edge
           (zoomed out high in the sky: a third of the view below it) */
        if (gy > ty)
            ty = MIN(gy, f->y - TO_FX(gfx_zoom() == 2 ? VIEW_H / 3 : 30));
    }
    /* bomb camera: follow the bomb down, then hold on the impact */
    if (game.bomb_cam >= 0 && proj[game.bomb_cam].type == PROJ_BOMB) {
        const Projectile *b = &proj[game.bomb_cam];
        tx = b->x + b->vx * 8 - TO_FX(VIEW_W / 2);
        ty = b->y + b->vy * 8 - TO_FX(VIEW_H * 2 / 3);
    } else if (game.bomb_cam_hold > 0) {
        game.bomb_cam_hold--;
        tx = TO_FX(game.impact_x - VIEW_W / 2);
        ty = TO_FX(game.impact_y - VIEW_H * 2 / 3);
    } else if (player.release_timer > 0 && !f->on_ground) {
        /* after a low release: show as much ground as possible while
           keeping the aircraft in view */
        s32 gy = TO_FX(world_surface_y(FX_INT(f->x)) - VIEW_H + 18);
        s32 limit = f->y - TO_FX(14);
        if (gy > ty)
            ty = MIN(gy, limit);
    }
    if (game.bomb_cam >= 0 && proj[game.bomb_cam].type != PROJ_BOMB)
        game.bomb_cam = -1;              /* lost (left the world) */
    if (snap) {
        game.cam_fx = tx;
        game.cam_fy = ty;
    } else {
        int k = game.bomb_cam >= 0 ? 4 : 10;
        game.cam_fx += (tx - game.cam_fx) / k;
        game.cam_fy += (ty - game.cam_fy) / (k - 2);
    }
    /* a view wider than the world is centred on it */
    if (world.w > VIEW_W)
        game.cam_fx = CLAMP(game.cam_fx, 0, TO_FX(world.w - VIEW_W));
    else
        game.cam_fx = TO_FX((world.w - VIEW_W) / 2);
    /* never show more than a strip of underground */
    {
        int ground = world_surface_y(CLAMP(FX_INT(game.cam_fx) + VIEW_W / 2, 0, world.w - 1));
        s32 max_y = TO_FX(MIN(WORLD_H, ground + 44) - VIEW_H);
        if (game.cam_fy > max_y)
            game.cam_fy = max_y;
    }
    /* a view taller than the world shows sky above its top; so does the
       zoomed-out view, to keep the aircraft clear of its top edge */
    game.cam_fy = CLAMP(game.cam_fy, TO_FX(MIN(gfx_zoom() == 2 ? -VIEW_H / 3 : 0, WORLD_H - VIEW_H)),
                        TO_FX(WORLD_H - VIEW_H));
    game.cam_x = FX_INT(game.cam_fx);
    game.cam_y = FX_INT(game.cam_fy);
}

/* flying into a building is as fatal as flying into a hill */
static void check_unit_collision(void) {
    Flight *f = &player.fl;
    static const int pts[4][2] = { { 17, 0 }, { 4, 7 }, { -14, 0 }, { 8, 4 } };
    int i;
    if (player.state == PS_DEAD)
        return;
    for (i = 0; i < 4; i++) {
        s32 wx, wy;
        flight_local_to_world(f, pts[i][0], pts[i][1], &wx, &wy);
        if (unit_at(FX_INT(wx), FX_INT(wy)) >= 0) {
            game_message("CRASHED INTO A BUILDING", 120);
            player_destroy(0);
            return;
        }
    }
}

void game_tick(const InputState *in) {
    if (in->pressed & ACT_PAUSE)
        game.paused ^= 1;
    if (in->pressed & ACT_DEBUG2) {
        game.aim_aid ^= 1;
        game_message(game.aim_aid ? "AIMING AID ON" : "AIMING AID OFF", 45);
    }
    if (in->pressed & ACT_DEBUG3)
        game.show_debug ^= 1;
    if (game.paused) {
        audio_tick();
        return;
    }

    if ((in->pressed & ACT_FIRE) && game_can_continue())
        game_continue();

    /* landed and rearmed: the aircraft dialog; the mission waits */
    game.menu_used = 0;
    if (game.plane_dialog) {
        plane_dialog_tick(in);
        audio_tick();
        return;
    }
    if ((in->pressed & ACT_CONFIRM) && can_change_aircraft()) {
        game.plane_dialog = 1;
        game.plane_sel = MAX(0, player_plane_index(player.fl.def->id));
        audio_tick();
        return;
    }

    game.tick++;
    player_tick(in);
    gunner_tick();
    check_unit_collision();
    weapons_tick();
    units_tick();
    aa_tick();
    infantry_tick();
    fighters_tick();
    effects_tick();
    check_result();
    /* landed and rearmed on the home runway (the timer reaches 60 only
       then): the aircraft may be changed while it stands there. Idling on
       the runway before take-off also burns fuel and rearms: no dialog. */
    if (!player.fl.on_ground && player.state != PS_DEAD)
        game.flown = 1;
    if (player.rearm_timer == 60 && game.flown && game.result == RESULT_NONE) {
        game.flown = 0;
        game.plane_dialog = 1;
        game.plane_sel = MAX(0, player_plane_index(player.fl.def->id));
    }
    update_camera(0);
    if (game.message_timer > 0)
        game.message_timer--;
    audio_tick();
}

/* ---------------------------------------------------------------- draw */

void game_draw(void) {
    int cx = game.cam_x, cy = game.cam_y;
    char buf[64];

    if (fx_shake > 0) {
        cx += fx_rand(fx_shake * 2 + 1) - fx_shake;
        cy += fx_rand(fx_shake * 2 + 1) - fx_shake;
    }

    /* the world, 1:1 in the frame */
    gfx_target_world();
    gfx_clip(0, 0, VIEW_W, VIEW_H);
    world_draw_sky(cx, cy);
    world_draw_back(cx, cy);
    airfield_draw(cx, cy, game.tick);
    world_draw_terrain(cx, cy);
    aa_draw(cx, cy);
    units_draw(cx, cy);
    infantry_draw(cx, cy);
    effects_draw(cx, cy);
    weapons_draw(cx, cy);
    fighters_draw(cx, cy);
    player_draw(cx, cy);
    gunner_draw(cx, cy);
    world_draw_front(cx, cy);

    /* text and instruments on the UI layer (the same buffer in retro mode) */
    gfx_target_ui();
    gfx_clip(0, 0, UI_W, UI_VIEW_H);
    effects_draw_labels(cx, cy);
    hud_draw_world_overlay(cx, cy);

    if (game.result != RESULT_NONE) {
        int won = game.result == RESULT_WON || game.result == RESULT_PARTIAL, x, y;
        int my = UI_VIEW_H / 2, more = game.result_lost && !game.banner ? 9 : 0;
        gfx_fill_rect(0, my - 20, UI_W, 38 + more, C_BLACK);
        for (x = 0; x < UI_W; x++)
            for (y = 1; y <= 2; y++) {
                /* dithered edges */
                if ((x + y) & 1) {
                    gfx_pixel(x, my - 20 - y, C_BLACK);
                    gfx_pixel(x, my + 17 + more + y, C_BLACK);
                }
            }
        gfx_text_center(UI_W / 2, my - 16, won ? "MISSION ACCOMPLISHED" : "MISSION FAILED",
                        won ? C_GREEN : C_RED, 2);
        gfx_text_center(UI_W / 2, my, game.result_reason, C_YELLOW, 1);
        if (game.banner)
            sprintf(buf, "SCORE %d", player.score);
        else
            sprintf(buf, "SCORE %d   ENTER = DEBRIEFING   R = FLY AGAIN", player.score);
        gfx_text_center(UI_W / 2, my + 10, buf, C_WHITE, 1);
        if (more) {
            sprintf(buf, "%.12s = CONTINUE IN A NEW AIRCRAFT (-150)", player_key(ACT_FIRE));
            gfx_text_center(UI_W / 2, my + 19, buf, game_can_continue() ? C_GREEN : C_GREY, 1);
        }
    }
    if (!game.plane_dialog && !game.banner && can_change_aircraft()) {
        const char *hint = "ENTER = CHANGE AIRCRAFT";
        int w = gfx_text_width(hint, 1);
        gfx_fill_rect(UI_W / 2 - w / 2 - 3, UI_VIEW_H - 12, w + 6, 9, C_PANEL);
        gfx_text_center(UI_W / 2, UI_VIEW_H - 10, hint, C_LGREY, 1);
    }
    if (game.plane_dialog)
        hud_aircraft_dialog(game.plane_sel, player_plane_index(mission.plane), UI_VIEW_H,
                            "UP/DOWN CHOOSE   ENTER = TAKE THIS ONE   ESC = KEEP");
    if (game.paused)
        gfx_text_center(UI_W / 2, UI_VIEW_H / 2 - 5, "PAUSED", C_WHITE, 2);
    if (game.banner) {
        /* a replay or a demo: blinking title, and how to leave */
        int w = gfx_text_width(game.banner, 2);
        gfx_fill_rect(UI_W / 2 - w / 2 - 4, 3, w + 8, 14, C_BLACK);
        if ((game.tick / 20) & 1)
            gfx_text_center(UI_W / 2, 5, game.banner, C_RED, 2);
        gfx_text_center(UI_W / 2, 20, game.banner[0] == 'D' ? "PRESS ANY KEY" : "ENTER = BACK TO THE DEBRIEFING",
                        C_YELLOW, 1);
    }

    gfx_clip_reset();
    hud_draw_panel();
    gfx_compose();
}
