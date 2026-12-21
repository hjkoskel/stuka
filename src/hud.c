/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <string.h>
#include "hud.h"
#include "gfx.h"
#include "palette.h"
#include "player.h"
#include "weapons.h"
#include "game.h"
#include "mission.h"
#include "fighters.h"
#include "gunner.h"
#include "fixmath.h"
#include "units.h"
#include "config.h"

static void bar(int x, int y, int w, int value, int max, u8 c) {
    int fill = max > 0 ? CLAMP(value, 0, max) * w / max : 0;
    gfx_fill_rect(x, y, w, 3, C_BLACK);
    gfx_fill_rect(x, y, fill, 3, c);
}

static u8 level_colour(int value, int max) {
    if (value * 4 < max)
        return C_RED;
    if (value * 2 < max)
        return C_AMBER;
    return C_GREEN;
}

/* Dive-angle reference lines, as painted on the Ju 87 canopy:
   short ticks for 60, 70, 80 and 90 degrees in the direction of flight,
   and a bright marker for the current flight path. */
static void dive_overlay(int sx, int sy) {
    Flight *f = &player.fl;
    int left = fx_cos(f->angle) < 0, i;
    static const int marks[4] = { 60, 70, 80, 90 };
    for (i = 0; i < 4; i++) {
        s32 a = left ? ANG(180 + marks[i]) : ANG(360 - marks[i]);
        s32 c = fx_cos(a), s = fx_sin(a);
        int x0 = sx + (c * 30 >> 14), y0 = sy - (s * 30 >> 14);
        int x1 = sx + (c * 36 >> 14), y1 = sy - (s * 36 >> 14);
        gfx_line(x0, y0, x1, y1, marks[i] == 80 ? C_AMBER : C_LGREY);
    }
    {
        s32 c = fx_cos(f->angle), s = fx_sin(f->angle);
        int x0 = sx + (c * 26 >> 14), y0 = sy - (s * 26 >> 14);
        int x1 = sx + (c * 40 >> 14), y1 = sy - (s * 40 >> 14);
        gfx_line(x0, y0, x1, y1, C_WHITE);
    }
}

/* Targets below the view: red markers on the bottom edge, so a dive can
   be lined up from high altitude. */
static void target_markers(int cam_x, int cam_y) {
    int i;
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        int sx, sy, k;
        if (!u->active || !u->alive || !(u->tag & UTAG_TARGET))
            continue;
        sx = u->x - cam_x;
        sy = u->y - 4 - cam_y;
        if (sx < 0 || sx >= VIEW_W || sy < VIEW_H)
            continue;
        sx = gfx_to_ui(sx);
        for (k = 0; k < 3; k++)
            gfx_hline(sx - 2 + k, sx + 2 - k, UI_VIEW_H - 5 + k, C_RED);
    }
}

/* fighters outside the view: a red arrow on the edge, pointing at them */
static void fighter_markers(int cam_x, int cam_y) {
    int i;
    for (i = 0; i < MAX_FIGHTERS; i++) {
        const Fighter *fi = &fighters[i];
        int fx, fy, cx, cy, dx, dy, ax, ay;
        if (!fi->active || fi->state == FS_FALLING || fi->fl.on_ground)
            continue;
        fx = FX_INT(fi->fl.x) - cam_x;
        fy = FX_INT(fi->fl.y) - cam_y;
        if (fx >= 0 && fx < VIEW_W && fy >= 0 && fy < VIEW_H)
            continue;
        /* up to about 1000 pixels beyond the edge of the view */
        if (ABS(fx - VIEW_W / 2) > VIEW_W / 2 + 1040 || ABS(fy - VIEW_H / 2) > VIEW_H / 2 + 808)
            continue;
        /* the rest is in UI pixels */
        fx = gfx_to_ui(fx);
        fy = gfx_to_ui(fy);
        dx = fx - UI_W / 2;
        dy = fy - UI_VIEW_H / 2;
        /* where the line from the centre leaves the view */
        if (ABS(dx) * (UI_VIEW_H / 2 - 4) > ABS(dy) * (UI_W / 2 - 4)) {
            cx = dx > 0 ? UI_W - 5 : 4;
            cy = UI_VIEW_H / 2 + dy * (UI_W / 2 - 4) / MAX(1, ABS(dx));
        } else {
            cy = dy > 0 ? UI_VIEW_H - 5 : 4;
            cx = UI_W / 2 + dx * (UI_VIEW_H / 2 - 4) / MAX(1, ABS(dy));
        }
        ax = dx > 0 ? 1 : -1;
        ay = dy > 0 ? 1 : -1;
        if (game.tick & 4) {
            /* red: the enemy; green: our escorts */
            u8 c = fi->side == SIDE_GERMAN ? C_GREEN : C_RED;
            gfx_fill_rect(cx - 1, cy - 1, 3, 3, c);
            gfx_pixel(cx + ax * 2, cy, c);
            gfx_pixel(cx, cy + ay * 2, c);
            gfx_pixel(cx + ax * 2, cy + ay * 2, c);
        }
    }
}

void hud_draw_world_overlay(int cam_x, int cam_y) {
    Flight *f = &player.fl;
    int sx, sy, dive;
    char buf[48];

    fighter_markers(cam_x, cam_y);
    if (player.state != PS_DEAD) {
        sx = gfx_to_ui(FX_INT(f->x) - cam_x);
        sy = gfx_to_ui(FX_INT(f->y) - cam_y);
        dive = flight_dive_angle(f);

        if (!f->on_ground && dive >= 30) {
            s32 c = fx_cos(f->angle), s = fx_sin(f->angle);
            dive_overlay(sx, sy);
            /* the line of flight, extended to the edge of the view */
            gfx_dotted_line(sx + (c * 44 >> 14), sy - (s * 44 >> 14),
                            sx + (c * 400 >> 14), sy - (s * 400 >> 14), C_LGREY, 1, 3);
        }
        target_markers(cam_x, cam_y);

        if (game.aim_aid && !f->on_ground && (player.centre_bomb >= 0 || player.wing_bombs > 0)) {
            int ix, iy;
            s32 bx, by;
            flight_local_to_world(f, 1, 7, &bx, &by);
            predict_impact(bx, by, f->vx, f->vy, &ix, &iy);
            ix = gfx_to_ui(ix - cam_x);
            iy = gfx_to_ui(iy - cam_y);
            if (ix > -4 && ix < UI_W + 4 && iy > -4 && iy < UI_VIEW_H + 4) {
                gfx_hline(ix - 4, ix - 2, iy, C_YELLOW);
                gfx_hline(ix + 2, ix + 4, iy, C_YELLOW);
                gfx_vline(ix, iy - 4, iy - 2, C_YELLOW);
            }
        }

        /* the cannon aid: where the shell goes, and whether it would get
           through the armour on the face it would hit */
        if (game.aim_aid && !f->on_ground && player.gun_type == 1 && player.gun_ammo > 0) {
            int ix, iy, pen, u;
            s32 x, y, vx, vy;
            u8 c = C_LGREY;
            player_cannon_shot(&x, &y, &vx, &vy);
            u = predict_shot(x, y, vx, vy, player_cannon_life(), 6, &ix, &iy, &pen);
            if (u == -2)
                ix = -100;          /* out of range: no mark */
            if (u >= 0) {
                const UnitType *t = &unit_types[units[u].type];
                c = pen > t->armour[unit_face(u, vx, vy)] ? C_GREEN : C_RED;
            }
            ix = gfx_to_ui(ix - cam_x);
            iy = gfx_to_ui(iy - cam_y);
            gfx_pixel(ix - 3, iy, c);
            gfx_pixel(ix + 3, iy, c);
            gfx_pixel(ix, iy - 3, c);
            gfx_pixel(ix, iy + 3, c);
            gfx_pixel(ix - 2, iy, c);
            gfx_pixel(ix + 2, iy, c);
            gfx_pixel(ix, iy - 2, c);
            gfx_pixel(ix, iy + 2, c);
        }

        /* warnings, top centre */
        if ((player.warn & WARN_PULLUP) && (game.tick & 4))
            gfx_text_center(UI_W / 2, 30, "PULL UP", C_RED, 2);
        else if ((player.warn & WARN_PROP) && f->brakes)
            gfx_text_center(UI_W / 2, 30, "PAST VERTICAL", C_AMBER, 1);
        if ((player.warn & WARN_OVERSPEED) && (game.tick & 8))
            gfx_text_center(UI_W / 2, 46, "OVERSPEED", C_RED, 1);
        if ((player.warn & WARN_STALL) && (game.tick & 8))
            gfx_text_center(UI_W / 2, 46, "STALL", C_AMBER, 1);
        if (f->blackout > 150)
            gfx_text_center(UI_W / 2, 60, "BLACKING OUT", C_LGREY, 1);
        if ((player.warn & WARN_FIRE) && (game.tick & 4))
            gfx_text_center(UI_W / 2, 68, "FIRE", C_RED, 2);
        else if ((player.warn & WARN_LEAK) && (game.tick & 16))
            gfx_text_center(UI_W / 2, 72, "FUEL LEAK", C_AMBER, 1);
        if (player.warn & WARN_BRAKE) {
            char buf[40];
            sprintf(buf, "BRAKE: HOLD %s", player_brake_key());
            if (game.tick & 8)
                gfx_text_center(UI_W / 2, 46, buf, C_AMBER, 1);
        }
        if (player.rearm_timer > 0 && player.rearm_timer < 60)
            gfx_text_center(UI_W / 2, 60, "REARMING...", C_YELLOW, 1);
    }

    if (game.message_timer > 0)
        gfx_text_shadow(UI_W / 2 - gfx_text_width(game.message, 1) / 2, 14, game.message, C_YELLOW, C_BLACK, 1);

    /* mission time limit */
    if (mission.time_limit && game.result == RESULT_NONE) {
        int left = MAX(0, mission.time_limit - game.tick / TICK_HZ);
        sprintf(buf, "TIME %d:%02d", left / 60, left % 60);
        gfx_text_shadow(UI_W - gfx_text_width(buf, 1) - 3, 10, buf, left < 30 && (game.tick & 8) ? C_RED : C_WHITE, C_BLACK, 1);
    }

    /* targets remaining */
    {
        /* parked targets that took off: shoot them down to count them */
        int i, air = 0;
        for (i = 0; i < MAX_UNITS; i++)
            if (units[i].active && units[i].alive && units[i].hidden && (units[i].tag & UTAG_TARGET))
                air++;
        sprintf(buf, air ? "TARGETS %d/%d, %d IN THE AIR" : "TARGETS %d/%d",
                game.targets_total - units_alive_with_tag(UTAG_TARGET), game.targets_total, air);
    }
    gfx_text_shadow(UI_W - gfx_text_width(buf, 1) - 3, 3, buf, C_WHITE, C_BLACK, 1);
    sprintf(buf, "SCORE %d", player.score);
    gfx_text_shadow(3, 3, buf, C_WHITE, C_BLACK, 1);

    if (game.show_debug) {
        {
            char g[12];
            flight_g_text(g, f->g_load);
            sprintf(buf, "V%d A%d G%s B%d", f->speed, f->angle >> 8, g, f->blackout);
        }
        gfx_text_shadow(3, 10, buf, C_CYAN, C_BLACK, 1);
        sprintf(buf, "X%d Y%d M%d T%d", FX_INT(f->x), FX_INT(f->y), flight_mass(f), f->throttle);
        gfx_text_shadow(3, 17, buf, C_CYAN, C_BLACK, 1);
    }
}

void hud_draw_panel(void) {
    Flight *f = &player.fl;
    const PlaneDef *d = f->def;
    char buf[32];
    int y0 = UI_VIEW_H, x, i, alt, dive;

    gfx_fill_rect(0, y0, UI_W, HUD_H, C_PANEL);
    gfx_hline(0, UI_W - 1, y0, C_PANEL_HI);
    if (!d)
        return;

    alt = MAX(0, flight_altitude(f)) * ALT_SCALE;
    dive = flight_dive_angle(f);

    /* speed and altitude */
    sprintf(buf, "%3d KMH", f->speed / KMH_DIV);
    gfx_text(3, y0 + 3, buf, (player.warn & WARN_OVERSPEED) ? C_RED : C_WHITE, 1);
    sprintf(buf, "%4d M", alt);
    gfx_text(3, y0 + 9, buf, (player.warn & WARN_PULLUP) ? C_RED : C_WHITE, 1);

    /* dive angle */
    x = 40;
    if (dive >= 0)
        sprintf(buf, "DIVE %2d@", dive);
    else
        sprintf(buf, "CLMB %2d@", -dive);
    gfx_text(x, y0 + 3, buf, (dive >= 70 && dive <= 85) ? C_GREEN : C_LGREY, 1);
    gfx_text(x, y0 + 9, "BRK", f->brakes ? C_YELLOW : C_DGREY, 1);
    gfx_text(x + 16, y0 + 9, "AUTO", player.autopull_active ? C_GREEN : (player.autopull ? C_LGREY : C_DGREY), 1);

    /* throttle, fuel */
    x = 80;
    gfx_text(x, y0 + 3, "THR", C_LGREY, 1);
    bar(x + 14, y0 + 4, 24, f->throttle, 256, C_CYAN);
    gfx_text(x, y0 + 9, "FUL", (player.warn & WARN_FUEL) && (game.tick & 8) ? C_RED : C_LGREY, 1);
    bar(x + 14, y0 + 10, 24, f->fuel, d->fuel, level_colour(f->fuel, d->fuel));

    /* ordnance */
    x = 124;
    {
        const GunType *g1 = &player_gun_types[player.gun_type];
        if (player.gun2_type >= 0) {
            /* two groups, short labels, a narrow gap: "20M800 13M950" */
            int w;
            sprintf(buf, "%s%d", g1->short_label, player.gun_ammo);
            gfx_text(x, y0 + 3, buf, player.gun_ammo > 0 ? C_WHITE : C_RED, 1);
            w = gfx_text_width(buf, 1) + 2;
            sprintf(buf, "%s%d", player_gun_types[player.gun2_type].short_label, player.gun2_ammo);
            gfx_text(x + w, y0 + 3, buf, player.gun2_ammo > 0 ? C_WHITE : C_RED, 1);
        } else {
            sprintf(buf, player.gun_type == GUN_MG17 ? "%s %4d" : player.gun_type == GUN_BK37 ? "%s %2d" : "%s %3d",
                    g1->label, player.gun_ammo);
            gfx_text(x, y0 + 3, buf, player.gun_ammo > 0 ? C_WHITE : C_RED, 1);
        }
    }
    if (d->centre_bomb[0]) {
        u8 c = player.centre_bomb >= 0 ? C_YELLOW : C_DGREY;
        gfx_fill_rect(x, y0 + 10, 9, 3, c);
        gfx_vline(x - 1, y0 + 9, y0 + 13, c);
    }
    for (i = 0; i < (d->wing_bomb[0] ? d->wing_count : 0); i++)
        gfx_fill_rect(x + 12 + i * 5, y0 + 10, 3, 3, i < player.wing_bombs ? C_YELLOW : C_DGREY);

    /* damage */
    x = 176;
    gfx_text(x, y0 + 3, "AIR", player.controls_hit ? C_AMBER : C_LGREY, 1);
    bar(x + 14, y0 + 4, 22, player.hp_airframe, d->hp_airframe, level_colour(player.hp_airframe, d->hp_airframe));
    gfx_text(x, y0 + 9, "ENG", player.hp_engine == 0 && (game.tick & 8) ? C_RED : C_LGREY, 1);
    bar(x + 14, y0 + 10, 22, player.hp_engine, d->hp_engine, level_colour(player.hp_engine, d->hp_engine));

    /* g meter */
    x = 218;
    flight_g_text(buf, f->g_load);
    strcat(buf, "G");
    gfx_text(x, y0 + 3, buf, f->g_load > 5 * 256 ? C_RED : f->g_load < -256 ? C_AMBER : C_LGREY, 1);
    if (d->siren)
        gfx_text(x, y0 + 9, "SIREN", player.siren > 40 ? C_YELLOW : C_DGREY, 1);

    /* rear gunner: green, amber when wounded, red when dead; blinks while firing */
    if (d->rear_type[0]) {
        u8 c = player.hp_gunner <= 0 ? C_RED : player.hp_gunner < 50 ? C_AMBER : C_GREEN;
        if (gunner.ammo <= 0)
            c = C_DGREY;
        if (gunner.target >= 0 && (game.tick & 2))
            c = C_WHITE;
        gfx_text(x + 24, y0 + 9, "GNR", c, 1);
    }

    /* aircraft name */
    gfx_text(UI_W - gfx_text_width(d->name, 1) - 3, y0 + 3, d->name, C_GREY, 1);
    if (game.aim_aid)
        gfx_text(UI_W - gfx_text_width("AIM", 1) - 3, y0 + 9, "AIM", C_YELLOW, 1);
}

