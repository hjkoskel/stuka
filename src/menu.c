/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "config.h"
#include "gfx.h"
#include "palette.h"
#include "sprite.h"
#include "fixmath.h"
#include "flight.h"
#include "player.h"
#include "game.h"
#include "mission.h"
#include "units.h"
#include "world.h"
#include "campaign.h"
#include "save.h"
#include "hud.h"

static int ticks = 0;
static RotSprite title_rot;
static int title_rot_ok = 0;

static char ids[MAX_MISSIONS][16];
static char titles[MAX_MISSIONS][48];
static int nmissions = 0, sel = 0;

static int plane_sel = 0;            /* the aircraft dialog's choice */

int menu_tick_count(void) {
    return ticks;
}

void menu_init(void) {
    Sprite *s = sprite_get("ju87b");
    if (!title_rot_ok && s) {
        rot_build(&title_rot, s->img, s->px, s->py, 0, 256);
        title_rot_ok = 1;
    }
}

void menu_free(void) {
    if (title_rot_ok) {
        rot_free(&title_rot);
        title_rot_ok = 0;
    }
}

/* ---------------------------------------------------------------- helpers */

void menu_backdrop(int dark) {
    int y, x;
    for (y = 0; y < SCREEN_H; y++) {
        int f = y * (PAL_SKY_N - 1) * 16 / SCREEN_H;
        for (x = 0; x < SCREEN_W; x++)
            g_fb[y * g_fb_w + x] = (u8)(PAL_SKY + (f >> 4) + (DITHER_ON(x, y, f & 15) ? 1 : 0));
    }
    for (x = 0; x < SCREEN_W; x++) {
        int h = 150 + ((x * 37) % 7) + (x % 23 < 4 ? -4 : 0);
        gfx_vline(x, h, SCREEN_H - 1, (u8)(PAL_HILLS + 4 + (x % 5 == 0)));
    }
    gfx_fill_rect(0, 172, SCREEN_W, 28, PAL_GRASS + 4);
    gfx_hline(0, SCREEN_W - 1, 172, PAL_GRASS + 1);
    if (dark) {
        /* a solid dark panel: the small 3x5 text reads clearly on it, as
           it did not on a dithered one */
        gfx_fill_rect(4, 4, SCREEN_W - 8, SCREEN_H - 8, C_PANEL);
    }
}

/* upper-case in place, for the 3x5 font */
char *menu_upper(char *s) {
    char *p;
    for (p = s; *p; p++)
        if (*p >= 'a' && *p <= 'z')
            *p = (char)(*p - 'a' + 'A');
    return s;
}

/* word-wrapped text; returns the y below the last line */
int menu_text_wrap(int x, int y, int width, int ymax, const char *s, u8 c) {
    char line[96];
    int max = MIN((int)sizeof(line) - 1, width / 4);
    while (*s && y <= ymax) {
        int n = 0, cut = -1;
        if (*s == '\n') {
            y += 4;                       /* paragraph gap */
            s++;
            continue;
        }
        while (s[n] && s[n] != '\n' && n < max) {
            if (s[n] == ' ')
                cut = n;
            n++;
        }
        if (s[n] && s[n] != '\n' && s[n] != ' ' && cut > 0)
            n = cut;
        memcpy(line, s, (size_t)n);
        line[n] = 0;
        menu_upper(line);
        gfx_text(x, y, line, c, 1);
        y += 7;
        s += n;
        while (*s == ' ')
            s++;
        if (*s == '\n')
            s++;
    }
    return y;
}

static int locked(int i) {
    int ci = campaign_index(ids[i]);
    return ci >= 0 && !campaign_unlocked(ci);
}

/* ---------------------------------------------------------------- title */

static const char *title_items[] = { "CAMPAIGN", "FREE FLIGHT", "HIGH SCORES", "OPTIONS", "QUIT" };
static const int title_codes[] = { MENU_CAMPAIGN, MENU_FREE, MENU_SCORES, MENU_OPTIONS, MENU_QUIT };
static int title_sel = 0;

void menu_title_enter(void) {
    ticks = 0;
}

int menu_title_tick(const InputState *in) {
    int n = ARRAY_LEN(title_items);
    ticks++;
    if (in->pressed & ACT_UP)
        title_sel = (title_sel + n - 1) % n;
    if (in->pressed & ACT_DOWN)
        title_sel = (title_sel + 1) % n;
    if (in->pressed & ACT_CONFIRM)
        return title_codes[title_sel];
    if (in->pressed & ACT_MENU)
        return MENU_QUIT;
    return MENU_NONE;
}

void menu_title_draw(void) {
    int i;
    menu_backdrop(0);
    if (title_rot_ok) {
        /* a Stuka peeling off into its dive */
        int t = ticks % 240;
        rot_draw(&title_rot, ANG(350) - ANG(t / 4), 220 + t / 6, 60 + t / 5);
    }
    gfx_text_shadow(24, 24, "STUKA", C_YELLOW, C_BLACK, 4);
    /* the small text on solid strips, not on the dithered sky and grass */
    gfx_fill_rect(22, 47, gfx_text_width("JU 87 DIVE BOMBER - EASTERN FRONT 1941-1944", 1) + 8, 11, C_PANEL);
    gfx_text_shadow(26, 50, "JU 87 DIVE BOMBER - EASTERN FRONT 1941-1944", C_WHITE, C_BLACK, 1);
    for (i = 0; i < ARRAY_LEN(title_items); i++) {
        int y = 76 + i * 15;
        u8 c = i == title_sel ? C_YELLOW : C_LGREY;
        if (i == title_sel && ((ticks / 8) & 1))
            gfx_text_shadow(28, y, ">", C_YELLOW, C_BLACK, 2);
        gfx_text_shadow(44, y, title_items[i], c, C_BLACK, 2);
    }
    gfx_fill_rect(16, 167, gfx_text_width("A TRIPLANE CLASSIC DERIVATIVE - GPL V3", 1) + 8, 28, C_PANEL);
    gfx_fill_rect(SCREEN_W - 24 - gfx_text_width("F1 = HELP", 1), 183, gfx_text_width("F1 = HELP", 1) + 8, 12,
                  C_PANEL);
    gfx_text_shadow(20, 170, "DESIGNED BY HENRI KOSKELA", C_LGREY, C_BLACK, 1);
    gfx_text_shadow(20, 178, "INSPIRED BY TRIPLANE TURMOIL", C_LGREY, C_BLACK, 1);
    gfx_text_shadow(20, 186, "A TRIPLANE CLASSIC DERIVATIVE - GPL V3", C_LGREY, C_BLACK, 1);
    gfx_text_shadow(SCREEN_W - 20 - gfx_text_width("F1 = HELP", 1), 186, "F1 = HELP", C_LGREY, C_BLACK, 1);
    {
        char ver[24];
        sprintf(ver, "V%.16s", STUKA_VERSION);
        gfx_fill_rect(SCREEN_W - 24 - gfx_text_width(ver, 1), 167, gfx_text_width(ver, 1) + 8, 12, C_PANEL);
        gfx_text_shadow(SCREEN_W - 20 - gfx_text_width(ver, 1), 170, ver, C_LGREY, C_BLACK, 1);
    }
}

/* ---------------------------------------------------------------- missions */

void menu_select_enter(void) {
    ticks = 0;
    nmissions = mission_list(ids, titles, MAX_MISSIONS);
    if (sel >= nmissions)
        sel = 0;
    plane_sel = 0;
}

int menu_select_tick(const InputState *in) {
    ticks++;
    if (nmissions > 0) {
        if (in->pressed & ACT_UP)
            sel = (sel + nmissions - 1) % nmissions;
        if (in->pressed & ACT_DOWN)
            sel = (sel + 1) % nmissions;
        if ((in->pressed & ACT_CONFIRM) && !locked(sel))
            return MENU_NEXT;
    }
    if (in->pressed & ACT_MENU)
        return MENU_BACK;
    return MENU_NONE;
}

