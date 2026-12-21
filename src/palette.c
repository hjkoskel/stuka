/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <string.h>
#include "palette.h"

u8 master_pal[256][3];
u8 current_pal[256][3];
u8 material[256];

static void set(int i, int r, int g, int b) {
    master_pal[i][0] = (u8)CLAMP(r, 0, 255);
    master_pal[i][1] = (u8)CLAMP(g, 0, 255);
    master_pal[i][2] = (u8)CLAMP(b, 0, 255);
}

/* linear ramp of n colours from (r0,g0,b0) to (r1,g1,b1) */
static void ramp(int first, int n, int r0, int g0, int b0, int r1, int g1, int b1) {
    int i;
    for (i = 0; i < n; i++) {
        int d = n > 1 ? n - 1 : 1;
        set(first + i, r0 + (r1 - r0) * i / d, g0 + (g1 - g0) * i / d, b0 + (b1 - b0) * i / d);
    }
}

void palette_init(void);

/* Seasons recolour the landscape: 0 summer, 1 autumn, 2 winter.
   Materials stay the same, only the colours change. */
void palette_season(int season) {
    palette_init();                 /* undo an earlier season and light */
    switch (season) {
    case 1:
        ramp(PAL_GRASS, 8, 168, 146, 70, 86, 70, 34);
        ramp(PAL_TREE, 8, 176, 112, 40, 52, 44, 22);
        ramp(PAL_HILLS, 8, 150, 140, 126, 92, 88, 80);
        ramp(PAL_SKY, 16, 70, 82, 112, 120, 130, 150);
        ramp(PAL_SKY + 16, 16, 124, 134, 150, 196, 196, 192);
        break;
    case 2:
        ramp(PAL_GRASS, 8, 244, 246, 250, 168, 178, 194);
        ramp(PAL_TREE, 8, 70, 92, 80, 20, 32, 28);
        ramp(PAL_HILLS, 8, 200, 206, 214, 130, 140, 152);
        ramp(PAL_SKY, 16, 92, 104, 128, 150, 160, 178);
        ramp(PAL_SKY + 16, 16, 154, 164, 180, 214, 218, 224);
        break;
    case 3:
        /* the dry steppe in high summer: bleached grass, dusty haze */
        ramp(PAL_GRASS, 8, 168, 160, 84, 80, 80, 40);
        ramp(PAL_TREE, 8, 96, 110, 52, 34, 44, 24);
        ramp(PAL_HILLS, 8, 168, 160, 140, 116, 112, 96);
        ramp(PAL_SKY, 16, 64, 92, 140, 124, 150, 186);
        ramp(PAL_SKY + 16, 16, 132, 156, 192, 214, 206, 180);
        break;
    default:
        ramp(PAL_GRASS, 8, 128, 150, 64, 48, 74, 30);
        ramp(PAL_TREE, 8, 72, 104, 44, 22, 42, 20);
        ramp(PAL_HILLS, 8, 120, 146, 150, 70, 96, 96);
        ramp(PAL_SKY, 16, 36, 62, 128, 92, 128, 186);
        ramp(PAL_SKY + 16, 16, 98, 134, 190, 196, 210, 216);
        break;
    }
}

