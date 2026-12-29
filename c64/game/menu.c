/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* menu.c -- see menu.h. Speed does not matter here, size does. */

#include "disk.h"
#include "fighters.h"
#include "display.h"
#include "game.h"
#include "hw.h"
#include "men64.h"
#include "menu.h"
#include "menu64.h"
#include "rules.h"
#include "save.h"
#include "text.h"

#define WHITE 1
#define RED 10
#define GREEN 13
#define YELLOW 7
#define GREY 15
#define DARK 11

/* the briefing (tools/mkmission.py), or another text, is loaded here */
#define TEXT 0xE000u
#define B(i) disp_peek(TEXT + (i))
#define BRIEF (TEXT + 6)        /* the first text of a briefing */
#define FOOT 24
#define TEXT_END 23

#define PRESS_BACK 0x20         /* RUN/STOP, behind the joystick's bits */

static u8 held;                 /* joystick directions and fire of the last tick */
static u16 chance;              /* ticks, for the random numbers */
static u16 after;               /* what follows the text just shown */
/* not inside a function: code and data share a segment, and cc65 would put
 * it where the function begins */
static char brief_name[8] = "b";
static const u8 best_colour[4] = { GREY, RED, YELLOW, GREEN };
static const char *const mark[3] = { "- ", "+ ", "X " };

/* ---- the joystick */

/* new presses in the next tick; SPACE and RETURN count as fire */
static u8 next_press(void) {
    u8 now, new;
    hw_wait_tick();
    tick_input();
    ++chance;
    now = in_bits | menu_keys();
    if ((in_keys & KEY_SPACE) || in_presses)
        now |= IN_FIRE;
    if (in_keys & KEY_STOP)
        now |= PRESS_BACK;
    new = now & (u8)~held;
    held = now;
    return new;
}

/* waits for one of these */
static u8 __fastcall__ wait_press(u8 which) {
    u8 p;
    do
        p = next_press() & which;
    while (!p);
    return p;
}

/* one up or down in a list of n */
static u8 __fastcall__ step(u8 p, u8 at, u8 n) {
    if (p & IN_UP)
        return at ? at - 1 : n - 1;
    if (p & IN_DOWN)
        return at + 1 < n ? at + 1 : 0;
    return at;
}

/* ---- screens */

static void __fastcall__ say(u8 colour, const char *s) {
    text_c = colour;
    text_puts(s);
}

static void __fastcall__ put(u8 colour, u16 at, const char *s) {
    text_at(at);
    say(colour, s);
}

static void __fastcall__ screen(const char *heading) {
    text_mode();
    put(YELLOW, AT(1, 0), heading);
}

static void __fastcall__ foot(const char *s) {
    text_at(AT(0, FOOT));
    text_clear(1);
    put(YELLOW, AT(1, FOOT), s);
    text_on();
}

static void __fastcall__ complain(const char *s) {
    foot(s);
    wait_press(IN_FIRE);
}

static void restart(void) {             /* after the disk */
    hw_init();
    hw_sync();
}

static u8 __fastcall__ load_text(const char *name) {
    u8 bad = disk_load(name);
    restart();
    if (bad)
        complain("CANNOT READ THE DISK - PRESS FIRE");
    return bad;
}

static u8 load_brief(void) {
    const char *id = mission_id[menu_mission];
    u8 i = 0;
    do {
        brief_name[i + 1] = load_mission[i + 1] = id[i] & 0x7F;       /* PETSCII */
    } while (id[i++]);
    load_mission[0] = 'm';
    return load_text(brief_name);
}

/* the lines from at on, page by page; returns what ends it: fire, or up or
 * RUN/STOP. The keys in others end it, too */
static u8 __fastcall__ pages(u8 top, u16 at, u8 others, const char *footer) {
    u16 more = at, first = at;
    u8 p = IN_DOWN, row;
    foot(footer);
    for (;;) {
        if (p & IN_DOWN) {
            at = disp_peek(more) == 1 ? first : more;
            more = at;
            text_row(top);
            text_clear(TEXT_END - top);
            text_c = WHITE;
            for (row = top; row < TEXT_END && disp_peek(more) != 1; ++row) {
                text_row(row);
                more = text_from(more);
            }
            text_c = YELLOW;
            text_at(AT(32, FOOT));
            text_puts(disp_peek(more) != 1 ? "DN: MORE" : at != first ? "DN: TOP " : "        ");
        }
        p = wait_press(others | IN_FIRE | IN_UP | IN_DOWN | PRESS_BACK);
        if (!(p & IN_DOWN))
            return p;
    }
}

/* what follows the lines from at on */
static u16 __fastcall__ behind(u16 at) {
    while (disp_peek(at) != 1)
        while (disp_peek(at++))
            ;
    return at + 1;
}

/* ---- the file */

static u8 __fastcall__ is_open(u8 i) {
    return !i || i == N_CAMPAIGN || (opt_flags & OPT_ALL) || sv.best[i - 1] >= BEST_PARTIAL;
}

static const char *__fastcall__ name_of(u8 i) {
    if (is_open(i))
        return mission_title[i];
    return "LOCKED";
}

static void read_save(void) {
    u8 i, bad = save_read();
    u16 k = 1;
    restart();
    if (bad || sv.version != SAVE_VERSION) {
        for (k = 0; k < (u16)sizeof(Save); ++k)
            ((u8 *)&sv)[k] = 0;
        sv.version = SAVE_VERSION;
        sv.name[0] = 'J';
        sv.name[1] = 'U';
        sv.name[2] = ' ';
    }
    if (menu_unsaved) {                 /* a protected disk: at least the progress */
        for (i = 0; i < N_CAMPAIGN; ++i, k <<= 1)
            if ((menu_unsaved & k) && sv.best[i] < BEST_PARTIAL)
                sv.best[i] = BEST_PARTIAL;
    } else {
        opt_flags = sv.flags;
    }
}

static void store(void) {
    u8 bad, i;
    u16 k = 1;
    foot("SAVING");
    sv.flags = opt_flags;
    bad = save_write();
    drive_start();
    restart();
    menu_unsaved = 0;
    if (bad) {
        menu_unsaved = 0x8000;
        for (i = 0; i < N_CAMPAIGN; ++i, k <<= 1)
            if (sv.best[i] >= BEST_PARTIAL)
                menu_unsaved |= k;
        complain("NOT SAVED: IS THE DISK PROTECTED?");
    }
}

/* ---- the results */

static void __fastcall__ line(u8 row, const char *what, u16 value) {
    text_row(row);
    say(GREY, what);
    text_c = WHITE;
    text_tab(20);
    text_num(value);
}

/* the initials at the end of a line */
static void initials(void) {
    u8 k = 0, i, p, c;
    do {
        text_at(AT(34, FOOT));
        for (i = 0; i < 3; ++i) {
            text_c = i == k ? YELLOW : WHITE;
            text_char(sv.name[i] == ' ' ? 0x2D : sv.name[i]);
        }
        p = wait_press(0xFF);
        c = sv.name[k];
        if (p & IN_UP)
            c = c == 'Z' ? ' ' : c == ' ' ? 'A' : c + 1;
        if (p & IN_DOWN)
            c = c == 'A' ? ' ' : c == ' ' ? 'Z' : c - 1;
        sv.name[k] = c;
        if ((p & IN_LEFT) && k)
            --k;
        if ((p & IN_FIRE) || ((p & IN_RIGHT) && k < 2))
            ++k;
    } while (k < 3);
}

/* where the scores of a mission begin */
static u8 __fastcall__ first(u8 mission) {
    u8 at = mission + mission;
    at += at;
    return at + mission;
}

static u16 __fastcall__ score(u8 at) {
    u16 v;
    ((u8 *)&v)[0] = sv.lo[at];
    ((u8 *)&v)[1] = sv.hi[at];
    return v;
}

static void __fastcall__ high_score(u16 total) {
    u8 at = first(menu_mission), end = at + SAVE_SCORES, i, w;
    while (at < end && total <= score(at))
        ++at;
    if (at == end)
        return;
    foot("A HIGH SCORE! YOUR INITIALS:");
    initials();
    for (i = end - 1; i > at; --i) {
        sv.lo[i] = sv.lo[i - 1];
        sv.hi[i] = sv.hi[i - 1];
    }
    sv.lo[at] = (u8)total;
    sv.hi[at] = total >> 8;
    at += at + at;
    end += end + end;
    w = at + 2;
    for (i = end - 1; i > w; --i)
        sv.who[i] = sv.who[i - 3];
    for (i = 0; i < 3; ++i, ++at)
        sv.who[at] = sv.name[i];
}