const char *menu_selected_mission(void) {
    return nmissions > 0 ? ids[sel] : NULL;
}

void menu_select_draw(void) {
    int i;
    menu_backdrop(1);
    gfx_text_shadow(16, 12, "FREE FLIGHT", C_YELLOW, C_BLACK, 2);
    gfx_text(16, 26, "FLY ANY MISSION THE CAMPAIGN HAS OPENED", C_LGREY, 1);
    if (nmissions == 0)
        gfx_text(16, 40, "NO MISSIONS FOUND IN DATA/MISSIONS/INDEX.TXT", C_RED, 1);
    for (i = 0; i < nmissions; i++) {
        char buf[80];
        int lk = locked(i);
        u8 c = lk ? C_GREY : i == sel ? C_YELLOW : C_LGREY;
        MissionRecord *r = save_record(ids[i], 0);
        sprintf(buf, "%s %-6.15s %.40s", i == sel ? ">" : " ", ids[i], lk ? "LOCKED" : titles[i]);
        menu_upper(buf);
        gfx_text(20, 40 + i * 10, buf, c, 1);
        if (r && r->nscores) {
            sprintf(buf, "%d", r->scores[0].score);
            gfx_text(SCREEN_W - 20 - gfx_text_width(buf, 1), 40 + i * 10, buf, c, 1);
        }
    }
    gfx_text(16, SCREEN_H - 16, "UP/DOWN CHOOSE   ENTER = BRIEFING   ESC = BACK", C_WHITE, 1);
}

/* ---------------------------------------------------------------- briefing */

const char *menu_plane_choice(void) {
    return player_planes[plane_sel];
}

int menu_brief_tick(const InputState *in) {
    ticks++;
    if (in->pressed & (ACT_CONFIRM | ACT_BOMB))
        return MENU_NEXT;
    if (in->pressed & ACT_MENU)
        return MENU_BACK;
    return MENU_NONE;
}

/* ---------------------------------------------------------------- aircraft */

/* the aircraft dialog opens on the mission's own aircraft, so Enter
   takes the one the mission was planned for */
static int preferred_plane(void) {
    return MAX(0, player_plane_index(mission.plane));
}

void menu_aircraft_enter(void) {
    ticks = 0;
    plane_sel = preferred_plane();
}

int menu_aircraft_tick(const InputState *in) {
    ticks++;
    if (in->pressed & ACT_UP)
        plane_sel = (plane_sel + N_PLAYER_PLANES - 1) % N_PLAYER_PLANES;
    if (in->pressed & ACT_DOWN)
        plane_sel = (plane_sel + 1) % N_PLAYER_PLANES;
    if (in->pressed & (ACT_CONFIRM | ACT_BOMB))
        return MENU_NEXT;
    if (in->pressed & ACT_MENU)
        return MENU_BACK;
    return MENU_NONE;
}

void menu_aircraft_draw(void) {
    menu_brief_draw();
    hud_aircraft_dialog(plane_sel, preferred_plane(), SCREEN_H, NULL);
    gfx_fill_rect(0, SCREEN_H - 17, SCREEN_W, 17, C_BLACK);   /* the briefing's keys */
    gfx_text(12, SCREEN_H - 14, "UP/DOWN CHOOSE   ENTER = TAKE OFF   ESC = BRIEFING", C_YELLOW, 1);
}

/* the whole mission area squeezed into a strip */
static void map_strip(int x0, int y0, int w, int h) {
    int x, i, gmin = WORLD_H, gmax = 0;
    for (x = 0; x < w; x++) {
        int g = world_surface_y(x * world.w / w);
        gmin = MIN(gmin, g);
        gmax = MAX(gmax, g);
    }
    gmin -= 30;
    gmax = MAX(gmax, gmin + 40);
    gfx_fill_rect(x0, y0, w, h, PAL_SKY + 20);
    for (x = 0; x < w; x++) {
        int wx = x * world.w / w, gy = world_surface_y(wx), st = world_surface_type(wx);
        int sy = y0 + (gy - gmin) * (h - 2) / (gmax - gmin);
        u8 c = st == SURF_WATER ? PAL_WATER + 2 : st == SURF_RUNWAY ? PAL_RUNWAY + 1 :
               st == SURF_RAIL ? PAL_METAL + 5 : st == SURF_ROAD ? PAL_ROAD + 1 :
               st == SURF_WHEAT ? PAL_WHEAT + 3 : PAL_GRASS + 3;
        gfx_vline(x0 + x, MIN(sy, y0 + h - 1), y0 + h - 1, c);
    }
    for (i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &units[i];
        int sx = x0 + u->x * w / world.w, sy = y0 + (u->y - 3 - gmin) * (h - 2) / (gmax - gmin);
        u8 c;
        if (!u->active || !u->alive)
            continue;
        if (unit_types[u->type].kind == UK_GUN)
            c = C_YELLOW;
        else if (u->tag & UTAG_TARGET)
            c = C_RED;
        else
            continue;
        gfx_fill_rect(sx, sy - 1, 2, 2, c);
    }
    /* home */
    {
        int hx = x0 + (game.home_x0 + game.home_x1) / 2 * w / world.w;
        gfx_text(hx - 7, y0 + 2, "HOME", C_GREEN, 1);
    }
    gfx_rect(x0 - 1, y0 - 1, w + 2, h + 2, C_PANEL_HI);
}

static void objectives_list(int x, int y, int show_state) {
    int i;
    for (i = 0; i < mission.nobjectives; i++) {
        const Objective *o = &mission.objectives[i];
        const char *mark = "-";
        u8 c = C_WHITE;
        if (show_state) {
            if (o->state == OS_DONE || (o->type == OBJ_PROTECT && game.result != RESULT_FAILED)) {
                mark = "+";
                c = C_GREEN;
            } else if (o->state == OS_FAILED) {
                mark = "X";
                c = C_RED;
            } else {
                c = C_LGREY;
            }
        }
        gfx_text(x, y + i * 7, mark, c, 1);
        gfx_text(x + 8, y + i * 7, o->text, c, 1);
    }
}

void menu_brief_draw(void) {
    const PlaneDef *d = player.fl.def;
    char buf[96];
    int y;
    menu_backdrop(1);
    sprintf(buf, "%.40s", mission.title);
    menu_upper(buf);
    gfx_text_shadow(12, 9, buf, C_YELLOW, C_BLACK, 2);
    sprintf(buf, "%.30s", mission.date);
    menu_upper(buf);
    gfx_text(12, 24, buf, C_LGREY, 1);
    gfx_text(12, 32, d->name, C_WHITE, 1);
    hud_loadout(d, buf);
    gfx_text(12 + gfx_text_width(d->name, 1) + 8, 32, buf, C_LGREY, 1);
    if (mission.time_limit) {
        sprintf(buf, "TIME LIMIT %d:%02d", mission.time_limit / 60, mission.time_limit % 60);
        gfx_text(SCREEN_W - gfx_text_width(buf, 1) - 12, 24, buf, C_AMBER, 1);
    }

    map_strip(12, 42, SCREEN_W - 24, 26);

    gfx_text(12, 74, "OBJECTIVES", C_YELLOW, 1);
    objectives_list(16, 82, 0);
    y = 84 + mission.nobjectives * 7;
    menu_text_wrap(12, y, SCREEN_W - 24, SCREEN_H - 26, mission.briefing, C_WHITE);

    gfx_text(12, SCREEN_H - 14, "ENTER = CHOOSE AIRCRAFT   ESC = BACK   F1 = HELP", C_YELLOW, 1);
}

