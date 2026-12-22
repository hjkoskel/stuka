/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * gaunt.h -- a whole mission in the PC's code (gaunt_pc.c) and in the C64's
 * (gaunt_c64.c): an aircraft that cannot be destroyed and never shoots flies
 * from the home field to the other end and back, with the alarm given. All
 * guns, soldiers, fighters and waves are there. Prints per height:
 *   ALTITUDE hits damage fighters_met rams     (sums over RUNS runs)
 * rams: fighters that flew into it. Argument a: the same without its gunner,
 * as in a fighter; that is where they ram.
 * tools/gauntcheck.py compares them.
 */

#define RUNS 12

/* 1: without fighters, 2: without the guns and soldiers on the ground */
static int only;
static int alone;                       /* without the rear gunner */

static const int heights[3] = { 250, 700, 1500 };

static int  begin(unsigned seed);       /* the width of the world */
static void place(double x, double y, double vx, int speed);
static void step(void);
static long hits, damage, met, rams, shots, downed, alive;     /* the last three for a closer look */
static double per_tick;                 /* PC ticks per tick */

static void gauntlet(const char *mode) {
    int h, k, back;
    alone = mode && mode[0] == 'a';
    only = mode && !alone ? mode[0] == 'g' ? 1 : 2 : 0;
    for (h = 0; h < 3; h++) {
        long before = 0, way[2] = { 0, 0 };
        hits = damage = met = rams = shots = downed = alive = 0;
        for (k = 0; k < RUNS; k++) {
            int width = begin(1000 + k * 77u);
            double v = 2300 / 1024.0, x = 400 + k * 5;
            for (back = 0; back < 2; back++)
                for (; back ? x > 400 : x < width - 300; x += (back ? -v : v) * per_tick) {
                    place(x, 900 - heights[h], back ? -v : v, 2300);
                    step();
                    way[back] += damage - before;
                    before = damage;
                }
        }
        printf("%d %ld %ld %ld %ld\n", heights[h], hits, damage, met, rams);
        fprintf(stderr, "%d there %ld back %ld hits %ld; per flight: shots %ld, downed %.1f, fighter seconds %.0f\n", heights[h], way[0] / RUNS, way[1] / RUNS, hits / RUNS, shots / RUNS, (double)downed / RUNS, alive * per_tick / 30 / RUNS);
    }
}