static void debriefing(void) {
    u8 i, row = 5, won = ms_result == RES_WON || ms_result == RES_PARTIAL, c, best;
    u16 at, k = g_tick / 25;
    s16 total = (s16)pl_score - 150 * pl_lost;

    screen(mission_title[menu_mission]);
    put(won ? GREEN : RED, AT(1, 2), won ? "MISSION ACCOMPLISHED" : "MISSION FAILED");
    put(YELLOW, AT(1, 4), "OBJECTIVES");
    if (load_brief())
        return;
    at = BRIEF;
    for (i = 0; i < 3; ++i)             /* title, date, map */
        while (disp_peek(at++))
            ;
    for (i = 0; i < B(1); ++i) {
        c = ms_goal[i];
        if (c == 1)
            total += 100;
        if (B(2 + i) == GOAL_PROTECT && ms_result != RES_FAILED)
            c = 1;                      /* it held until the end */
        text_row(row++);
        say(c == 1 ? GREEN : c ? RED : GREY, mark[c > 1 ? 2 : c]);
        at = text_from(at);
    }
    after = behind(at);
    if (ms_result == RES_WON)
        total += 150;
    ++row;
    for (c = 0; k >= 60; ++c)
        k -= 60;
    line(row++, "FLIGHT TIME", c);
    text_char(':');
    for (c = '0'; k >= 10; ++c)
        k -= 10;
    text_char(c);
    text_char('0' + (u8)k);
    line(row++, "TARGETS DESTROYED", tg_dead[0]);
    text_puts(" OF");
    text_num(tg_total[0]);
    line(row++, "ENEMY UNITS", ms_kills);
    line(row++, "FIGHTERS", fi_kills);
    line(row++, "SOLDIERS", pl_men);
    line(row++, "BOMBS DROPPED", pl_bombs);
    line(row++, "ON TARGET", pl_bomb_hits);
    if (pl_bombs) {
        for (k = c = i = 0; i < 100; ++i)
            for (k += pl_bomb_hits; k >= pl_bombs; ++c)
                k -= pl_bombs;
        text_num(c);
        text_char('%');
    }
    line(row++, "HITS TAKEN", pl_hits);
    line(row++, "AIRCRAFT LOST", pl_lost);
    ++row;
    if (total < 0)
        total = 0;
    line(row, "SCORE", total);

    /* the best result, once more in the memory that a flight leaves alone */
    best = ms_result == RES_WON ? BEST_WON : ms_result == RES_PARTIAL ? BEST_PARTIAL : BEST_FAILED;
    won = menu_mission == N_CAMPAIGN - 1 && best >= BEST_PARTIAL && sv.best[menu_mission] < BEST_PARTIAL;
    if (best > sv.best[menu_mission])
        sv.best[menu_mission] = best;
    text_on();
    high_score(total);
    store();
    complain("PRESS FIRE");
    if (won) {                          /* that was the last one */
        screen("THE CAMPAIGN IS OVER");
        pages(2, behind(after), 0, "PRESS FIRE");
    }
}

/* ---- choosing */

