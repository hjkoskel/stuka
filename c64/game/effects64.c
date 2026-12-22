/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* effects64.c -- sets the effects up (effects64.h) */

#include "display.h"
#include "effects64.h"
#include "ground.h"
#include "mission64.h"
#include "overlay.h"
#include "view.h"

#define FRAMES_AT 0xF000u

#ifdef __CC65__
#pragma code-name (push, "START")
#pragma rodata-name (push, "START")
#endif
void fx_start(void) {
    u16 i;
#ifndef __CC65__                        /* the C64's are there: game/himem.s */
    for (i = 0; i < 512; ++i)
        disp_poke(FRAMES_AT + i, fx_frames[i]);
#endif
    for (i = 0; i < 32; ++i)
        disp_poke(FIELD_CHR + SMOKE_CHAR * 8 + i, fx_smoke[i]);
    for (i = 0; i < 128; ++i)
        disp_poke(FLAG_AT + i, fx_flag[i]);
    /* the pole stands 9 px beyond the runway (tools/mkmission.py checks it) */
    flag_x = (s16)M16(MF_HOME_X1) + 11 + 12;
    flag_y = ground_y((s16)M16(MF_HOME_X1) + 9) - 28 - 7 + 10;
    disp_poke(0xD025, 7);                   /* yellow, red */
    disp_poke(0xD026, 2);
    for (i = 0; i < N_FIRES; ++i)
        fr_life[i] = 0;
    for (i = 0; i < N_BOOMS; ++i)
        bo_age[i] = 0;
    fx_shaking = fx_busy = fx_burning = 0;
    ov_phase = 0;
    dust_start();
    ov_start();
}
#ifdef __CC65__
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif
