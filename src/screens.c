/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* screens.c -- the campaign map, chapter introductions, high scores,
   options, key bindings, initials entry and the end of the campaign. */

#include <stdio.h>
#include <string.h>
#include "screens.h"
#include "menu.h"
#include "campaign.h"
#include "save.h"
#include "keys.h"
#include "audio.h"
#include "mission.h"
#include "config.h"
#include "gfx.h"
#include "palette.h"

static int ticks = 0;

static void footer(const char *s) {
    gfx_text(12, SCREEN_H - 14, s, C_YELLOW, 1);
}

static void heading(const char *s) {
    gfx_text_shadow(12, 9, s, C_YELLOW, C_BLACK, 2);
}

static int step(const InputState *in, int sel, int n) {
    if (n <= 0)
        return 0;
    if (in->pressed & ACT_UP)
        sel = (sel + n - 1) % n;
    if (in->pressed & ACT_DOWN)
        sel = (sel + 1) % n;
    return sel;
}

static const char *best_text(int best) {
    switch (best) {
    case BEST_WON:
        return "ACCOMPLISHED";
    case BEST_PARTIAL:
        return "AIRCRAFT LOST";
    case BEST_FAILED:
        return "FAILED";
    default:
        return "";
    }
}

/* ---------------------------------------------------------------- campaign */

static int camp_sel = 0;

void screen_campaign_enter(void) {
    int next = campaign_next();
    ticks = 0;
    camp_sel = next >= 0 ? next : MAX(0, campaign.nmissions - 1);
}

int screen_campaign_tick(const InputState *in) {
    ticks++;
    camp_sel = step(in, camp_sel, campaign.nmissions);
    if ((in->pressed & ACT_CONFIRM) && campaign_unlocked(camp_sel))
        return MENU_NEXT;
    if (in->pressed & ACT_MENU)
        return MENU_BACK;
    return MENU_NONE;
}

int screen_campaign_selected(void) {
    return camp_sel;
}

/* the list scrolls when the chapters do not fit between the heading and
   the footer: it keeps the selected mission and its chapter title in view */
#define CAMP_TOP     30
#define CAMP_BOTTOM  (SCREEN_H - 18)

static int camp_list_height(int *sel_y) {
    int c, y = 0;
    for (c = 0; c < campaign.nchapters; c++) {
        const Chapter *ch = &campaign.ch[c];
        if (camp_sel >= ch->first && camp_sel < ch->first + ch->nmissions)
            *sel_y = y + 8 * (camp_sel - ch->first + 1);
        y += 8 + 8 * ch->nmissions + 3;
    }
    return y + (campaign_complete() ? 10 : 0);
}

static int camp_scroll(void) {
    int sel_y = 0, h = camp_list_height(&sel_y), room = CAMP_BOTTOM - CAMP_TOP;
    if (h <= room)
        return 0;
    /* the selected row in the middle, clamped to the ends of the list */
    return CLAMP(sel_y - room / 2, 0, h - room);
}

void screen_campaign_draw(void) {
    int c, i, y = CAMP_TOP - camp_scroll();
    char buf[80];
    menu_backdrop(1);
    if (campaign.nmissions == 0)
        gfx_text(16, 40, "NO CAMPAIGN: DATA/CAMPAIGN.TXT IS MISSING", C_RED, 1);
    gfx_clip(0, CAMP_TOP - 2, SCREEN_W, CAMP_BOTTOM);
    for (c = 0; c < campaign.nchapters; c++) {
        const Chapter *ch = &campaign.ch[c];
        int open = campaign_unlocked(ch->first);
        sprintf(buf, "%.38s", ch->title);
        menu_upper(buf);
        gfx_text(14, y, buf, open ? C_YELLOW : C_GREY, 1);
        sprintf(buf, "%.30s", ch->date);
        menu_upper(buf);
        gfx_text(SCREEN_W - 14 - gfx_text_width(buf, 1), y, buf, open ? C_LGREY : C_GREY, 1);
        y += 8;
        for (i = ch->first; i < ch->first + ch->nmissions; i++) {
            int unl = campaign_unlocked(i), done = campaign_done(i);
            MissionRecord *r = save_record(campaign.ids[i], 0);
            u8 col = !unl ? C_GREY : i == camp_sel ? C_WHITE : done ? C_GREEN : C_LGREY;
            const char *mark = done ? "+" : unl ? "*" : "-";
            if (i == camp_sel)
                gfx_fill_rect(16, y - 1, SCREEN_W - 32, 7, C_PANEL_HI);
            sprintf(buf, "%s %-5.8s %.40s", mark, campaign.ids[i], unl ? campaign.titles[i] : "LOCKED");
            menu_upper(buf);
            gfx_text(20, y, buf, col, 1);
            if (r && r->nscores) {
                sprintf(buf, "%d", r->scores[0].score);
                gfx_text(SCREEN_W - 20 - gfx_text_width(buf, 1), y, buf, col, 1);
            }
            y += 8;
        }
        y += 3;
    }
    if (campaign_complete())
        gfx_text(14, y + 2, "THE CAMPAIGN IS COMPLETE - EVERY MISSION CAN BE FLOWN AGAIN", C_GREEN, 1);
    gfx_clip_reset();
    heading("CAMPAIGN");
    footer("UP/DOWN CHOOSE   ENTER = BRIEFING   ESC = BACK");
}

/* ---------------------------------------------------------------- chapter */

static int chapter = 0;

void screen_chapter_enter(int c) {
    ticks = 0;
    chapter = CLAMP(c, 0, MAX(0, campaign.nchapters - 1));
}

int screen_chapter_tick(const InputState *in) {
    ticks++;
    if (ticks > 10 && (in->pressed & ACT_CONFIRM))
        return MENU_NEXT;
    if (in->pressed & ACT_MENU)
        return MENU_BACK;
    return MENU_NONE;
}

void screen_chapter_draw(void) {
    const Chapter *ch = &campaign.ch[chapter];
    char buf[64];
    menu_backdrop(1);
    sprintf(buf, "%.38s", ch->title);
    heading(menu_upper(buf));
    sprintf(buf, "%.38s", ch->date);
    gfx_text(12, 25, menu_upper(buf), C_LGREY, 1);
    menu_text_wrap(12, 40, SCREEN_W - 24, SCREEN_H - 26, ch->intro, C_WHITE);
    footer("ENTER = TO THE BRIEFING   ESC = BACK");
}

/* ---------------------------------------------------------------- the end */

int screen_end_tick(const InputState *in) {
    ticks++;
    if (ticks > 30 && (in->pressed & (ACT_CONFIRM | ACT_MENU)))
        return MENU_NEXT;
    return MENU_NONE;
}

void screen_end_enter(void) {
    ticks = 0;
}

void screen_end_draw(void) {
    menu_backdrop(1);
    heading("THE CAMPAIGN IS OVER");
    menu_text_wrap(12, 34, SCREEN_W - 24, SCREEN_H - 26, campaign.ending, C_WHITE);
    footer("ENTER = BACK TO THE TITLE");
}

/* ---------------------------------------------------------------- scores */

static char score_ids[MAX_MISSIONS][16], score_titles[MAX_MISSIONS][48];
static int score_n = 0, score_sel = 0;

void screen_scores_enter(const char *start_id) {
    int i;
    ticks = 0;
    score_n = mission_list(score_ids, score_titles, MAX_MISSIONS);
    for (i = 0; start_id && i < score_n; i++)
        if (!strcmp(score_ids[i], start_id))
            score_sel = i;
    if (score_sel >= score_n)
        score_sel = 0;
}

int screen_scores_tick(const InputState *in) {
    ticks++;
    if (score_n > 0) {
        if (in->pressed & (ACT_LEFT | ACT_UP))
            score_sel = (score_sel + score_n - 1) % score_n;
        if (in->pressed & (ACT_RIGHT | ACT_DOWN))
            score_sel = (score_sel + 1) % score_n;
    }
    if (in->pressed & (ACT_MENU | ACT_CONFIRM))
        return MENU_BACK;
    return MENU_NONE;
}

void screen_scores_draw(void) {
    char buf[80];
    const MissionRecord *r;
    int i, ci;
    menu_backdrop(1);
    heading("HIGH SCORES");
    if (score_n == 0) {
        footer("ESC = BACK");
        return;
    }
    ci = campaign_index(score_ids[score_sel]);
    if (ci >= 0 && !campaign_unlocked(ci)) {
        sprintf(buf, "%s  LOCKED", score_ids[score_sel]);
    } else {
        sprintf(buf, "%s  %.40s", score_ids[score_sel], score_titles[score_sel]);
    }
    gfx_text(12, 30, menu_upper(buf), C_WHITE, 1);
    sprintf(buf, "%d / %d", score_sel + 1, score_n);
    gfx_text(SCREEN_W - 12 - gfx_text_width(buf, 1), 30, buf, C_LGREY, 1);
    r = save_record(score_ids[score_sel], 0);
    if (r && r->best)
        gfx_text(12, 40, best_text(r->best), r->best == BEST_WON ? C_GREEN : r->best == BEST_PARTIAL ? C_AMBER : C_RED, 1);
    for (i = 0; i < MAX_SCORES; i++) {
        int y = 60 + i * 16;
        sprintf(buf, "%d.", i + 1);
        gfx_text_shadow(60, y, buf, C_LGREY, C_BLACK, 2);
        if (r && i < r->nscores) {
            gfx_text_shadow(90, y, r->scores[i].name, C_YELLOW, C_BLACK, 2);
            sprintf(buf, "%7d", r->scores[i].score);
            gfx_text_shadow(150, y, buf, C_WHITE, C_BLACK, 2);
        } else {
            gfx_text_shadow(90, y, "---", C_DGREY, C_BLACK, 2);
        }
    }
    footer("LEFT/RIGHT = MISSION   ESC = BACK");
}

/* ---------------------------------------------------------------- options */

#define OPT_DIFF     0
#define OPT_AUTOPULL 1
#define OPT_AIM      2
#define OPT_VOLUME   3
#define OPT_MUSIC    4
#define OPT_FULL     5
#define OPT_DISPLAY  6
#define OPT_UISCALE  7
#define OPT_ALL      8
#define OPT_CONTROLS 9
#define OPT_BACK     10
#define N_OPTS       11

static int opt_sel = 0;

void screen_options_enter(void) {
    ticks = 0;
    save.settings.fullscreen = plat_is_fullscreen();
}

static void opt_change(int dir) {
    Settings *s = &save.settings;
    switch (opt_sel) {
    case OPT_DIFF:
        s->difficulty = s->difficulty == DIFF_EASY ? DIFF_NORMAL : DIFF_EASY;
        break;
    case OPT_AUTOPULL:
        s->autopull ^= 1;
        break;
    case OPT_AIM:
        s->aim_aid ^= 1;
        break;
    case OPT_VOLUME:
        s->volume = CLAMP(s->volume + dir * 32, 0, 256);
        plat_set_master_volume(s->volume);
        break;
    case OPT_ALL:
        s->all_missions ^= 1;
        break;
    case OPT_MUSIC:
        s->music = CLAMP(s->music + dir * 32, 0, 256);
        audio_music_volume(s->music);
        break;
    case OPT_FULL:
        s->fullscreen ^= 1;
        plat_set_fullscreen(s->fullscreen);
        break;
    case OPT_DISPLAY:
        s->display = s->display == DISPLAY_FULL ? DISPLAY_RETRO : DISPLAY_FULL;
        break;
    case OPT_UISCALE:
        s->ui_scale = (s->ui_scale + dir + MAX_UI_SCALE + 1) % (MAX_UI_SCALE + 1);
        break;
    }
}

int screen_options_tick(const InputState *in) {
    ticks++;
    opt_sel = step(in, opt_sel, N_OPTS);
    if (in->pressed & ACT_LEFT)
        opt_change(-1);
    if (in->pressed & ACT_RIGHT)
        opt_change(1);
    if (in->pressed & ACT_CONFIRM) {
        if (opt_sel == OPT_CONTROLS)
            return MENU_CONTROLS;
        if (opt_sel == OPT_BACK)
            return MENU_BACK;
        opt_change(1);
    }
    if (in->pressed & ACT_MENU)
        return MENU_BACK;
    return MENU_NONE;
}

void screen_options_draw(void) {
    const Settings *s = &save.settings;
    static const char *labels[N_OPTS] = {
        "DIFFICULTY", "AUTO PULL-OUT AT TAKE-OFF", "AIMING AID AT TAKE-OFF", "SOUND VOLUME",
        "MUSIC VOLUME", "FULLSCREEN", "DISPLAY IN FLIGHT", "UI SIZE AT FULL RESOLUTION",
        "ALL MISSIONS OPEN", "CONTROLS...", "BACK"
    };
    int ww, wh;
    int i;
    char buf[32];
    menu_backdrop(1);
    heading("OPTIONS");
    for (i = 0; i < N_OPTS; i++) {
        int y = 33 + i * 10;
        u8 c = i == opt_sel ? C_YELLOW : C_LGREY;
        const char *v = "";
        if (i == opt_sel)
            gfx_text(16, y, ">", C_YELLOW, 1);
        gfx_text(24, y, labels[i], c, 1);
        switch (i) {
        case OPT_DIFF:
            v = s->difficulty == DIFF_EASY ? "EASY" : "NORMAL";
            break;
        case OPT_AUTOPULL:
            v = s->autopull ? "ON" : "OFF";
            break;
        case OPT_AIM:
            v = s->aim_aid ? "ON" : "OFF";
            break;
        case OPT_VOLUME:
            sprintf(buf, "%d%%", s->volume * 100 / 256);
            v = buf;
            break;
        case OPT_MUSIC:
            if (s->music)
                sprintf(buf, "%d%%", s->music * 100 / 256);
            else
                strcpy(buf, "OFF");
            v = buf;
            break;
        case OPT_ALL:
            v = s->all_missions ? "ON" : "OFF";
            break;
        case OPT_FULL:
            v = s->fullscreen ? "ON" : "OFF";
            break;
        case OPT_DISPLAY:
            v = s->display == DISPLAY_FULL ? "FULL RESOLUTION" : "RETRO 320X200";
            break;
        case OPT_UISCALE:
            plat_window_size(&ww, &wh);
            if (s->ui_scale)
                sprintf(buf, "%dX", s->ui_scale);
            else
                sprintf(buf, "AUTO (%dX)", gfx_ui_auto_scale(ww, wh));
            v = buf;
            break;
        }
        gfx_text(190, y, v, c, 1);
    }
    if (opt_sel == OPT_DISPLAY || opt_sel == OPT_UISCALE) {
        gfx_text(24, 146, "FULL RESOLUTION DRAWS THE BATTLE 1:1 IN THE WINDOW'S", C_LGREY, 1);
        gfx_text(24, 153, "PIXELS: A BIGGER WINDOW SHOWS MORE. ONLY THE PANEL", C_LGREY, 1);
        gfx_text(24, 160, "AND TEXT ARE SCALED UP. F10 SWITCHES IN FLIGHT.", C_LGREY, 1);
    } else if (opt_sel == OPT_ALL) {
        gfx_text(24, 146, "ON: EVERY CAMPAIGN MISSION CAN BE FLOWN AT ONCE, IN", C_LGREY, 1);
        gfx_text(24, 153, "THE CAMPAIGN AND IN FREE FLIGHT. PROGRESS IS STILL", C_LGREY, 1);
        gfx_text(24, 160, "KEPT, AND OFF LOCKS THEM AGAIN AS BEFORE.", C_LGREY, 1);
    } else {
        gfx_text(24, 146, "EASY: THE FLAK AND THE FIGHTERS AIM WORSE AND", C_LGREY, 1);
        gfx_text(24, 153, "HITS DO LESS DAMAGE. F2 AND C STILL TOGGLE THE", C_LGREY, 1);
        gfx_text(24, 160, "AIMING AID AND THE PULL-OUT IN FLIGHT.", C_LGREY, 1);
    }
    footer("UP/DOWN CHOOSE   LEFT/RIGHT CHANGE   ESC = BACK");
}

/* ---------------------------------------------------------------- controls */

static int ctl_sel = 0, ctl_wait = 0;

void screen_controls_enter(void) {
    ticks = 0;
    ctl_wait = 0;
}

static void bind(int i, int key) {
    int k;
    /* a key used by another action changes places with this one */
    for (k = 0; k < N_BINDABLE; k++)
        if (k != i && save.settings.keys[k] == key)
            save.settings.keys[k] = save.settings.keys[i];
    save.settings.keys[i] = key;
    for (k = 0; k < N_BINDABLE; k++)
        plat_bind_key(bindable[k].act, save.settings.keys[k]);
}

int screen_controls_tick(const InputState *in) {
    int n = N_BINDABLE + 2;
    ticks++;
    if (ctl_wait) {
        int key = plat_last_key();
        ctl_wait++;
        if (in->pressed & ACT_MENU) {
            ctl_wait = 0;
        } else if (ctl_wait > 3 && key_allowed(key)) {
            bind(ctl_sel, key);
            ctl_wait = 0;
        }
        return MENU_NONE;
    }
    ctl_sel = step(in, ctl_sel, n);
    if (in->pressed & ACT_CONFIRM) {
        if (ctl_sel < N_BINDABLE) {
            ctl_wait = 1;
            plat_last_key();         /* forget the key that chose this */
        } else if (ctl_sel == N_BINDABLE) {
            int i;
            for (i = 0; i < N_BINDABLE; i++)
                bind(i, bindable[i].def);
        } else {
            return MENU_BACK;
        }
    }
    if (in->pressed & ACT_MENU)
        return MENU_BACK;
    return MENU_NONE;
}

void screen_controls_draw(void) {
    int i;
    menu_backdrop(1);
    heading("CONTROLS");
    for (i = 0; i < N_BINDABLE + 2; i++) {
        int y = 30 + i * 10;
        u8 c = i == ctl_sel ? C_YELLOW : C_LGREY;
        if (i == ctl_sel)
            gfx_text(16, y, ">", C_YELLOW, 1);
        if (i < N_BINDABLE) {
            gfx_text(24, y, bindable[i].label, c, 1);
            if (ctl_wait && i == ctl_sel) {
                if ((ticks / 6) & 1)
                    gfx_text(150, y, "PRESS A KEY", C_WHITE, 1);
            } else {
                gfx_text(150, y, key_name(save.settings.keys[i]), c, 1);
            }
        } else {
            gfx_text(24, y + 4, i == N_BINDABLE ? "RESET TO DEFAULTS" : "BACK", c, 1);
        }
    }
    gfx_text(24, 154, "ALWAYS: ARROWS AND KEYPAD 8/2/4/6, A GAMEPAD,", C_LGREY, 1);
    gfx_text(24, 167, "F1 HELP, F2 AIM AID, F10 DISPLAY, F11 FULLSCREEN", C_LGREY, 1);
    footer(ctl_wait ? "PRESS THE NEW KEY   ESC = CANCEL" : "ENTER = CHANGE   ESC = BACK");
}

/* ---------------------------------------------------------------- help */