void palette_init(void) {
    int i;

    memset(master_pal, 0, sizeof(master_pal));

    /* UI */
    set(C_BLACK, 0, 0, 0);
    set(C_DGREY, 60, 60, 60);
    set(C_GREY, 120, 120, 120);
    set(C_LGREY, 180, 180, 180);
    set(C_WHITE, 250, 250, 240);
    set(C_RED, 220, 40, 30);
    set(C_AMBER, 240, 160, 30);
    set(C_GREEN, 80, 200, 70);
    set(C_PANEL, 34, 36, 30);
    set(C_PANEL_HI, 70, 74, 60);
    set(C_DRED, 110, 20, 15);
    set(C_YELLOW, 250, 220, 60);
    set(C_BLUE, 60, 90, 170);
    set(C_CYAN, 120, 210, 230);
    set(C_DGREEN, 30, 70, 30);

    /* sky: deep blue at the top of the world to hazy horizon */
    ramp(PAL_SKY, 16, 36, 62, 128, 92, 128, 186);
    ramp(PAL_SKY + 16, 16, 98, 134, 190, 196, 210, 216);

    ramp(PAL_CLOUD, 8, 255, 255, 252, 150, 158, 168);
    ramp(PAL_SMOKE, 8, 120, 118, 112, 22, 20, 20);

    ramp(PAL_GRASS, 8, 128, 150, 64, 48, 74, 30);
    ramp(PAL_SOIL, 8, 132, 104, 66, 82, 60, 38);
    ramp(PAL_DSOIL, 8, 76, 58, 40, 34, 28, 24);
    ramp(PAL_RUNWAY, 4, 150, 140, 110, 104, 96, 74);
    ramp(PAL_ROAD, 4, 142, 118, 84, 96, 78, 56);
    ramp(PAL_WATER, 8, 70, 104, 130, 40, 66, 96);
    ramp(PAL_HILLS, 8, 120, 146, 150, 70, 96, 96);
    ramp(PAL_TREE, 8, 72, 104, 44, 22, 42, 20);
    ramp(PAL_SCORCH, 8, 70, 56, 44, 20, 16, 14);

    /* Luftwaffe: RLM 70/71 splinter top, RLM 65 underside */
    set(PAL_LW + 0, 38, 50, 38);      /* RLM 70 black green */
    set(PAL_LW + 1, 58, 74, 50);      /* RLM 71 dark green */
    set(PAL_LW + 2, 136, 166, 186);   /* RLM 65 light blue */
    set(PAL_LW + 3, 176, 200, 214);   /* RLM 65 highlight */
    set(PAL_LW + 4, 150, 194, 214);   /* canopy glass */
    set(PAL_LW + 5, 30, 36, 30);      /* canopy frame */
    set(PAL_LW + 6, 226, 192, 40);    /* yellow theatre band */
    set(PAL_LW + 7, 240, 240, 236);   /* white */
    set(PAL_LW + 8, 14, 14, 14);      /* black */
    set(PAL_LW + 9, 160, 160, 160);   /* propeller blur */
    set(PAL_LW + 10, 110, 110, 106);  /* metal */
    set(PAL_LW + 11, 66, 72, 58);     /* bomb */
    set(PAL_LW + 12, 60, 52, 46);     /* exhaust stain */
    set(PAL_LW + 13, 84, 100, 70);    /* RLM 71 highlight */
    set(PAL_LW + 14, 200, 60, 40);    /* red (marker) */
    set(PAL_LW + 15, 100, 126, 146);  /* RLM 65 shadow */

    ramp(PAL_SOV, 8, 120, 124, 76, 50, 54, 30);
    ramp(PAL_WOOD, 8, 160, 120, 76, 70, 48, 30);
    ramp(PAL_CONCRETE, 8, 190, 186, 174, 86, 84, 80);
    ramp(PAL_REDS, 8, 230, 60, 40, 110, 24, 18);
    ramp(PAL_METAL, 8, 170, 170, 166, 60, 60, 60);
    ramp(PAL_WHEAT, 8, 236, 204, 104, 150, 112, 48);

    /* fire: white -> yellow -> orange -> red -> soot */
    ramp(PAL_FIRE, 6, 255, 255, 220, 255, 230, 90);
    ramp(PAL_FIRE + 6, 8, 255, 210, 70, 240, 110, 20);
    ramp(PAL_FIRE + 14, 8, 230, 100, 20, 150, 30, 10);
    ramp(PAL_FIRE + 22, 10, 120, 36, 16, 30, 24, 22);

    ramp(PAL_FLAK, 8, 60, 58, 54, 10, 10, 10);
    set(PAL_TRACER + 0, 255, 250, 180);
    set(PAL_TRACER + 1, 255, 200, 80);
    set(PAL_TRACER + 2, 255, 120, 60);
    set(PAL_TRACER + 3, 200, 255, 200);

    for (i = 0; i < 256; i++) {
        if (i == 0)
            material[i] = MAT_AIR;
        else if (i >= PAL_WATER && i < PAL_WATER + 8)
            material[i] = MAT_WATER;
        else if (i >= PAL_WHEAT && i < PAL_WHEAT + 8)
            material[i] = MAT_AIR;      /* shells and wheels pass through */
        else
            material[i] = MAT_SOLID;
    }

    memcpy(current_pal, master_pal, sizeof(master_pal));
}

/* scale a range of colours by Q8 factors */
static void grade(int first, int n, int rm, int gm, int bm) {
    int i;
    for (i = first; i < first + n; i++)
        set(i, master_pal[i][0] * rm >> 8, master_pal[i][1] * gm >> 8, master_pal[i][2] * bm >> 8);
}

/* The time of day grades the landscape: a low sun warms the horizon and
   darkens the ground. Fire, flak and tracers keep their own light. */
void palette_light(int light) {
    switch (light) {
    case LIGHT_DAWN:
        ramp(PAL_SKY, 16, 40, 48, 100, 150, 118, 150);
        ramp(PAL_SKY + 16, 16, 162, 124, 146, 244, 184, 124);
        grade(PAL_CLOUD, 8, 256, 222, 206);
        grade(PAL_SMOKE, 8, 236, 220, 220);
        grade(PAL_HILLS, 8, 196, 176, 196);
        grade(PAL_GRASS, PAL_HILLS - PAL_GRASS, 212, 196, 184);
        grade(PAL_TREE, PAL_FIRE - PAL_TREE, 212, 196, 184);
        break;
    case LIGHT_DUSK:
        ramp(PAL_SKY, 16, 28, 28, 66, 120, 74, 104);
        ramp(PAL_SKY + 16, 16, 140, 84, 104, 236, 128, 66);
        grade(PAL_CLOUD, 8, 236, 172, 160);
        grade(PAL_SMOKE, 8, 210, 190, 190);
        grade(PAL_HILLS, 8, 170, 130, 150);
        grade(PAL_GRASS, PAL_HILLS - PAL_GRASS, 176, 148, 146);
        grade(PAL_TREE, PAL_FIRE - PAL_TREE, 176, 148, 146);
        break;
    }
}

void palette_update(int tick, int blackout, int flash, int hurt) {
    int i, c, shift;

    memcpy(current_pal, master_pal, sizeof(master_pal));

    /* water shimmer: rotate the four surface shades (96..99) */
    shift = (tick / 6) & 3;
    for (i = 0; i < 4; i++)
        for (c = 0; c < 3; c++)
            current_pal[PAL_WATER + i][c] = master_pal[PAL_WATER + ((i + shift) & 3)][c];

    if (flash > 0) {
        flash = MIN(flash, 256);
        for (i = 1; i < 256; i++)
            for (c = 0; c < 3; c++)
                current_pal[i][c] = (u8)(current_pal[i][c] + ((255 - current_pal[i][c]) * flash >> 8));
    }

    if (hurt > 0) {
        /* hit: everything goes red for a moment */
        hurt = MIN(hurt, 160);
        for (i = 1; i < 256; i++) {
            current_pal[i][0] = (u8)(current_pal[i][0] + ((255 - current_pal[i][0]) * hurt >> 9));
            current_pal[i][1] = (u8)(current_pal[i][1] * (256 - hurt / 2) >> 8);
            current_pal[i][2] = (u8)(current_pal[i][2] * (256 - hurt / 2) >> 8);
        }
    }

    if (blackout > 0) {
        /* tunnel to dark grey: colour drains first, then light */
        int b = MIN(blackout, 256);
        for (i = 1; i < 256; i++) {
            int r = current_pal[i][0], g = current_pal[i][1], bl = current_pal[i][2];
            int grey = (r * 3 + g * 4 + bl) >> 3;
            int k = b * 2 > 256 ? 256 : b * 2;
            r = r + ((grey - r) * k >> 8);
            g = g + ((grey - g) * k >> 8);
            bl = bl + ((grey - bl) * k >> 8);
            current_pal[i][0] = (u8)(r * (256 - b) >> 8);
            current_pal[i][1] = (u8)(g * (256 - b) >> 8);
            current_pal[i][2] = (u8)(bl * (256 - b) >> 8);
        }
    }
}
