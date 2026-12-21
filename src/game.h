/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* game.h -- the running mission: world, player, units, camera, rules */

#ifndef STUKA_GAME_H
#define STUKA_GAME_H

#include "types.h"
#include "plat.h"

typedef struct {
    int tick;
    int cam_x, cam_y;          /* top-left of the view, world px */
    s32 cam_fx, cam_fy;        /* smoothed camera, 24.8 */
    int paused;
    int aim_aid;
    int show_debug;
    int home_x0, home_x1;      /* home airfield runway */
    int message_timer;
    char message[64];
    int targets_total;
    const char *plane_id;
    const char *mission_id;
    int bomb_cam;              /* projectile followed by the camera, -1 = none */
    int bomb_cam_hold;         /* ticks to keep looking at the impact */
    int impact_x, impact_y;
    int result;                /* RESULT_* */
    int result_timer;
    char result_reason[48];
    /* statistics for the debriefing */
    int units_destroyed;
    int soldiers_killed;
    int fighters_killed;
    int escort_kills;          /* Soviet fighters the escorts shot down */
    int bonus;                 /* objectives, landing, aircraft lost */
    int result_bonus;          /* the part of bonus the result added */
    int result_lost;           /* the result came from losing the aircraft:
                                  a new one may continue the mission */
    int aircraft_lost;         /* aircraft replaced during the mission */
    int bomb_hits;             /* bombs that damaged something */
    int bomb_kill;             /* the bomb being resolved destroyed a unit */
    /* The width of the view the simulation assumes (fighter waves spawn
       just outside it). Set from the display each tick, or from a replay,
       so that a replay does not depend on the window it is watched in. */
    int sim_view_w;
    const char *banner;        /* REPLAY / DEMO over the view, NULL = none */
    int zoomed;                /* the retro view is zoomed out (high up) */
    int plane_dialog;          /* landed and rearmed: choosing the aircraft
                                  (the mission waits meanwhile) */
    int plane_sel;             /* its highlighted aircraft */
    int flown;                 /* airborne since the start or the last
                                  rearm: a landing, not idling on the runway */
    int menu_used;             /* ESC closed the dialog this tick: it does
                                  not also leave the mission */
} Game;

#define RESULT_NONE   0
#define RESULT_WON    1
#define RESULT_FAILED 2
#define RESULT_PARTIAL 3      /* objectives done, aircraft lost */

extern Game game;

int  game_load_assets(void);
void game_free_assets(void);
/* load data/missions/<mission_id>.txt and start it; plane_override may
   be NULL to fly the mission's aircraft */
int  game_start(const char *mission_id, const char *plane_override);
void game_end(void);
void game_tick(const InputState *in);
void game_draw(void);
void game_message(const char *msg, int ticks);
void game_set_result(int result, const char *reason);
/* after the aircraft was lost: may a new one take off from home? */
int  game_can_continue(void);
/* a new aircraft on the home runway; the mission goes on as it stands */
void game_continue(void);
void game_follow_bomb(int proj_index);
void game_snap_camera(void);
/* The retro view's zoom for the next frame: 2 near the top of the sky,
   back to 1 lower down, with hysteresis. Only the picture changes. */
int  game_view_zoom(void);
/* the view changed size: keep the same point in its centre */
void game_view_resized(int old_w, int old_h);

/* hooks called by weapons and units */
void game_explosion(int x, int y, int radius, int damage, int skip_unit);
void game_bomb_impact(int x, int y, int bomb_type, int unit, int water, int dive);
void game_unit_destroyed(int i);
void game_bullet_hit_unit(int u, int damage, int pen, s32 vx, s32 vy);
void game_ground_gun(int x, int y);
void game_enemy_bomb_impact(int x, int y, int bomb_type, int unit, int water);        /* a tank or anti-tank gun fires */
int  game_bullet_hits_player(s32 x, s32 y, int damage);
/* is world point (24.8) inside the player's aircraft? */
int  game_point_hits_player(s32 x, s32 y);
/* an AA shell bursts: fragments damage the player within radius px */
void game_flak_burst(s32 x, s32 y, int radius, int damage, int contact);

#endif
