/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* menu.h -- title, mission selection, briefing and debriefing screens.
   main.c owns the state machine; these draw and read the menus. */

#ifndef STUKA_MENU_H
#define STUKA_MENU_H

#include "plat.h"

#define MENU_NONE  0
#define MENU_NEXT  1     /* confirm / go on */
#define MENU_BACK  2
#define MENU_QUIT  3
#define MENU_RETRY 4
#define MENU_CAMPAIGN 10 /* title menu choices */
#define MENU_FREE     11
#define MENU_SCORES   12
#define MENU_OPTIONS  13
#define MENU_CONTROLS 14

void menu_init(void);
void menu_free(void);

void menu_title_enter(void);
int  menu_title_tick(const InputState *in);
void menu_title_draw(void);

void menu_select_enter(void);
int  menu_select_tick(const InputState *in);
void menu_select_draw(void);
const char *menu_selected_mission(void);

/* the briefing is drawn for the mission game_start() has loaded */
int  menu_brief_tick(const InputState *in);
void menu_brief_draw(void);
/* the aircraft dialog after the briefing: it opens on the mission's own
   aircraft; MENU_NEXT takes off in menu_plane_choice() */
void menu_aircraft_enter(void);
int  menu_aircraft_tick(const InputState *in);
void menu_aircraft_draw(void);
const char *menu_plane_choice(void);

int  menu_debrief_tick(const InputState *in);
void menu_debrief_draw(void);

int  menu_tick_count(void);

/* shared drawing helpers */
void menu_backdrop(int dark);
int  menu_text_wrap(int x, int y, int width, int ymax, const char *s, u8 c);
char *menu_upper(char *s);

#endif
