/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <string.h>
#include "keys.h"
#include "plat.h"
#include "config.h"

/* raylib key codes */
#define K_SPACE 32
#define K_ESCAPE 256
#define K_ENTER 257
#define K_RIGHT 262
#define K_LEFT 263
#define K_DOWN 264
#define K_UP 265
#define K_F1 290
#define K_F12 301
#define K_KP_0 320
#define K_LSHIFT 340
#define K_LCTRL 341

const Bindable bindable[N_BINDABLE] = {
    /* stick-like: down pulls the nose up, up pushes it down */
    { ACT_PULL,     "pull",     "PULL UP",          K_DOWN },
    { ACT_PUSH,     "push",     "PUSH",             K_UP },
    { ACT_FLIP,     "flip",     "ROLL OVER",        K_LEFT },
    { ACT_THR_UP,   "thr_up",   "THROTTLE UP",      'A' },
    { ACT_THR_DOWN, "thr_down", "THROTTLE DOWN",    'Z' },
    { ACT_FIRE,     "fire",     "GUNS",             K_SPACE },
    { ACT_BOMB,     "bomb",     "BOMB",             K_LCTRL },
    { ACT_BRAKES,   "brakes",   "DIVE / WHEEL BRAKES", 'B' },
    { ACT_AUTOPULL, "autopull", "AUTO PULL-OUT",    'C' },
    { ACT_PAUSE,    "pause",    "PAUSE",            'P' }
};

static const struct { int key; const char *name; } names[] = {
    /* words, not symbols: the save file treats ';' as a comment */
    { K_SPACE, "SPACE" }, { 39, "QUOTE" }, { 44, "COMMA" }, { 45, "MINUS" }, { 46, "PERIOD" },
    { 47, "SLASH" }, { 59, "SEMICOLON" }, { 61, "EQUALS" }, { 91, "LBRACKET" },
    { 92, "BACKSLASH" }, { 93, "RBRACKET" }, { 96, "GRAVE" },
    { K_ESCAPE, "ESC" }, { K_ENTER, "ENTER" }, { 258, "TAB" }, { 259, "BACKSPACE" },
    { 260, "INSERT" }, { 261, "DELETE" }, { K_RIGHT, "RIGHT" }, { K_LEFT, "LEFT" },
    { K_DOWN, "DOWN" }, { K_UP, "UP" }, { 266, "PAGE UP" }, { 267, "PAGE DOWN" },
    { 268, "HOME" }, { 269, "END" }, { 330, "KP PERIOD" }, { 331, "KP SLASH" }, { 332, "KP STAR" },
    { 333, "KP MINUS" }, { 334, "KP PLUS" }, { 335, "KP ENTER" }, { K_LSHIFT, "LEFT SHIFT" },
    { K_LCTRL, "LEFT CTRL" }, { 342, "LEFT ALT" }, { 344, "RIGHT SHIFT" },
    { 345, "RIGHT CTRL" }, { 346, "RIGHT ALT" }
};

const char *key_name(int key) {
    static char buf[8];
    int i;
    if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) {
        buf[0] = (char)key;
        buf[1] = 0;
        return buf;
    }
    if (key >= K_F1 && key <= K_F12) {
        sprintf(buf, "F%d", key - K_F1 + 1);
        return buf;
    }
    if (key >= K_KP_0 && key <= K_KP_0 + 9) {
        sprintf(buf, "KP %d", key - K_KP_0);
        return buf;
    }
    for (i = 0; i < ARRAY_LEN(names); i++)
        if (names[i].key == key)
            return names[i].name;
    return key ? "?" : "-";
}

int key_from_name(const char *name) {
    char want[16];
    int i;
    /* key_name() reuses one buffer: keep our own copy */
    strncpy(want, name, sizeof(want) - 1);
    want[sizeof(want) - 1] = 0;
    for (i = 0; i < 400; i++)
        if (key_allowed(i) && !strcmp(key_name(i), want))
            return i;
    return 0;
}

int key_allowed(int key) {
    if (key <= 0 || key == K_ESCAPE || (key >= K_F1 && key <= K_F12))
        return 0;
    return strcmp(key_name(key), "?") != 0;
}
