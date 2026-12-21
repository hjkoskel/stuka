/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* keys.h -- names of the keys the player can bind, and the rebindable
   game actions. Key codes are raylib's (letters are ASCII). */

#ifndef STUKA_KEYS_H
#define STUKA_KEYS_H

#include "types.h"

#define N_BINDABLE 10

typedef struct {
    u32 act;                 /* ACT_* */
    const char *id;          /* save file key */
    const char *label;       /* options screen */
    int def;                 /* default key */
} Bindable;

extern const Bindable bindable[N_BINDABLE];

const char *key_name(int key);      /* "SPACE", "A", "KP 8"; "?" if unknown */
int  key_from_name(const char *name); /* 0 if unknown */
int  key_allowed(int key);          /* may the player bind it? (no Esc, F-keys) */

#endif