/* ---------------------------------------------------------------- aircraft dialog */

void hud_loadout(const PlaneDef *d, char *buf) {
    char *p = buf;
    *p = 0;
    if (d->centre_bomb[0])
        p += sprintf(p, "%.7s + ", d->centre_bomb);
    if (d->wing_bomb[0])
        p += sprintf(p, "%d X %.7s + ", d->wing_count, d->wing_bomb);
    if (!d->centre_bomb[0] && !d->wing_bomb[0] && !d->gun2_type[0]) {
        /* guns only: say how many rounds (the G-1's 24 shells) */
        sprintf(p, "%d X %.7s, %d ROUNDS EACH", d->gun_count, d->gun_type, d->gun_ammo);
        return;
    }
    p += sprintf(p, "%d X %.7s", d->gun_count, d->gun_type);
    if (d->gun2_type[0])
        sprintf(p, " + %d X %.7s", d->gun2_count, d->gun2_type);
}

void hud_aircraft_dialog(int sel, int planned, int area_h, const char *keys) {
    int i, x, y;
    int w = 280, h = 20 + N_PLAYER_PLANES * 7 + 24 + (keys ? 10 : 0);
    int x0 = (UI_W - w) / 2, y0 = MAX(2, (area_h - h) / 2), dy;
    const PlaneDef *d;
    char buf[96];
    /* dim what is behind (index 0 is transparent on a UI layer: C_BLACK) */
    for (y = 0; y < area_h; y++)
        for (x = (y & 1); x < UI_W; x += 2)
            gfx_pixel(x, y, C_BLACK);
    gfx_fill_rect(x0, y0, w, h, C_BLACK);
    gfx_fill_rect(x0 + 1, y0 + 1, w - 2, h - 2, C_PANEL_HI);
    gfx_fill_rect(x0 + 2, y0 + 2, w - 4, h - 4, C_BLACK);
    gfx_text(x0 + 8, y0 + 7, "CHOOSE YOUR AIRCRAFT", C_YELLOW, 1);
    /* one line each */
    for (i = 0; i < N_PLAYER_PLANES; i++) {
        int ry = y0 + 18 + i * 7, on = i == sel;
        d = plane_def(player_planes[i]);
        if (!d)
            continue;
        if (on)
            gfx_fill_rect(x0 + 5, ry - 1, w - 10, 7, C_PANEL_HI);
        gfx_text(x0 + 10, ry, on ? ">" : " ", C_YELLOW, 1);
        gfx_text(x0 + 18, ry, d->name, on ? C_WHITE : C_LGREY, 1);
        if (i == planned)
            gfx_text(x0 + w - 10 - gfx_text_width("PLANNED FOR THIS MISSION", 1), ry,
                     "PLANNED FOR THIS MISSION", C_GREEN, 1);
    }
    /* the chosen one: its weapons and a line about it */
    dy = y0 + 20 + N_PLAYER_PLANES * 7;
    gfx_hline(x0 + 5, x0 + w - 6, dy, C_PANEL_HI);
    d = plane_def(player_planes[sel]);
    if (d) {
        hud_loadout(d, buf);
        gfx_text(x0 + 10, dy + 5, buf, C_WHITE, 1);
        gfx_text(x0 + 10, dy + 13, player_plane_notes[sel], C_LGREY, 1);
    }
    if (keys)
        gfx_text(x0 + 8, y0 + h - 11, keys, C_YELLOW, 1);
}