void screen_help_draw(void) {
    static const char *const fixed[][2] = {
        { "MENU / RESTART AFTER A CRASH", "ESC / R" },
        { "AIMING AID / DEBUG INFO", "F2 / F3" },
        { "DISPLAY / FULLSCREEN / SCREENSHOT", "F10 / F11 / F12" },
        { "WATCH THE REPLAY (DEBRIEFING)", "V" }
    };
    char buf[48];
    int i, y = 28;
    menu_backdrop(1);
    heading("HELP: CONTROLS");
    for (i = 0; i < N_BINDABLE; i++, y += 9) {
        const char *label = bindable[i].label;
        if (bindable[i].act == ACT_PULL)
            label = "PULL UP (NOSE UP)";
        else if (bindable[i].act == ACT_PUSH)
            label = "PUSH (NOSE DOWN)";
        else if (bindable[i].act == ACT_FLIP)
            label = "ROLL OVER / TURN ON THE GROUND";
        gfx_text(16, y, label, C_LGREY, 1);
        strcpy(buf, key_name(save.settings.keys[i]));
        if (bindable[i].act == ACT_BOMB)
            strcat(buf, " / ENTER");
        else if (bindable[i].act == ACT_THR_UP)
            strcat(buf, " / LEFT SHIFT");
        else if (bindable[i].act == ACT_FLIP)
            strcat(buf, " / RIGHT / X");
        gfx_text(190, y, buf, C_WHITE, 1);
    }
    for (i = 0; i < ARRAY_LEN(fixed); i++, y += 9) {
        gfx_text(16, y, fixed[i][0], C_LGREY, 1);
        gfx_text(190, y, fixed[i][1], C_WHITE, 1);
    }
    y += 3;
    gfx_text(16, y, "KEYPAD 8/2/4/6 AND A GAMEPAD WORK TOO. OPTIONS > CONTROLS REBINDS.", C_GREY, 1);
    gfx_text(16, y + 9, "DIVE: BRAKES OUT, THROTTLE BACK, AIM, BOMB, THEN PULL UP.", C_AMBER, 1);
    footer("F1 / ESC / ENTER = CLOSE");
}

/* ---------------------------------------------------------------- initials */

static char name_buf[4];
static int name_pos = 0, name_score = 0, name_rank = 0;
static char name_mission[16];

void screen_name_enter(const char *mission_id, int score, int rank) {
    ticks = 0;
    strncpy(name_mission, mission_id, sizeof(name_mission) - 1);
    name_mission[sizeof(name_mission) - 1] = 0;
    name_score = score;
    name_rank = rank;
    memcpy(name_buf, save.settings.name, 4);
    name_buf[3] = 0;
    name_pos = 0;
    plat_last_char();
}

static char next_letter(char c, int dir) {
    static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
    const char *p = strchr(set, c);
    int i = p ? (int)(p - set) : 0, n = (int)strlen(set);
    return set[(i + dir + n) % n];
}

int screen_name_tick(const InputState *in) {
    int ch = plat_last_char();
    ticks++;
    if (ch >= 'a' && ch <= 'z')
        ch = ch - 'a' + 'A';
    if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ') {
        name_buf[name_pos] = (char)ch;
        if (name_pos < 2)
            name_pos++;
    }
    if (in->pressed & ACT_UP)
        name_buf[name_pos] = next_letter(name_buf[name_pos], 1);
    if (in->pressed & ACT_DOWN)
        name_buf[name_pos] = next_letter(name_buf[name_pos], -1);
    if ((in->pressed & ACT_LEFT) && name_pos > 0)
        name_pos--;
    if ((in->pressed & ACT_RIGHT) && name_pos < 2)
        name_pos++;
    if (ticks > 10 && (in->pressed & (ACT_CONFIRM | ACT_MENU))) {
        save_add_score(name_mission, name_score, name_buf);
        memcpy(save.settings.name, name_buf, 4);
        return MENU_NEXT;
    }
    return MENU_NONE;
}

void screen_name_draw(void) {
    char buf[80];
    int i;
    menu_backdrop(1);
    heading("A NEW HIGH SCORE");
    sprintf(buf, "%d POINTS - PLACE %d ON THE TABLE FOR %.10s", name_score, name_rank + 1, name_mission);
    gfx_text(12, 30, menu_upper(buf), C_WHITE, 1);
    gfx_text(12, 50, "YOUR INITIALS:", C_LGREY, 1);
    for (i = 0; i < 3; i++) {
        int x = 110 + i * 34;
        buf[0] = name_buf[i];
        buf[1] = 0;
        gfx_text_shadow(x, 70, buf[0] == ' ' ? "_" : buf, i == name_pos ? C_YELLOW : C_WHITE, C_BLACK, 4);
        if (i == name_pos && ((ticks / 8) & 1))
            gfx_hline(x - 2, x + 14, 94, C_YELLOW);
    }
    gfx_text(12, 120, "TYPE THEM, OR UP/DOWN CHANGES A LETTER AND", C_LGREY, 1);
    gfx_text(12, 127, "LEFT/RIGHT MOVES.", C_LGREY, 1);
    footer("ENTER = DONE");
}