/* ---------------------------------------------------------------- debrief */

int menu_debrief_tick(const InputState *in) {
    ticks++;
    if (ticks > 10 && (in->pressed & (ACT_CONFIRM | ACT_BOMB | ACT_MENU)))
        return MENU_NEXT;
    if (in->pressed & ACT_RESTART)
        return MENU_RETRY;
    return MENU_NONE;
}

void menu_debrief_draw(void) {
    char buf[96];
    int won = game.result == RESULT_WON || game.result == RESULT_PARTIAL, y, acc;
    int secs = game.tick / TICK_HZ;
    menu_backdrop(1);
    gfx_text_shadow(12, 9, won ? "MISSION ACCOMPLISHED" : "MISSION FAILED", won ? C_GREEN : C_RED, C_BLACK, 2);
    gfx_text(12, 25, game.result_reason, C_YELLOW, 1);

    gfx_text(12, 38, "OBJECTIVES", C_YELLOW, 1);
    objectives_list(16, 46, 1);
    y = 50 + mission.nobjectives * 7;

    gfx_text(12, y, "SORTIE", C_YELLOW, 1);
    y += 8;
    sprintf(buf, "FLIGHT TIME          %d:%02d", secs / 60, secs % 60);
    gfx_text(16, y, buf, C_WHITE, 1);
    y += 7;
    sprintf(buf, "TARGETS DESTROYED    %d / %d", game.targets_total - units_alive_with_tag(UTAG_TARGET), game.targets_total);
    gfx_text(16, y, buf, C_WHITE, 1);
    y += 7;
    sprintf(buf, "ENEMY UNITS          %d", game.units_destroyed);
    gfx_text(16, y, buf, C_WHITE, 1);
    y += 7;
    sprintf(buf, "SOLDIERS             %d", game.soldiers_killed);
    gfx_text(16, y, buf, C_WHITE, 1);
    y += 7;
    if (game.fighters_killed) {
        sprintf(buf, "FIGHTERS SHOT DOWN   %d", game.fighters_killed);
        gfx_text(16, y, buf, C_WHITE, 1);
        y += 7;
    }
    if (game.escort_kills) {
        sprintf(buf, "BY YOUR ESCORT       %d", game.escort_kills);
        gfx_text(16, y, buf, C_LGREY, 1);
        y += 7;
    }
    acc = player.bombs_dropped ? game.bomb_hits * 100 / player.bombs_dropped : 0;
    sprintf(buf, "BOMBS                %d DROPPED, %d ON TARGET (%d%%)", player.bombs_dropped, game.bomb_hits, acc);
    gfx_text(16, y, buf, C_WHITE, 1);
    y += 7;
    sprintf(buf, "HITS TAKEN           %d", player.hits_taken);
    gfx_text(16, y, buf, C_WHITE, 1);
    y += 7;
    if (game.aircraft_lost) {
        sprintf(buf, "AIRCRAFT LOST        %d", game.aircraft_lost + (player.state == PS_DEAD));
        gfx_text(16, y, buf, C_RED, 1);
        y += 7;
    }
    y += 4;

    gfx_text(12, y, "SCORE", C_YELLOW, 1);
    y += 8;
    sprintf(buf, "DESTROYED            %d", player.score);
    gfx_text(16, y, buf, C_WHITE, 1);
    y += 7;
    sprintf(buf, "MISSION              %+d", game.bonus);
    gfx_text(16, y, buf, game.bonus >= 0 ? C_WHITE : C_RED, 1);
    y += 7;
    sprintf(buf, "TOTAL                %d", player.score + game.bonus);
    gfx_text(16, y, buf, C_YELLOW, 1);

    gfx_text(12, SCREEN_H - 14, "ENTER = CONTINUE   R = FLY AGAIN   V = WATCH THE REPLAY", C_YELLOW, 1);
}
