/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* ini.h -- minimal INI-style parser.
     [section]
     key = value      ; comment
     # comment                                                         */

#ifndef STUKA_INI_H
#define STUKA_INI_H

typedef void (*IniHandler)(void *user, const char *section, const char *key, const char *value);

/* Returns 1 on success, 0 if the file could not be read. */
int ini_load(const char *path, IniHandler handler, void *user);

/* Splits "a,b,c" into at most max integers. Returns the count. */
int ini_ints(const char *value, int *out, int max);

#endif
