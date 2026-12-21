/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* screens.h -- campaign, chapter introduction, high scores, options,
   controls, initials entry and the campaign's end. Ticks return MENU_*
   codes (menu.h); main.c owns the state machine. */

#ifndef STUKA_SCREENS_H
#define STUKA_SCREENS_H

#include "plat.h"

void screen_campaign_enter(void);
int  screen_campaign_tick(const InputState *in);
void screen_campaign_draw(void);
int  screen_campaign_selected(void);        /* flat campaign index */

void screen_chapter_enter(int chapter);
int  screen_chapter_tick(const InputState *in);
void screen_chapter_draw(void);

void screen_end_enter(void);
int  screen_end_tick(const InputState *in);
void screen_end_draw(void);

void screen_scores_enter(const char *start_id);
int  screen_scores_tick(const InputState *in);
void screen_scores_draw(void);

void screen_options_enter(void);
int  screen_options_tick(const InputState *in);
void screen_options_draw(void);

void screen_controls_enter(void);
int  screen_controls_tick(const InputState *in);
void screen_controls_draw(void);

/* F1 anywhere: the controls with the keys as bound now. Drawn over
   whatever screen is open; main.c pauses the game behind it. */
void screen_help_draw(void);

void screen_name_enter(const char *mission_id, int score, int rank);
int  screen_name_tick(const InputState *in);
void screen_name_draw(void);

#endif