/* 0: back */
static u8 campaign(void) {
    u8 i, p, row, chapter;
    u16 total;
    if (sv.best[menu_mission] >= BEST_PARTIAL)
        for (menu_mission = 0; menu_mission < (u8)(N_CAMPAIGN - 1) && sv.best[menu_mission] >= BEST_PARTIAL; ++menu_mission)
            ;
    screen("CAMPAIGN");
    foot("UP, DOWN  FIRE: BRIEFING  LEFT: BACK");
    do {
        row = 2;
        chapter = 0;
        for (i = 0; i < N_MISSIONS; ++i) {
            text_row(row++);
            if (chapter < N_CHAPTERS && chapter_first[chapter] == i) {
                say(YELLOW, chapter_title[chapter++]);
                text_row(row++);
            }
            text_c = i == menu_mission ? WHITE : !is_open(i) ? DARK : best_colour[sv.best[i]];
            text_char(i == menu_mission ? '>' : ' ');
            if (i < N_CAMPAIGN)
                text_puts(mission_id[i]);
            text_tab(34);
            total = score(first(i));
            if (total)
                text_num(total);
            text_tab(7);
            text_puts(name_of(i));
        }
        p = wait_press(0xFF);
        menu_mission = step(p, menu_mission, N_MISSIONS);
        if (p & (IN_LEFT | PRESS_BACK))
            return 0;
    } while (!(p & IN_FIRE) || !is_open(menu_mission));
    return 1;
}

static void show_plane(void) {
    text_at(AT(0, 3));
    text_clear(2);
    put(WHITE, AT(1, 3), "<");
    put(WHITE, AT(3, 3), plane_name[load_plane]);
    put(WHITE, AT(18, 3), ">");
    put(GREY, AT(3, 4), plane_load[load_plane]);
}

/* 0: back to the list */
static u8 briefing(void) {
    u8 i, row = 8, p, c;
    u16 at;

    screen(mission_title[menu_mission]);
    text_on();
    if (load_brief())
        return 0;
    /* a chapter begins with its story */
    at = behind(BRIEF);
    if (disp_peek(at) != 1 && sv.best[menu_mission] < BEST_PARTIAL &&
        !(pages(2, at, 0, "FIRE: BRIEFING  UP: BACK") & IN_FIRE))
        return 0;

    screen(mission_title[menu_mission]);
    load_plane = B(0);
    at = BRIEF;
    while (disp_peek(at++))
        ;
    text_c = GREY;
    text_at(AT(1, 1));
    at = text_from(at);
    text_at(AT(1, 6));                  /* the map */
    for (i = 0; i < 38; ++i) {
        c = disp_peek(at++) & 0x3F;
        text_c = c == 0x2D ? DARK : c == 0x1F ? YELLOW : c ? RED : GREEN;
        text_char(c);
    }
    ++at;
    put(YELLOW, AT(1, 7), "OBJECTIVES");
    for (i = B(1); i; --i) {
        text_c = GREEN;
        text_row(row++);
        at = text_from(at);
    }
    do {
        show_plane();
        p = pages(row + 1, at, IN_LEFT | IN_RIGHT, "FIRE: FLY  <>: TYPE  UP: BACK");
        if (p & IN_LEFT)
            load_plane = load_plane ? load_plane - 1 : N_AIRCRAFT - 1;
        if (p & IN_RIGHT)
            load_plane = load_plane < (u8)(N_AIRCRAFT - 1) ? load_plane + 1 : 0;
        if (p & (IN_UP | PRESS_BACK))
            return 0;
    } while (!(p & IN_FIRE));
    load_aircraft[1] = '0' + load_plane / 10;
    load_aircraft[2] = '0' + load_plane % 10;
    ((u8 *)&g_seed)[0] = (u8)chance | 1;
    ((u8 *)&g_seed)[1] = (u8)chance;
    foot("LOADING");
    return 1;
}

/* ---- the second part of the menu (cfg/stuka64.cfg) */
#ifdef __CC65__
#pragma code-name (push, "MENU2")
#pragma rodata-name (push, "MENU2")
#pragma data-name (push, "MENU2")
#endif

static const char *const best_text[4] = { "NOT FLOWN YET", "FAILED", "AIRCRAFT LOST", "ACCOMPLISHED" };

static void __fastcall__ music(u8 tune) {
    music_start(opt_flags & OPT_SILENT ? TUNE_NONE : tune);
}

static void scores(void) {
    u8 k, at, p, i;
    u16 total;
    do {
        screen("HIGH SCORES");
        put(WHITE, AT(1, 3), name_of(menu_mission));
        k = sv.best[menu_mission];
        put(best_colour[k], AT(1, 5), best_text[k]);
        at = first(menu_mission);
        for (k = 0; k < SAVE_SCORES; ++k) {
            text_row(8 + k + k);
            text_c = GREY;
            text_char('1' + k);
            total = score(at);
            if (total) {
                text_tab(4);
                text_c = YELLOW;
                for (i = 0; i < 3; ++i)
                    text_char(sv.who[(u8)(at + at + at + i)]);
                text_c = WHITE;
                text_num(total);
            }
            ++at;
        }
        foot("UP, DOWN: MISSION  FIRE: BACK");
        p = wait_press(0xFF);
        menu_mission = step(p, menu_mission, N_MISSIONS);
    } while (!(p & (IN_FIRE | PRESS_BACK)));
}

#ifdef __CC65__
#pragma code-name (pop)
#pragma rodata-name (pop)
#pragma data-name (pop)
#endif

static const char *const option[5] = {
    "DIFFICULTY", "AUTOMATIC PULL-OUT", "AIMING AID AT TAKE-OFF", "ALL MISSIONS OPEN", "MUSIC"
};

static void options(void) {
    u8 k = 0, i, bit, p, chosen, was = opt_flags;
    screen("OPTIONS");
    foot("UP, DOWN  LEFT, RIGHT  FIRE: DONE");
    put(DARK, AT(1, 18), "EASY: FLAK AND FIGHTERS AIM WORSE,");
    put(DARK, AT(1, 19), "HITS DO LESS DAMAGE");
    do {
        for (i = 0, bit = 1; i < 5; ++i, bit <<= 1) {
            text_row(4 + i + i);
            say(i == k ? WHITE : GREY, option[i]);
            text_tab(30);
            if (!i)
                text_puts(opt_flags & OPT_EASY ? "EASY  " : "NORMAL");
            else        /* some bits are set for "off" */
                text_puts((opt_flags ^ (OPT_MANUAL | OPT_SILENT)) & bit ? "ON " : "OFF");
            if (i == k)
                chosen = bit;
        }
        p = wait_press(0xFF);
        k = step(p, k, 5);
        if (p & (IN_LEFT | IN_RIGHT))
            opt_flags ^= chosen;
    } while (!(p & (IN_FIRE | PRESS_BACK)));
    music(TUNE_MENU);
    if (opt_flags != was)
        store();
}

static const char *const title_item[4] = { "CAMPAIGN", "HIGH SCORES", "OPTIONS", "HOW TO FLY" };

static void title(void) {
    u8 k = 0, i, p;
    do {
        screen("");
        put(WHITE, AT(16, 3), "STUKA64");
        put(GREY, AT(11, 5), "JU 87 DIVE BOMBER");
        put(GREY, AT(8, 6), "EASTERN FRONT 1941-1944");
        put(DARK, AT(7, 20), "DESIGNED BY HENRI KOSKELA");
        put(DARK, AT(6, 21), "INSPIRED BY TRIPLANE TURMOIL");
        foot("UP, DOWN, FIRE");
        do {
            for (i = 0; i < 4; ++i) {
                text_row(10 + i + i);
                text_tab(14);
                say(i == k ? WHITE : GREY, title_item[i]);
            }
            p = wait_press(0xFF);
            k = step(p, k, 4);
        } while (!(p & IN_FIRE));
        if (k == 1)
            scores();
        if (k == 2)
            options();
        if (k == 3) {
            screen(title_item[3]);
            if (!load_text("help"))
                pages(2, TEXT, 0, "FIRE: BACK");
        }
    } while (k);
}

void __fastcall__ menu_main(u8 pal) {
    if (!pal) {
        screen("STUKA64 NEEDS A PAL C64");
        text_on();
        for (;;)
            ;
    }
    held = 0xFF;
    if (disk_fast == 0xFF)
        drive_start();
    read_save();
    if (menu_error) {
        screen("");
        complain("CANNOT READ THE DISK - PRESS FIRE");
        menu_error = menu_flown = 0;
    } else if (menu_flown) {
        menu_flown = 0;
        if (ms_result != RES_NONE) {    /* else it was given up */
            music(ms_result == RES_WON ? TUNE_WON : TUNE_LOST);
            debriefing();
        }
    } else {
        music(TUNE_MENU);
        title();
    }
    music(TUNE_MENU);
    for (;;) {
        while (!campaign())
            title();
        if (briefing())
            return;
    }
}
