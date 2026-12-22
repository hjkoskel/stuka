/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * fight.h -- the same air fights in the PC's code (fight_pc.c) and in the
 * C64's (fight_c64.c). The Stuka flies straight on and cannot be destroyed;
 * its gunner is there or not. Prints per fight, as sums over FIGHTS fights:
 *   NAME shots hits damage downed lost
 * shots: rounds fired by Soviet fighters; hits, damage: at the Stuka;
 * downed: Soviet fighters shot down; lost: escorts.
 * tools/fightcheck.py compares them.
 */

#define FIGHTS 100
#define SECONDS 60

typedef struct { const char *name, *type; int n, gunner, escorts, alt, higher; } Fight;
static const Fight fights[] = {
    { "i16-gunner", "i16", 2, 1, 0, 300, 0 }, { "i16-alone", "i16", 2, 0, 0, 300, 0 },
    { "yak1-gunner", "yak1", 2, 1, 0, 300, 0 }, { "yak1-alone", "yak1", 2, 0, 0, 300, 0 },
    { "la5-gunner", "la5", 2, 1, 0, 300, 0 }, { "la5-alone", "la5", 2, 0, 0, 300, 0 },
    { "la5-escort", "la5", 2, 0, 2, 300, 0 }, { "yak1-escort", "yak1", 2, 0, 2, 300, 0 },
    { "yak1-3to2", "yak1", 3, 0, 2, 300, 0 },
    { "i16-high", "i16", 2, 1, 0, 700, 400 }, { "yak1-high", "yak1", 2, 1, 0, 700, 400 },
    { "la5-high", "la5", 2, 1, 0, 700, 400 }, { "yak1-highalone", "yak1", 2, 0, 0, 700, 400 },
    { "i16-below", "i16", 2, 1, 0, 300, 400 }, { "yak1-below", "yak1", 2, 1, 0, 300, 400 },
    { "la5-below", "la5", 2, 1, 0, 300, 400 }
};

/* each side: a new fight; 0: this mission has no such type */
static int  begin(const Fight *f, unsigned seed);
static void place(double x, double y, double vx);       /* px, px per PC tick */
static void step(void);
static long shots, hits, damage, downed, lost;
static long rear_shots, rear_damage;    /* the Stuka's gunner; damage to all fighters */
static double alive;                    /* PC ticks of living fighters */
static int wave_alt;                    /* px above the ground */
static double per_tick;                 /* PC ticks per tick */

/* two Il-2s against our units, the Stuka far away: units and Il-2s lost */
static int  units_left(void), il2_left(void);
static const Fight strike = { "il2-strike", "il2", 2, 0, 0, 160, 0 };

static void strikes(void) {
    long killed = 0, crashed = 0;
    int k, i;
    double t;
    for (k = 0; k < FIGHTS; k++) {
        wave_alt = 140 + k % 5 * 10;
        place(1300 + k % 10 * 30, 500, 0);
        if (!begin(&strike, 5000 + k * 77u))
            return;
        place(6000, 300, 0);
        i = units_left();
        for (t = 0; t < 2 * SECONDS * 30; t += per_tick) {
            step();
#ifdef TRACE
            if (!k && (int)(t / per_tick) % (int)(48 / per_tick + .5) == 0)
                trace(t);
#endif
        }
        killed += i - units_left();
        crashed += 2 - il2_left();
    }
    printf("%s %ld %ld 0 0 0\n", strike.name, killed, crashed);
}

static void fight(int ground) {
    int i, k;
    for (i = 0; i < (int)(sizeof(fights) / sizeof(*fights)); i++) {
        const Fight *f = &fights[i];
        shots = hits = damage = downed = lost = rear_shots = rear_damage = 0;
        alive = 0;
        for (k = 0; k < FIGHTS; k++) {
            double x = 1200 + k % 10 * 13, y = ground - 160 - f->higher - k * 37 % 240, v = 2200 / 1024.0, t;
            wave_alt = (f->alt + k * 53 % 160 - 80) & ~1;
            place(x, y, v);
            if (!begin(f, 1000 + k * 77u))
                break;
            for (t = 0; t < SECONDS * 30; t += per_tick) {
                place(x, y, v);
                step();
                x += v * per_tick;
            }
        }
        if (k == FIGHTS && f->gunner && !f->escorts)
            fprintf(stderr, "%-12s gunner: %.1f rounds, %.2f damage each; a fighter lives %.1f s\n", f->name,
                    (double)rear_shots / FIGHTS, (double)rear_damage / rear_shots, alive / 30 / FIGHTS / f->n);
        if (k == FIGHTS)
            printf("%s %ld %ld %ld %ld %ld\n", f->name, shots, hits, damage, downed, lost);
    }
}
