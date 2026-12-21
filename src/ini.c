/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "ini.h"

static char *trim(char *s) {
    char *e;
    while (*s && isspace((unsigned char)*s))
        s++;
    e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        *--e = 0;
    return s;
}

int ini_load(const char *path, IniHandler handler, void *user) {
    FILE *f = fopen(path, "r");
    char line[1024];
    char section[128];

    if (!f)
        return 0;
    section[0] = 0;
    while (fgets(line, sizeof(line), f)) {
        char *s = trim(line), *eq, *c;
        if (*s == 0 || *s == '#' || *s == ';')
            continue;
        if (*s == '[') {
            char *end = strchr(s, ']');
            if (end) {
                *end = 0;
                strncpy(section, trim(s + 1), sizeof(section) - 1);
                section[sizeof(section) - 1] = 0;
            }
            continue;
        }
        eq = strchr(s, '=');
        if (!eq)
            continue;
        *eq = 0;
        c = strchr(eq + 1, ';');
        if (c)
            *c = 0;
        handler(user, section, trim(s), trim(eq + 1));
    }
    fclose(f);
    return 1;
}

int ini_ints(const char *value, int *out, int max) {
    int n = 0;
    const char *p = value;
    while (*p && n < max) {
        char *end;
        long v = strtol(p, &end, 10);
        if (end == p) {
            p++;
            continue;
        }
        out[n++] = (int)v;
        p = end;
    }
    return n;
}
