/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* aa64.c -- finds the guns and their crews; what they do: game/aa.s, and
 * host/aa_host.c, its reference */

#include "aa64.h"
#include "men64.h"
#include "tables.h"
#include "units64.h"
#include "vehicles.h"

#ifdef __CC65__
#pragma code-name (push, "START")
#pragma rodata-name (push, "START")
#endif
void aa_start(void) {
    u8 u, k, i;
    gn_n = 0;
    opt_aa = 1;
    for (u = ve_n; u < un_n; ++u) {
        k = un_type[u] - GUN_FIRST;
        if (k > 2)
            continue;
        gn_unit[gn_n] = u;
        gn_kind[gn_n] = k;
        gn_x[gn_n] = UN_X(u) + (un_w[u] >> 1);
        gn_y[gn_n] = UN_Y(u) + un_h[u] - 1 - aa_mount[k];
        gn_aim[gn_n] = (un_flags[u] & UF_LEFT) ? 112 : 16;
        gn_cool[gn_n] = 0;
        gn_burst[gn_n] = aa_burst[k];
        gn_time[gn_n] = 8;
        for (i = 0; i < so_n && so_gun[i] != gn_n; ++i)
            ;
        gn_first[gn_n] = i;
        for (k = 0; i < so_n && so_gun[i] == gn_n; ++i)
            ++k;
        gn_crew[gn_n] = k;
        ++gn_n;
    }
}
#ifdef __CC65__
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif
