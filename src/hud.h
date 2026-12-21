/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* hud.h -- instrument strip, dive-angle overlay and warnings */

#ifndef STUKA_HUD_H
#define STUKA_HUD_H

#include "flight.h"

void hud_draw_world_overlay(int cam_x, int cam_y);  /* inside the view */
void hud_draw_panel(void);                          /* bottom strip */
/* "SC500 + 4 X SC50, 2 X MG17" and the like */
void hud_loadout(const PlaneDef *d, char *buf);
/* The aircraft dialog over the top area_h rows of the UI layer: the
   player's aircraft with sel highlighted and the mission's own (planned,
   or -1) marked. keys: a line of keys inside the box, or NULL. */
void hud_aircraft_dialog(int sel, int planned, int area_h, const char *keys);

#endif
