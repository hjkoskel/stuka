/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * flak.h -- the same passes over one gun, or over riflemen, in the PC's
 * code (flak_pc.c) and in the C64's (flak_c64.c). The aircraft flies along
 * a straight line and cannot be destroyed. Prints per pass and round fired:
 *   NAME rounds hits damage     (sums over PASSES passes)
 * tools/flakcheck.py compares them.
 */

#define PASSES 300

typedef struct { const char *name; int alt, speed, dive; } Pass;
static const Pass passes[] = {
    { "low60",    60, 2200, 0 }, { "low110",  110, 2200, 0 }, { "fast110", 110, 3000, 0 },
    { "mid200",  200, 2200, 0 }, { "mid250",  250, 2300, 0 }, { "high400", 400, 2200, 0 }, { "high700", 700, 2300, 0 }, { "dive80",  800, 3300, 80 },
    { "dive60",  800, 3000, 60 }
};
static const char *const weapons[4] = { "dshk", "k61", "k52", "rifles" };

/* each side: puts it up, moves it (px per PC tick), counts */
static int  only(int weapon);           /* its x; the others are gone. -1: none */
static void begin(unsigned seed);
static void place(double x, double y, double vx, double vy, int speed, int dive);
static void step(void);
static long rounds, hits, damage;
static double per_tick;                 /* PC ticks per tick */

static void fly(int ground) {
    int w, p, k;
    for (w = 0; w < 4; w++) {
        int x0 = only(w);
        for (p = 0; x0 >= 0 && p < (int)(sizeof(passes) / sizeof(*passes)); p++) {
            const Pass *f = &passes[p];
            double a = f->dive * 3.14159265 / 180, v = f->speed / 1024.0;
            double vx = v * cos(a), vy = v * sin(a), end;
            rounds = hits = damage = 0;
            for (k = 0; k < PASSES; k++) {
                double x, y;
                begin(1000 + k * 77u);
                y = ground - f->alt;
                if (f->dive) {
                    x = x0 + 30 - f->alt / tan(a);
                    end = (f->alt - 90) / vy;
                } else {
                    x = x0 - 800;
                    end = 1600 / vx;
                }
                x += (k % 10) * 3;
                for (; end > 0; end -= per_tick) {
                    place(x, y, vx, vy, f->speed, f->dive);
                    step();
                    x += vx * per_tick;
                    y += vy * per_tick;
                }
            }
            printf("%s-%s %ld %ld %ld\n", weapons[w], f->name, rounds, hits, damage);
        }
    }
}
