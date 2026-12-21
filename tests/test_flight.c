/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* test_flight.c -- headless checks of the math and the flight model.
   Run from the project directory: build/test_flight */

#include <stdio.h>
#include <string.h>
#include "../src/types.h"
#include "../src/config.h"
#include "../src/fixmath.h"
#include "../src/flight.h"
#include "../src/world.h"
#include "../src/palette.h"
#include "../src/sprite.h"
#include "../src/units.h"
#include "../src/effects.h"
#include "../src/infantry.h"
#include "../src/aa.h"
#include "../src/player.h"
#include "../src/game.h"
#include "../src/mission.h"
#include "../src/fighters.h"
#include "../src/gunner.h"
#include "../src/weapons.h"
#include "../src/save.h"
#include "../src/campaign.h"
#include "../src/keys.h"
#include "../src/gfx.h"

static int failures = 0, checks = 0;

#define CHECK(cond, msg) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

static void flat_world(void) {
    TerrainDef t;
    memset(&t, 0, sizeof(t));
    t.width = 4000;
    t.seed = 1;
    t.nkeys = 2;
    t.keys[0].x = 0;
    t.keys[0].y = 900;
    t.keys[1].x = 4000;
    t.keys[1].y = 900;
    t.nsegs = 1;
    t.segs[0].x0 = 0;
    t.segs[0].x1 = 4000;
    t.segs[0].type = SURF_RUNWAY;
    world_build(&t);
}

static void test_math(void) {
    CHECK(fx_sin(0) == 0, "sin 0");
    CHECK(fx_sin(ANG(90)) == Q14, "sin 90");
    CHECK(fx_cos(ANG(180)) == -Q14, "cos 180");
    CHECK(ABS(fx_sin(ANG(30)) - Q14 / 2) <= 2, "sin 30");
    CHECK(fx_atan2(0, 100) == 0, "atan2 right");
    CHECK(ABS(fx_atan2(100, 0) - ANG(90)) <= 1, "atan2 up");
    CHECK(ABS(fx_atan2(-100, -100) - ANG(225)) <= 64, "atan2 down-left");
    CHECK(ABS(fx_atan2(1000000, 1000000) - ANG(45)) <= 64, "atan2 large values");
    CHECK(fx_isqrt(144) == 12, "isqrt");
    CHECK(ABS(fx_dist(3000000, 4000000) - 5000000) < 5000, "dist large");
    CHECK(ang_diff(ANG(10), ANG(350)) == ANG(20), "ang_diff wrap");
}

static int fly(Flight *f, int ticks, int pitch, int *events_out) {
    int i, ev = 0;
    for (i = 0; i < ticks; i++) {
        ev |= flight_step(f, pitch, 0);
        if (ev & (FL_CRASH | FL_LANDED))
            break;
    }
    if (events_out)
        *events_out = ev;
    return i;
}

static void test_flight(void) {
    const PlaneDef *d = plane_def("ju87b2");
    Flight f;
    int ev, i;

    CHECK(d != NULL, "plane definition loads");
    if (!d)
        return;
    CHECK(!strcmp(d->centre_bomb, "SC500") && d->wing_count == 4, "loadout parsed");

    /* take-off */
    flight_init_ground(&f, d, 200, 0);
    f.throttle = 256;
    ev = 0;
    for (i = 0; i < 300 && !(ev & FL_TOOKOFF); i++)
        ev |= flight_step(&f, i > 60 ? 1 : 0, 0);
    CHECK(ev & FL_TOOKOFF, "takes off within 10 s");
    CHECK(!(ev & FL_CRASH), "take-off without crash");

    /* gentle approach lands */
    flight_init_air(&f, d, 1000, 900 - 7 - 14, ANG(357), 1300);
    f.throttle = 0;
    fly(&f, 400, 0, &ev);
    CHECK(ev & FL_LANDED, "gentle approach lands");
    CHECK(!(ev & FL_CRASH), "gentle approach does not crash");

    /* steep approach crashes */
    flight_init_air(&f, d, 1000, 900 - 60, ANG(330), 2400);
    fly(&f, 400, 0, &ev);
    CHECK(ev & FL_CRASH, "steep approach crashes");

    /* inverted contact crashes */
    flight_init_air(&f, d, 1000, 900 - 20, ANG(357), 1300);
    f.upside_down = 1;
    fly(&f, 400, 0, &ev);
    CHECK(ev & FL_CRASH, "inverted contact crashes");

    /* dive brakes hold the dive below the never-exceed speed */
    flight_init_air(&f, d, 1000, 100, ANG(270), 1500);
    f.brakes = 1;
    f.throttle = 0;
    f.extra_mass = 70;
    for (i = 0; i < 150; i++)
        flight_step(&f, 0, 0);
    CHECK(f.speed < d->vne, "brakes keep a vertical dive below vne");
    CHECK(f.speed > d->vne * 3 / 4, "the dive is still fast with brakes");

    flight_init_air(&f, d, 1000, 100, ANG(270), 1500);
    f.throttle = 0;
    f.extra_mass = 70;
    for (i = 0; i < 150; i++)
        flight_step(&f, 0, 0);
    CHECK(f.speed > d->vne, "without brakes the dive exceeds vne");

    /* hard pull at dive speed blacks the pilot out */
    flight_init_air(&f, d, 1000, 100, ANG(270), 3600);
    f.brakes = 1;
    {
        s32 max_g = 0;
        for (i = 0; i < 45; i++) {
            flight_step(&f, 1, 0);
            max_g = MAX(max_g, f.g_load);
        }
        CHECK(max_g > 5 * 256, "pull-out exceeds 5 g");
    }
    CHECK(f.blackout > 100, "sustained g causes blackout");

    /* the g the pilot feels: 1 g level, about 0 g in a straight dive,
       negative pushing over; only pulling (positive g) blacks out */
    flight_init_air(&f, d, 1000, 300, ANG(0), 2000);
    flight_step(&f, 0, 0);
    CHECK(ABS(f.g_load - 256) < 16, "1 g in level flight");
    flight_init_air(&f, d, 1000, 300, ANG(180), 2000);
    flight_step(&f, 0, 0);
    CHECK(f.upside_down && ABS(f.g_load - 256) < 16, "1 g in level flight to the left");
    flight_init_air(&f, d, 1000, 100, ANG(270), 3000);
    f.brakes = 1;
    {
        s32 max_g = -9999;
        for (i = 0; i < 60; i++) {
            flight_step(&f, 0, 0);
            max_g = MAX(max_g, f.g_load);
        }
        CHECK(max_g < 64 && f.blackout == 0, "a straight dive is nearly weightless, no blackout");
    }
    flight_init_air(&f, d, 1000, 300, ANG(0), 2200);
    {
        s32 min_g = 9999;
        for (i = 0; i < 20; i++) {
            flight_step(&f, -1, 0);
            min_g = MIN(min_g, f.g_load);
        }
        CHECK(min_g < -256 && f.blackout == 0, "pushing over is negative g, no blackout");
    }
    {
        char t[12];
        flight_g_text(t, -307);
        CHECK(!strcmp(t, "-1.2"), "negative g as text");
        flight_g_text(t, 256 * 4 + 77);
        CHECK(!strcmp(t, "4.3"), "g as text");
    }

    /* stall: very slow flight stalls and recovers by diving */
    flight_init_air(&f, d, 1000, 200, ANG(20), 600);
    f.throttle = 256;
    ev = flight_step(&f, 0, 0);
    CHECK(f.stalled, "slow flight stalls");
    for (i = 0; i < 120; i++)
        flight_step(&f, 0, 0);
    CHECK(!f.stalled, "stall recovers");

    /* dive angle helper */
    flight_init_air(&f, d, 1000, 200, ANG(280), 2000);
    CHECK(ABS(flight_dive_angle(&f) - 80) <= 1, "dive angle right");
    flight_init_air(&f, d, 1000, 200, ANG(260), 2000);
    CHECK(ABS(flight_dive_angle(&f) - 80) <= 1, "dive angle left");
    flight_init_air(&f, d, 1000, 200, ANG(15), 2000);
    CHECK(ABS(flight_dive_angle(&f) + 15) <= 1, "climb angle");
}

static int run_units(int ticks) {
    int i;
    for (i = 0; i < ticks; i++)
        units_tick();
    return i;
}

static void test_units(void) {
    int t34, truck, loco, car, x0;

    units_clear();
    CHECK(unit_type_find("t34") >= 0 && unit_type_find("loco") >= 0, "unit types loaded");

    /* T-34 facing left: thick front, thin rear */
    t34 = unit_spawn("t34", 1000, -1, SIDE_SOVIET, UTAG_TARGET);
    CHECK(t34 >= 0, "spawn t34");
    unit_hit(t34, 9, 1, TO_FX(10), 0);                 /* MG 17 into the front */
    CHECK(units[t34].hp == 200, "MG bounces off the T-34 front");
    unit_hit(t34, 9, 1, -TO_FX(10), 0);                /* MG 17 into the rear */
    CHECK(units[t34].hp == 200, "MG bounces off the T-34 rear");
    unit_hit(t34, 140, 4, TO_FX(10), 0);               /* BK 3.7 into the front */
    CHECK(units[t34].hp == 200, "BK 3.7 bounces off the T-34 front");
    unit_hit(t34, 140, 4, TO_FX(6), TO_FX(10));        /* BK 3.7 from above */
    CHECK(!units[t34].alive, "T-34 destroyed");

    /* soft targets take machine-gun fire, and blasts through top armour */
    truck = unit_spawn("truck", 1400, 1, SIDE_SOVIET, 0);
    unit_hit(truck, 9, 1, TO_FX(10), 0);
    CHECK(units[truck].hp == 40 - 9, "MG damages a truck");
    t34 = unit_spawn("t34", 1600, 1, SIDE_SOVIET, 0);
    unit_damage(t34, 100);
    CHECK(units[t34].hp == 200 - 50, "top armour halves T-34 blast damage");

    /* vehicles drive their route; a crater stops a one-way truck */
    units_clear();
    truck = unit_spawn("truck", 1000, 1, SIDE_SOVIET, 0);
    unit_route(truck, 900, 3000, ROUTE_ONEWAY);
    run_units(60);
    x0 = units[truck].x;
    CHECK(x0 > 1030, "truck drives");
    world_crater(x0 + 30, world_surface_y(x0 + 30), 12);
    run_units(120);
    CHECK(units[truck].alive && units[truck].x < x0 + 30, "crater stops the truck");
    CHECK(units[truck].moving == 0, "stopped truck is not moving");

    /* a patrolling truck turns back at the crater instead */
    unit_route(truck, 900, 3000, ROUTE_PATROL);
    run_units(30);
    CHECK(units[truck].dir < 0 && units[truck].x < x0, "patrol turns back at a crater");

    /* train cars stay coupled to the locomotive */
    units_clear();
    loco = unit_spawn("loco", 2000, 1, SIDE_SOVIET, 0);
    car = unit_spawn("boxcar", 1972, 1, SIDE_SOVIET, 0);
    unit_link(car, loco);
    unit_route(loco, 1500, 3500, ROUTE_PATROL);
    run_units(100);
    CHECK(units[loco].x > 2040, "locomotive drives");
    CHECK(units[loco].x - units[car].x == 28, "car follows the locomotive");
    unit_damage(loco, 1000);
    x0 = units[car].x;
    run_units(30);
    CHECK(units[car].x == x0, "train stops when the locomotive is destroyed");
    units_clear();
}

static void test_defences(void) {
    const PlaneDef *b2 = plane_def("ju87b2"), *g1 = plane_def("ju87g1");
    int gun, i, crew;

    /* AA aiming error grows with speed, dive angle and range */
    CHECK(aa_error(6, 200, 3600, 0) > aa_error(6, 200, 2000, 0), "AA error grows with speed");
    CHECK(aa_error(6, 200, 3000, 85) > 2 * aa_error(6, 200, 3000, 0), "steep dive spoils AA aim");
    CHECK(aa_error(6, 500, 3000, 0) > aa_error(6, 100, 3000, 0), "AA error grows with range");

    /* the hitbox turns with the aircraft */
    player_spawn_air(b2, 2000, 600, 0, 2000);
    CHECK(game_point_hits_player(TO_FX(2015), TO_FX(600)), "level: nose is hit");
    CHECK(!game_point_hits_player(TO_FX(2000), TO_FX(615)), "level: below the belly misses");
    player_spawn_air(b2, 2000, 600, ANG(270), 3000);    /* straight down */
    CHECK(game_point_hits_player(TO_FX(2000), TO_FX(615)), "vertical: nose is hit");
    CHECK(!game_point_hits_player(TO_FX(2015), TO_FX(600)), "vertical: beside it misses");

    /* a gun and its crew; a diving B-2 with the siren wailing above */
    units_clear();
    infantry_clear();
    gun = unit_spawn("dshk", 2000, -1, SIDE_SOVIET, 0);
    infantry_crew_gun(gun);
    crew = infantry_crew_ready(gun);
    CHECK(crew == unit_types[units[gun].type].crew, "crew at the gun");
    infantry_squad(2060, 5, 7);

    player_spawn_air(g1, 2000, 700, ANG(280), 3400);   /* G-1: no siren */
    for (i = 0; i < 60; i++)
        infantry_tick();
    CHECK(infantry_panicking() == 0, "no siren, no panic");

    player_spawn_air(b2, 2000, 700, ANG(280), 3400);
    player.siren = 256;
    for (i = 0; i < 60; i++)
        infantry_tick();
    CHECK(infantry_panicking() >= 6, "the siren panics most soldiers");
    CHECK(infantry_crew_ready(gun) < crew, "panicked crew leave the gun");

    /* panic wears off and the crew return */
    player_destroy(0);
    for (i = 0; i < 600; i++)
        infantry_tick();
    CHECK(infantry_panicking() == 0 && infantry_crew_ready(gun) == crew, "crew return to the gun");

    /* a blast kills close soldiers and scares the rest */
    for (i = 0; i < MAX_SOLDIERS; i++)
        if (soldiers[i].active && soldiers[i].role == ROLE_RIFLE && soldiers[i].state != SS_DEAD)
            break;
    infantry_blast(soldiers[i].x, soldiers[i].y - 3, 10);
    CHECK(infantry_alive() < 2 + 5 && infantry_alive() > 0, "blast kills nearby soldiers");
    CHECK(infantry_panicking() > 0, "blast scares the survivors");

    /* without its crew the gun is silent */
    for (i = 0; i < MAX_SOLDIERS; i++)
        if (soldiers[i].gun == gun)
            infantry_kill(i, 0);
    CHECK(infantry_crew_ready(gun) == 0, "crew killed");
    units_clear();
    infantry_clear();
}

static void kill_tag(u16 tag) {
    int i;
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && units[i].alive && (units[i].tag & tag))
            unit_damage(i, 100000);
}

static int first_with_tag(u16 tag) {
    int i;
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && units[i].alive && (units[i].tag & tag))
            return i;
    return -1;
}

static void test_missions(void) {
    char ids[MAX_MISSIONS][16], titles[MAX_MISSIONS][48];
    int n = mission_list(ids, titles, MAX_MISSIONS), i;
    u16 t;

    CHECK(n >= 4, "mission index lists the missions");
    for (i = 0; i < n; i++) {
        int ok = game_start(ids[i], NULL);
        CHECK(ok, "mission starts");
        if (!ok) {
            printf("  (mission %s)\n", ids[i]);
            continue;
        }
        CHECK(mission.nobjectives > 0 && game.targets_total > 0, "mission has objectives and targets");
        CHECK(mission.briefing[0] != 0, "mission has a briefing");
        game_end();
    }

    /* 1-01: objectives, then landing wins */
    CHECK(game_start("1-01", NULL), "start 1-01");
    kill_tag(mission_tag("fighters"));
    mission_tick();
    CHECK(mission.objectives[0].state == OS_DONE && mission.objectives[1].state == OS_PENDING, "one objective done");
    kill_tag(mission_tag("fuel"));
    player_spawn_air(player.fl.def, 3000, 600, 0, 2000);
    mission_tick();
    CHECK(mission_primary_done() && game.result == RESULT_NONE, "primary done, still flying");
    player_spawn_ground(player.fl.def, 300, 0);
    mission_tick();
    CHECK(game.result == RESULT_WON && game.bonus == 450, "landing at home wins the mission");
    game_end();

    /* ...or losing the aircraft afterwards is a partial success */
    CHECK(game_start("1-01", NULL), "restart 1-01");
    kill_tag(mission_tag("fighters"));
    kill_tag(mission_tag("fuel"));
    player_destroy(0);
    player.dead_timer = 60;
    mission_tick();
    CHECK(game.result == RESULT_PARTIAL && game.bonus == 200 - 150, "aircraft lost after the objectives");
    game_end();

    /* 2-01: the second locomotive only arrives later */
    CHECK(game_start("2-01", NULL), "start 2-01");
    t = mission_tag("loco");
    CHECK(mission_total_with_tag(t) == 1, "one locomotive at the start");
    kill_tag(t);
    mission_tick();
    CHECK(mission.objectives[0].state == OS_PENDING, "one of two locomotives is not enough");
    CHECK(mission_destroyed_with_tag(mission_tag("cars")) == 0, "the cars are tagged apart");
    game.tick = 75 * TICK_HZ;
    mission_tick();
    CHECK(mission_total_with_tag(t) == 2, "the second train arrives on time");
    kill_tag(t);
    mission_tick();
    CHECK(mission.objectives[0].state == OS_DONE, "both locomotives destroyed");
    game_end();

    /* 4-01: friendly fire and the stop line */
    CHECK(game_start("4-01", NULL), "start 4-01");
    CHECK(!strcmp(player.fl.def->id, "ju87g1"), "4-01 is flown in the G-1");
    kill_tag(mission_tag("ours"));
    mission_tick();
    CHECK(game.result == RESULT_FAILED && player.score < 0, "hitting our own bunker fails the mission");
    game_end();
    CHECK(game_start("4-01", "ju87b2"), "start 4-01 in a B-2");
    CHECK(!strcmp(player.fl.def->id, "ju87b2"), "aircraft override");
    i = first_with_tag(mission_tag("armour"));
    units[i].fx = TO_FX(1990);
    units[i].x = 1990;
    mission_tick();
    CHECK(game.result == RESULT_FAILED && !strcmp(game.result_reason, "STOP THE TANKS BEFORE OUR LINES"),
          "a tank across the line fails the mission");
    game_end();
}

static int first_i16(void) {
    int i;
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && unit_types[units[i].type].flies[0])
            return i;
    return -1;
}

static void test_air_war(void) {
    int i, j, n, px, py;
    s32 x, y;

    /* the rear gunner's field of fire */
    CHECK(game_start("range", NULL), "start range");
    player_spawn_air(player.fl.def, 1000, world_surface_y(1000) - 300, 0, 2200);
    px = 1000;
    py = world_surface_y(1000) - 300;
    CHECK(gunner_covers(TO_FX(px - 80), TO_FX(py - 30)), "gunner covers behind and above");
    CHECK(gunner_covers(TO_FX(px - 90), TO_FX(py)), "gunner covers straight behind");
    CHECK(!gunner_covers(TO_FX(px - 50), TO_FX(py + 50)), "blind spot below the tail");
    CHECK(!gunner_covers(TO_FX(px + 80), TO_FX(py - 10)), "gunner cannot fire forward");
    CHECK(!gunner_covers(TO_FX(px - 250), TO_FX(py - 20)), "out of range");
    flight_flip(&player.fl);
    for (i = 0; i < 20; i++)
        flight_step(&player.fl, 0, 0);
    px = FX_INT(player.fl.x);
    py = FX_INT(player.fl.y);
    CHECK(!gunner_covers(TO_FX(px - 80), TO_FX(py - 30)), "inverted: the old cone is blind");
    player.hp_gunner = 0;
    CHECK(gunner_bearing(TO_FX(px - 80), TO_FX(py + 30)) == 999, "a dead gunner covers nothing");
    game_end();

    /* a wave from a mission event */
    CHECK(game_start("range", NULL), "restart range");
    fighters_spawn_wave("la5 2 right 350");
    CHECK(fighters_alive() == 2, "wave of two");
    CHECK(fighters[0].fl.upside_down && !fighters[0].fl.on_ground, "the wave flies in from the right");
    fighter_hit(0, 100);
    CHECK(fighters[0].state == FS_FALLING && game.fighters_killed == 1 && fighters_alive() == 1,
          "a fighter shot down");
    CHECK(player.score == plane_def("la5")->points, "points for the kill");
    i = fighter_at(fighters[1].fl.x, fighters[1].fl.y, SIDE_SOVIET);
    CHECK(i == 1, "bullets find the fighter");
    fighters_enabled = 0;
    fighters_spawn_wave("i16 3 left 200");
    CHECK(fighters_alive() == 1, "no waves with the defences off");
    fighters_enabled = 1;
    game_end();

    /* 1-01: the alarm scrambles the parked I-16s one at a time */
    CHECK(game_start("1-01", NULL), "start 1-01");
    i = first_i16();
    CHECK(i >= 0 && fighters_runway_clear(units[i].x, units[i].dir), "runway clear before the raid");
    for (n = 0; n < 100; n++)
        fighters_tick();
    CHECK(fighters_alive() == 0, "no take-off without an alarm");
    mission_alarm();
    for (n = 0; n < 160; n++)
        fighters_tick();
    for (n = 0, j = -1, i = 0; n < MAX_FIGHTERS; n++)
        if (fighters[n].active) {
            j = n;
            i++;
        }
    CHECK(i == 1 && fighters[j].fl.on_ground, "first fighter scrambles after the alarm");
    CHECK(j >= 0 && fighters[j].unit >= 0 && units[fighters[j].unit].hidden && units[fighters[j].unit].alive,
          "its parked aircraft leaves the field");
    for (n = 0; n < 300 && fighters[j].fl.on_ground; n++)
        fighters_tick();
    CHECK(!fighters[j].fl.on_ground, "and it gets airborne");
    CHECK(mission_destroyed_with_tag(mission_tag("fighters")) == 0, "an airborne fighter is not yet a kill");
    i = fighters[j].unit;
    fighter_hit(j, 100);
    CHECK(!units[i].alive, "shooting it down destroys the target");
    CHECK(mission_destroyed_with_tag(mission_tag("fighters")) == 1, "and counts for the objective");
    for (n = 0; n < 250; n++)
        fighters_tick();
    for (n = 0, i = 0; n < MAX_FIGHTERS; n++)
        if (fighters[n].active && fighters[n].state != FS_FALLING)
            i++;
    CHECK(i == 1, "the next one follows");
    game_end();

    /* craters in the runway keep them on the ground */
    CHECK(game_start("1-01", NULL), "restart 1-01");
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && unit_types[units[i].type].flies[0]) {
            x = units[i].x + units[i].dir * 40;
            world_crater((int)x, world_surface_y((int)x), 8);
        }
    i = first_i16();
    CHECK(!fighters_runway_clear(units[i].x, units[i].dir), "a crater blocks the runway");
    mission_alarm();
    for (n = 0; n < 160 + 240 * 6; n++)
        fighters_tick();
    for (n = 0, j = 0; n < MAX_FIGHTERS; n++)
        j += fighters[n].active;
    CHECK(j == 0 && units[i].grounded && !units[i].hidden, "cratered runway: nobody takes off");
    game_end();

    /* 2-01: fighters arrive two and a half minutes in */
    CHECK(game_start("2-01", NULL), "start 2-01");
    game.tick = 150 * TICK_HZ;
    mission_tick();
    CHECK(fighters_alive() == 2, "2-01 fighter wave");
    game_end();
    (void)y;
}

static void test_tank_hunting(void) {
    Projectile p;
    int t34, kv, t70, su, u, ix, iy, pen, x, y, ammo;
    s32 speed;

    /* BK 3.7 penetration falls off with range; the MG 17 does not */
    memset(&p, 0, sizeof(p));
    p.pen = 6;
    CHECK(proj_penetration(&p) == 6, "BK 3.7 at the muzzle");
    p.age = PEN_FADE;
    CHECK(proj_penetration(&p) == 5, "BK 3.7 after a short flight");
    p.age = 200;
    CHECK(proj_penetration(&p) == PEN_MIN, "BK 3.7 at the end of its range");
    p.pen = 1;
    CHECK(proj_penetration(&p) == 1, "MG 17 keeps its penetration");

    CHECK(game_start("range", "ju87g1"), "start range in a G-1");
    units_clear();
    /* all facing left, towards a G-1 coming from the left */
    t34 = unit_spawn("t34", 1000, -1, SIDE_SOVIET, UTAG_TARGET);
    kv = unit_spawn("kv1", 1200, -1, SIDE_SOVIET, UTAG_TARGET);
    t70 = unit_spawn("t70", 1400, -1, SIDE_SOVIET, UTAG_TARGET);
    su = unit_spawn("su122", 1600, -1, SIDE_SOVIET, UTAG_TARGET);
    CHECK(t34 >= 0 && kv >= 0 && t70 >= 0 && su >= 0, "Kursk armour types load");

    CHECK(unit_face(t34, TO_FX(10), 0) == ARM_FRONT && unit_face(t34, -TO_FX(10), 0) == ARM_REAR &&
          unit_face(t34, TO_FX(4), TO_FX(10)) == ARM_TOP, "hit faces");
    CHECK(unit_hit(t34, 140, 5, TO_FX(10), 0) == UH_RICOCHET && units[t34].hp == 200,
          "a long-range shell glances off the T-34 front");
    CHECK(unit_hit(t34, 140, 6, TO_FX(10), 0) == UH_HIT && units[t34].hp == 60,
          "point blank, the T-34 front is pierced");
    CHECK(unit_hit(kv, 140, 6, TO_FX(10), 0) == UH_RICOCHET, "nothing pierces the KV-1 front");
    CHECK(unit_hit(kv, 140, 5, -TO_FX(10), 0) == UH_HIT, "the KV-1 rear is pierced");
    CHECK(unit_hit(kv, 140, 5, -TO_FX(10), 0) == UH_KILL, "and two hits kill it");
    CHECK(unit_hit(t70, 140, PEN_MIN, TO_FX(10), TO_FX(12)) == UH_KILL, "one hit on top kills a T-70");
    CHECK(unit_hit(su, 140, 4, -TO_FX(10), 0) == UH_KILL, "one hit in the rear kills an SU-122");

    /* the shot predictor used by the aiming aid */
    x = 1000;
    y = units[t34].y - 4;
    u = predict_shot(TO_FX(x - 60), TO_FX(y - 60), TO_FX(10), TO_FX(10), 16, 6, &ix, &iy, &pen);
    CHECK(u == t34, "predicted shell finds the tank");
    CHECK(pen == 6 - 1, "with its penetration at that range");
    u = predict_shot(TO_FX(x - 600), TO_FX(y - 200), TO_FX(10), 0, 16, 6, &ix, &iy, &pen);
    CHECK(u == -2, "out of range: the shell burns out in the air");
    u = predict_shot(TO_FX(800), TO_FX(world_surface_y(800) - 20), 0, TO_FX(6), 16, 6, &ix, &iy, &pen);
    CHECK(u == -1 && ABS(iy - world_surface_y(800)) <= 2, "into the ground");

    /* firing the cannon: recoil and one round */
    player_spawn_air(player.fl.def, 600, world_surface_y(600) - 200, 0, 2400);
    speed = player.fl.speed;
    ammo = player.gun_ammo;
    {
        InputState in;
        memset(&in, 0, sizeof(in));
        in.held = ACT_FIRE;
        player_tick(&in);
    }
    CHECK(player.gun_ammo == ammo - 1, "a BK 3.7 round fired");
    CHECK(player.fl.speed < speed - 60, "the recoil slows the aircraft");
    game_end();

    /* the Ju 87D-5's MG 151/20: pierces 4 close in, 3 further out */
    CHECK(game_start("range", "ju87d5"), "start range in a D-5");
    CHECK(player.gun_type == 2 && player.gun_ammo == 360, "two MG 151/20, 180 rounds each");
    units_clear();
    t34 = unit_spawn("t34", 1000, -1, SIDE_SOVIET, UTAG_TARGET);
    kv = unit_spawn("kv1", 1200, -1, SIDE_SOVIET, UTAG_TARGET);
    CHECK(unit_hit(t34, 22, 4, TO_FX(10), 0) == UH_RICOCHET && units[t34].hp == 200,
          "20 mm glances off the T-34 front");
    CHECK(unit_hit(t34, 22, PEN_MIN, -TO_FX(10), 0) == UH_RICOCHET, "and off its rear from afar");
    CHECK(unit_hit(t34, 22, 4, -TO_FX(10), 0) == UH_HIT && units[t34].hp == 200 - 33,
          "close behind, it pierces the T-34 rear");
    for (u = 0; u < 20 && units[t34].alive; u++)
        unit_hit(t34, 22, PEN_MIN, TO_FX(4), TO_FX(10));
    CHECK(!units[t34].alive && u == 6, "seven hits in all kill a T-34, the rest on its engine deck");
    CHECK(unit_hit(kv, 22, PEN_MIN, TO_FX(4), TO_FX(10)) == UH_RICOCHET, "the KV-1 deck stops it from afar");
    CHECK(unit_hit(kv, 22, 4, TO_FX(4), TO_FX(10)) == UH_HIT, "but not close in");
    CHECK(unit_hit(kv, 22, 4, -TO_FX(10), 0) == UH_RICOCHET, "nor does the KV-1 rear give way");
    player_spawn_air(player.fl.def, 600, world_surface_y(600) - 200, 0, 2400);
    ammo = player.gun_ammo;
    player.gun_cooldown = 0;            /* the G-1 above fired last */
    {
        InputState in;
        memset(&in, 0, sizeof(in));
        in.held = ACT_FIRE;
        player_tick(&in);
    }
    CHECK(player.gun_ammo == ammo - 2, "a 20 mm round fired");
    game_end();

    /* the Kursk terrain set */
    CHECK(game_start("4-01", NULL), "start 4-01");
    CHECK(mission.season == SEASON_STEPPE, "4-01 is on the steppe");
    for (x = 1500; x < 1800 && world_surface_type(x) != SURF_WHEAT; x++)
        ;
    CHECK(world_surface_type(x) == SURF_WHEAT, "a wheat field");
    CHECK(world.ground[x] < world.surface[x] && world_material(x, world.ground[x]) == MAT_AIR,
          "wheat stands above the ground and stops nothing");
    CHECK(world_surface_y(1910) > world_surface_y(1900) + 3, "a trench is dug");
    for (u = 0, ix = 0, iy = 0; u < MAX_UNITS; u++)
        if (units[u].active && !units[u].alive && !units[u].tag) {
            ix++;
            iy += unit_at(units[u].x, units[u].y - 2) >= 0;
        }
    CHECK(ix == 4 && iy == 0, "burnt-out wrecks are scenery");
    CHECK(game.targets_total == 7, "wrecks are not targets");
    game_end();
}

/* the Bf 109, Fw 190 and Me 262 */
static void test_fighters(void) {
    InputState in;
    int i, ammo, ammo2, hp;
    const PlaneDef *d;

    for (i = 0; i < N_PLAYER_PLANES; i++) {
        d = plane_def(player_planes[i]);
        CHECK(d && sprite_get(d->sprite), "every aircraft on the list is defined and drawn");
        CHECK(d && gun_type_find(d->gun_type) >= 0 && (!d->gun2_type[0] || gun_type_find(d->gun2_type) >= 0),
              "and has guns the game knows");
    }
    CHECK(player_plane_index("ju87b2") == 0 && player_plane_index("ju87g1") == 1 &&
          player_plane_index("ju87d5") == 2, "the Ju 87s head the list");
    CHECK(player_plane_index("me262a2") == N_PLAYER_PLANES - 1, "the Me 262 A-2a ends it");
    CHECK(plane_def("ju87b2")->ground_att == GROUND_ATT && plane_def("me262a1")->ground_att == 0,
          "the Me 262 stands level on its nose wheel");
    for (i = 0; i < N_PLAYER_PLANES; i++)
        CHECK(plane_def(player_planes[i])->engine[0], "every aircraft has an engine sound");
    CHECK(!strcmp(plane_def("me262a1")->engine, "jumo004"), "the Me 262 sounds like a jet");
    /* the jet against the fastest piston fighter, level flight */
    {
        Flight jet, k4;
        int t;
        flight_init_air(&jet, plane_def("me262a1"), 600, 400, 0, 1300);
        flight_init_air(&k4, plane_def("bf109k4"), 600, 400, 0, 1300);
        for (t = 0; t < 20; t++) {
            flight_step(&jet, 0, 0);
            flight_step(&k4, 0, 0);
        }
        CHECK(jet.speed < k4.speed, "slow, the propeller pulls harder than the jets");
        flight_init_air(&jet, plane_def("me262a1"), 600, 400, 0, 3600);
        flight_init_air(&k4, plane_def("bf109k4"), 600, 400, 0, 3600);
        for (t = 0; t < 20; t++) {
            flight_step(&jet, 0, 0);
            flight_step(&k4, 0, 0);
        }
        CHECK(jet.speed > k4.speed + 60, "past 600 km/h the jet pulls away");
        flight_init_air(&jet, plane_def("me262a1"), 600, 400, 0, 1300);
        for (t = 0; t < 75 && jet.speed < 3600; t++)
            flight_step(&jet, 0, 0);
        CHECK(jet.speed >= 3600, "the Me 262 reaches 600 km/h in two and a half seconds");
        for (t = 0; t < 900; t++)
            flight_step(&jet, 0, 0);
        CHECK(jet.speed / KMH_DIV > 840 && jet.speed / KMH_DIV < 900, "and tops out near 870 km/h");
    }

    /* Fw 190 A-8: four MG 151/20 and two MG 131 fire together */
    CHECK(game_start("range", "fw190a8"), "start range in an Fw 190 A-8");
    CHECK(player.gun_type == GUN_MG151 && player.gun_ammo == 800, "four MG 151/20, 200 rounds each");
    CHECK(player.gun2_type == GUN_MG131 && player.gun2_ammo == 950, "two MG 131, 475 rounds each");
    player_spawn_air(player.fl.def, 600, world_surface_y(600) - 200, 0, 3000);
    ammo = player.gun_ammo;
    ammo2 = player.gun2_ammo;
    memset(&in, 0, sizeof(in));
    in.held = ACT_FIRE;
    for (i = 0; i < 12; i++)
        player_tick(&in);
    CHECK(player.gun_ammo == ammo - 6, "three 20 mm rounds in 12 ticks");
    CHECK(player.gun2_ammo == ammo2 - 8, "four 13 mm rounds alongside");
    /* no dive brakes */
    memset(&in, 0, sizeof(in));
    in.pressed = ACT_BRAKES;
    player_tick(&in);
    CHECK(!player.fl.brakes, "a fighter has no dive brakes");
    game_end();

    /* Fw 190 F-8: the SC 500 drops off the rack even past the vertical */
    CHECK(game_start("range", "fw190f8"), "start range in an Fw 190 F-8");
    CHECK(player.centre_bomb >= 0 && player.wing_bombs == 4, "SC 500 and four SC 50");
    player_spawn_air(player.fl.def, 600, world_surface_y(600) - 300, ANG(-100), 3000);
    hp = player.hp_airframe;
    memset(&in, 0, sizeof(in));
    in.pressed = ACT_BOMB;
    player_tick(&in);
    CHECK(player.centre_bomb < 0 && player.hp_airframe == hp && player.crutch_bomb < 0,
          "no crutch, so no propeller to hit");
    game_end();

    /* Me 262 A-1a: four MK 108, one shot each every six ticks */
    CHECK(game_start("range", "me262a1"), "start range in an Me 262 A-1a");
    CHECK(player.gun_type == GUN_MK108 && player.gun_ammo == 360 && player.gun2_type < 0, "four MK 108");
    CHECK(player.fl.angle == 0, "level on the runway");
    player_spawn_air(player.fl.def, 600, world_surface_y(600) - 200, 0, 4000);
    ammo = player.gun_ammo;
    memset(&in, 0, sizeof(in));
    in.held = ACT_FIRE;
    for (i = 0; i < 12; i++)
        player_tick(&in);
    CHECK(player.gun_ammo == ammo - 2, "two 30 mm rounds in 12 ticks");
    CHECK(player_gun_types[GUN_MK108].damage > player_gun_types[GUN_MG151].damage * 2,
          "a 30 mm shell hits more than twice as hard");
    {
        const GunType *mk = &player_gun_types[GUN_MK108], *ff = &player_gun_types[GUN_MGFF];
        const GunType *hmg = &player_gun_types[GUN_MG131];
        int t34;
        units_clear();
        t34 = unit_spawn("t34", 1000, -1, SIDE_SOVIET, UTAG_TARGET);
        CHECK(unit_hit(t34, mk->damage, mk->pen, TO_FX(4), TO_FX(10)) == UH_HIT, "30 mm through a T-34 deck");
        CHECK(unit_hit(t34, mk->damage, mk->pen, TO_FX(10), 0) == UH_RICOCHET, "but not its front");
        CHECK(unit_hit(t34, ff->damage, ff->pen, TO_FX(4), TO_FX(10)) == UH_RICOCHET &&
              unit_hit(t34, hmg->damage, hmg->pen, TO_FX(4), TO_FX(10)) == UH_RICOCHET,
              "MG FF and MG 131 bounce off the deck");
    }
    game_end();
}

/* friendly units: the German escorts and the ground war at Cherkasskoye */
/* a fighter that took off from its airfield is a mission target: out of
   ammunition, or with the Stuka gone, it circles over its field instead of
   leaving the map, where its parked unit would stay alive for ever */
static void test_scramble_stays(void) {
    InputState in;
    int t, i, f = -1, home, far = 0;
    CHECK(game_start("1-01", NULL), "start 1-01");
    memset(&in, 0, sizeof(in));
    player_spawn_air(player.fl.def, 1500, world_surface_y(1500) - 300, 0, 2400);
    aa_enabled = 0;
    mission_alarm();
    for (t = 0; t < 2400; t++) {
        game_tick(&in);
        if (f < 0)
            for (i = 0; i < MAX_FIGHTERS; i++)
                if (fighters[i].active && fighters[i].unit >= 0 && !fighters[i].fl.on_ground) {
                    f = i;
                    fighters[i].ammo = 0;
                }
        if (f >= 0 && t > 900 && ABS(FX_INT(fighters[f].fl.x) - units[fighters[f].unit].x) > 400)
            far = 1;
    }
    aa_enabled = 1;
    CHECK(f >= 0, "an I-16 scrambles after the alarm");
    if (f < 0)
        return;
    home = fighters[f].unit;
    CHECK(fighters[f].active && fighters[f].state == FS_LEAVE, "out of ammunition it is still here");
    CHECK(!far, "circling over its airfield");
    CHECK(units[home].alive && units[home].hidden, "its parked unit waits to be shot down");
    fighter_hit_by(f, 500, OWNER_PLAYER);
    for (t = 0; t < 200; t++)
        game_tick(&in);
    CHECK(!units[home].alive, "shooting it down destroys the target");
}

/* the 1944 fighters and the Il-2 */
static void test_soviet_1944(void) {
    InputState in;
    const PlaneDef *la5 = plane_def("la5"), *la7 = plane_def("la7"), *yak3 = plane_def("yak3");
    const PlaneDef *il2 = plane_def("il2");
    int i, t, hp0, hp1, score, bombs_dropped = 0, kmh_la7, kmh_la5;
    s32 v;

    CHECK(la7 && yak3 && il2, "La-7, Yak-3 and Il-2 are defined");
    if (!la7 || !yak3 || !il2 || !la5)
        return;
    /* the top speeds, from thrust = drag */
    for (v = 0; v < la7->vprop && (la7->power / 64 * (la7->vprop - v) / la7->vprop * 64) > ((v * v) >> 8) * la7->cd >> 8; v += 4)
        ;
    kmh_la7 = v / 6;
    for (v = 0; v < la5->vprop && (la5->power / 64 * (la5->vprop - v) / la5->vprop * 64) > ((v * v) >> 8) * la5->cd >> 8; v += 4)
        ;
    kmh_la5 = v / 6;
    CHECK(kmh_la7 > kmh_la5 + 40, "the La-7 is clearly faster than the La-5");
    CHECK(kmh_la7 > 630 && kmh_la7 < 690, "La-7 about 660 km/h");
    CHECK(yak3->turn > la5->turn && yak3->turn > plane_def("yak1")->turn, "the Yak-3 out-turns the Yak-1 and La-5");
    CHECK(il2->tactic == TACTIC_GROUND && il2->wing_count == 4, "the Il-2 attacks the ground with four bombs");
    CHECK(il2->hp_airframe >= 3 * la5->hp_airframe / 2, "and is hard to bring down");

    /* the Il-2 goes for our Panzers, not for the player */
    CHECK(game_start("4-00", NULL), "start 4-00 for the Il-2");
    memset(&in, 0, sizeof(in));
    hp0 = 0;
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && units[i].alive && units[i].side == SIDE_GERMAN)
            hp0 += units[i].hp;
    i = fighter_spawn_air("il2", 3200, world_surface_y(3200) - 150, 1, FS_CHASE);
    CHECK(i >= 0 && fighters[i].state == FS_STRIKE && fighters[i].bombs == 4, "the Il-2 sets out to strike");
    score = player.score;
    for (t = 0; t < 900; t++) {
        game_tick(&in);
        if (fighters[i].bombs < 4)
            bombs_dropped = 4 - fighters[i].bombs;
    }
    hp1 = 0;
    for (t = 0; t < MAX_UNITS; t++)
        if (units[t].active && units[t].alive && units[t].side == SIDE_GERMAN)
            hp1 += units[t].hp;
    CHECK(bombs_dropped >= 2, "the Il-2 bombs our troops");
    CHECK(hp1 < hp0, "and damages them");
    CHECK(player.score == score, "what the Il-2 destroys costs the player nothing");
    CHECK(player.hp_airframe == player.fl.def->hp_airframe, "the Il-2 leaves the parked Stuka alone");

    /* its gunner shoots back at a Stuka on its tail */
    CHECK(game_start("range", NULL), "start the range");
    player_spawn_air(player.fl.def, 3000, world_surface_y(3000) - 300, 0, 2400);
    i = fighter_spawn_air("il2", 3090, world_surface_y(3090) - 300, 0, FS_LEAVE);
    hp0 = player.hp_airframe + player.hp_engine;
    for (t = 0; t < 60; t++)
        game_tick(&in);
    CHECK(player.hp_airframe + player.hp_engine < hp0, "the Il-2's rear gunner hits a pursuer");
    /* and shooting it down scores */
    score = player.score;
    fighter_hit_by(i, 500, OWNER_PLAYER);
    CHECK(player.score == score + il2->points, "points for the Il-2");
}

static void test_friendly(void) {
    InputState in;
    int i, t, german, pak, before, esc;
    u16 panzers;

    /* the escort joins once the player is in the air */
    CHECK(game_start("4-00", NULL), "start 4-00");
    CHECK(!strcmp(mission.escort, "bf109g6 2"), "two Bf 109 G-6 as escort");
    memset(&in, 0, sizeof(in));
    game_tick(&in);
    CHECK(escorts_alive() == 0, "no escort while on the runway");
    player_spawn_air(player.fl.def, 1500, world_surface_y(1500) - 200, 0, 2400);
    game_tick(&in);
    CHECK(escorts_alive() == 2, "the escort joins in the air");
    for (i = 0, esc = -1; i < MAX_FIGHTERS; i++)
        if (fighters[i].active && fighters[i].side == SIDE_GERMAN && esc < 0)
            esc = i;
    CHECK(esc >= 0 && fighters[esc].state == FS_ESCORT, "and flies in formation");
    for (t = 0; t < 300; t++)
        game_tick(&in);
    CHECK(fx_dist(FX_INT(fighters[esc].fl.x - player.fl.x), FX_INT(fighters[esc].fl.y - player.fl.y)) < 160,
          "the escort keeps up with the player");
    CHECK(fighters[esc].fl.y < player.fl.y, "above the player");
    /* the escorts take on Soviet fighters; the player's guns, the rear
       gunner and the enemy's fire treat them as they should */
    i = fighter_spawn_air("la5", FX_INT(player.fl.x) + 200, FX_INT(player.fl.y), 1, FS_CHASE);
    for (t = 0; t < 40; t++)
        game_tick(&in);
    CHECK(fighters[esc].state == FS_CHASE || fighters[esc].state == FS_EXTEND, "the escort engages a La-5");
    CHECK(fighter_at(fighters[esc].fl.x, fighters[esc].fl.y, SIDE_SOVIET) < 0 &&
          fighter_at(fighters[esc].fl.x, fighters[esc].fl.y, SIDE_GERMAN) == esc,
          "an escort is not a target for the player's guns");
    before = player.score;
    fighters[i].hp = 1;
    fighter_hit_by(i, 5, OWNER_ESCORT);
    CHECK(fighters[i].state == FS_FALLING && game.escort_kills == 1 && player.score == before,
          "an escort's kill scores nothing for the player");
    fighter_hit_by(esc, 1000, OWNER_ENEMY);
    CHECK(fighters[esc].state == FS_FALLING && escorts_alive() == 1, "an escort can be shot down");
    game_end();

    /* the Pakfront: without the player, the Panzers lose too many tanks */
    fighters_enabled = 0;
    CHECK(game_start("4-00", NULL), "start 4-00 again");
    panzers = mission_tag("panzers");
    memset(&in, 0, sizeof(in));
    for (t = 0; t < 12000; t++)
        game_tick(&in);
    german = units_alive_with_tag(panzers);
    pak = units_alive_with_tag(mission_tag("pak"));
    CHECK(german == 3, "unaided, the Pakfront knocks out two of our five tanks");
    CHECK(pak == 0, "but our tanks still silence the guns in the end");
    CHECK(player.score == 0 && game.units_destroyed == 0, "the ground war scores nothing for the player");
    game_end();

    /* with the guns bombed early, the Panzers come through */
    CHECK(game_start("4-00", NULL), "start 4-00 a third time");
    for (t = 0; t < 600; t++)
        game_tick(&in);
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && units[i].alive && !strcmp(unit_types[units[i].type].id, "zis3") &&
            units[i].x < 3850)
            unit_damage(i, 500);
    for (t = 0; t < 11400; t++)
        game_tick(&in);
    CHECK(units_alive_with_tag(panzers) >= 4, "with six of the eight guns gone early, four tanks or more survive");
    /* our tanks: bombing them costs points */
    for (i = 0; i < MAX_UNITS && !(units[i].active && units[i].alive && (units[i].tag & panzers)); i++)
        ;
    before = player.score;
    unit_damage(i, 2000);
    CHECK(!units[i].alive && player.score < before, "destroying our own tank is friendly fire");
    game_end();
    fighters_enabled = 1;
}

static void test_campaign(void) {
    int i, ok;
    MissionRecord *r;
    char ids[MAX_MISSIONS][16], titles[MAX_MISSIONS][48];
    int n = mission_list(ids, titles, MAX_MISSIONS);

    /* key names survive the save file */
    CHECK(!strcmp(key_name('A'), "A") && key_from_name("SPACE") == 32 && key_from_name("LEFT CTRL") == 341,
          "key names");
    CHECK(!key_allowed(256) && !key_allowed(290) && key_allowed('Q'), "Esc and F-keys cannot be bound");
    for (i = 0, ok = 1; i < N_BINDABLE; i++)
        ok &= key_from_name(key_name(bindable[i].def)) == bindable[i].def;
    CHECK(ok, "default bindings have names");

    /* high-score tables */
    save_defaults();
    CHECK(save_score_rank("1-01", 100) == 0 && save_score_rank("1-01", 0) == -1, "first score ranks first");
    save_add_score("1-01", 300, "AAA");
    save_add_score("1-01", 500, "BBB");
    save_add_score("1-01", 100, "CCC");
    save_add_score("1-01", 400, "DDD");
    save_add_score("1-01", 200, "EEE");
    r = save_record("1-01", 0);
    CHECK(r && r->nscores == 5 && r->scores[0].score == 500 && r->scores[4].score == 100, "scores in order");
    CHECK(save_score_rank("1-01", 50) == -1 && save_score_rank("1-01", 450) == 1, "ranks");
    save_add_score("1-01", 450, "F G");
    CHECK(r->nscores == 5 && r->scores[1].score == 450 && r->scores[4].score == 200, "a new score pushes one out");
    save_result("1-01", RESULT_FAILED);
    save_result("1-01", RESULT_WON);
    save_result("1-01", RESULT_PARTIAL);
    CHECK(save_best("1-01") == BEST_WON, "the best result is kept");

    /* the save file round trip */
    save.settings.difficulty = DIFF_EASY;
    save.settings.keys[5] = 'Q';
    save.settings.volume = 128;
    strcpy(save.settings.name, "K L");
    save.settings.display = DISPLAY_FULL;
    save.settings.ui_scale = 4;
    save_set_path("build/test_save.sav");
    CHECK(save_store(), "save file written");
    save_defaults();
    CHECK(save_load(), "save file read");
    r = save_record("1-01", 0);
    CHECK(save.settings.difficulty == DIFF_EASY && save.settings.keys[5] == 'Q' && save.settings.volume == 128 &&
          !strcmp(save.settings.name, "K L") && save.settings.display == DISPLAY_FULL && save.settings.ui_scale == 4,
          "settings survive the save file");
    CHECK(r && r->best == BEST_WON && r->nscores == 5 && r->scores[1].score == 450 &&
          !strcmp(r->scores[1].name, "F G"), "records survive the save file");
    save_set_path(NULL);
    remove("build/test_save.sav");

    /* the campaign */
    save_defaults();
    CHECK(campaign_load(), "campaign loads");
    CHECK(campaign.nchapters == 6 && campaign.nmissions == 13, "six chapters, thirteen missions");
    for (i = 0, ok = 1; i < campaign.nmissions; i++) {
        int k, found = 0;
        for (k = 0; k < n; k++)
            found |= !strcmp(ids[k], campaign.ids[i]);
        ok &= found && strcmp(campaign.titles[i], campaign.ids[i]) != 0;
    }
    CHECK(ok, "every campaign mission is in the index, with a title");
    CHECK(campaign.ch[0].intro[0] && campaign.ending[0], "intro and ending texts");
    CHECK(campaign_unlocked(0) && !campaign_unlocked(1) && campaign_next() == 0, "only training is open at first");
    save_result(campaign.ids[0], RESULT_FAILED);
    CHECK(!campaign_unlocked(1), "a failed mission opens nothing");
    save_result(campaign.ids[0], RESULT_WON);
    CHECK(campaign_unlocked(1) && !campaign_unlocked(2) && campaign_next() == 1, "winning opens the next");
    save_result(campaign.ids[1], RESULT_PARTIAL);
    CHECK(campaign_unlocked(2), "losing the aircraft after the objectives also opens it");
    for (i = 0; i < campaign.nmissions - 1; i++)
        save_result(campaign.ids[i], RESULT_WON);
    CHECK(!campaign_complete() && campaign_next() == campaign.nmissions - 1, "one mission left");
    save_result(campaign.ids[campaign.nmissions - 1], RESULT_WON);
    CHECK(campaign_complete() && campaign_next() == -1, "campaign complete");
    CHECK(campaign.chapter_of[campaign_index("4-02")] == 4 && campaign_index("range") == -1, "chapters");
    save_defaults();

    /* barges keep to the river */
    CHECK(game_start("3-02", NULL), "start 3-02");
    for (i = 0; i < MAX_UNITS && !(units[i].active && unit_types[units[i].type].naval); i++)
        ;
    CHECK(i < MAX_UNITS && world_surface_type(units[i].x) == SURF_WATER, "a barge on the Volga");
    {
        int x0 = units[i].x, t;
        for (t = 0; t < 30 * 60; t++)
            units_tick();
        CHECK(units[i].x < x0 && units[i].x >= 2660 - 2 && world_surface_type(units[i].x) == SURF_WATER,
              "it crosses and stays on the water");
    }
    game_end();
}

static void test_display(void) {
    int changed;

    /* retro: one 320x200 buffer for everything */
    gfx_layout(0, 1920, 1080, 0, 1);
    CHECK(!gfx_fullres() && g_fb_w == 320 && g_fb_h == 200 && VIEW_W == 320 && VIEW_H == 184 &&
          UI_W == 320 && UI_H == 200 && g_ui_scale == 1, "retro layout");

    /* full resolution: the world 1:1, the UI at 3x on a 1080p window */
    changed = gfx_layout(1, 1920, 1080, 0, 1);
    CHECK(changed && gfx_fullres() && g_fb_w == 1920 && g_fb_h == 1080, "full resolution frame");
    CHECK(g_ui_scale == 3 && UI_W == 640 && UI_H == 360 && VIEW_W == 1920 && VIEW_H == (360 - HUD_H) * 3,
          "UI layer and view at 1080p");
    CHECK(!gfx_layout(1, 1920, 1080, 0, 1), "same size: no change");
    CHECK(gfx_ui_auto_scale(3840, 2160) == 6 && gfx_ui_auto_scale(2560, 1440) == 4 &&
          gfx_ui_auto_scale(1280, 720) == 2 && gfx_ui_auto_scale(320, 200) == 1, "automatic UI scale");
    gfx_layout(1, 1920, 1080, 5, 1);
    CHECK(g_ui_scale == 5 && UI_W == 384 && UI_H == 216, "chosen UI scale");
    gfx_layout(1, 700, 420, 8, 1);
    CHECK(g_ui_scale == 2, "UI scale limited to what fits 320x200");
    gfx_layout(1, 1001, 601, 3, 1);
    CHECK(UI_W == 334 && UI_H == 201 && VIEW_H <= 601, "UI layer covers an odd size");

    /* composing: UI pixels become 3x3 blocks; index 0 lets the world show */
    gfx_layout(1, 1920, 1080, 3, 1);
    gfx_clear(C_BLUE);
    gfx_target_ui();
    CHECK(g_fb_w == 640 && g_fb[0] == 0 && g_fb[640 * 360 - 1] == 0, "UI layer starts transparent");
    gfx_pixel(10, 20, C_RED);
    gfx_compose();
    CHECK(g_fb_w == 1920 && g_fb[60 * 1920 + 30] == C_RED && g_fb[62 * 1920 + 32] == C_RED &&
          g_fb[63 * 1920 + 33] == C_BLUE && g_fb[59 * 1920 + 30] == C_BLUE, "UI scaled over the world");
    CHECK(gfx_to_ui(7) == 2 && gfx_to_ui(-1) == -1 && gfx_to_ui(-3) == -1 && gfx_to_ui(-4) == -2, "frame to UI pixels");

    gfx_layout(0, 320, 200, 0, 1);
    CHECK(g_fb_w == 320 && VIEW_H == 184, "back to retro");

    /* zoomed out: the world is drawn at 640x368 and reduced 2:1, but the
       frame the window shows stays 320x200 (a repeated frame between two
       ticks is presented at that size: at the world's it would be black) */
    CHECK(gfx_layout(0, 320, 200, 0, 2) && gfx_zoom() == 2, "retro view zooms out");
    CHECK(VIEW_W == 640 && VIEW_H == 368 && g_fb_w == 640 && g_ui_scale == 2, "the world target is 640x368");
    CHECK(gfx_frame_w() == 320 && gfx_frame_h() == 200, "the frame stays 320x200");
    gfx_clear(C_BLUE);
    gfx_fill_rect(100, 100, 2, 2, C_RED);       /* a 2x2 block survives as one pixel */
    gfx_pixel(300, 100, C_RED);                 /* a lone pixel loses the vote */
    gfx_target_ui();
    CHECK(g_fb_w == 320 && g_fb[50 * 320 + 50] == C_RED && g_fb[50 * 320 + 150] == C_BLUE, "reduced 2:1");
    gfx_compose();
    CHECK(g_fb_w == 320 && g_fb_h == 200, "composed: the 320x200 frame is selected");
    CHECK(gfx_layout(1, 1920, 1080, 0, 2) && gfx_zoom() == 1, "no zoom at full resolution");
    gfx_layout(0, 320, 200, 0, 1);
    CHECK(gfx_zoom() == 1 && g_fb_w == 320 && VIEW_H == 184, "zoomed back in");
}

int main(void) {
    save_defaults();
    if (!game_load_assets()) {
        printf("FAIL: cannot load the game data\n");
        return 1;
    }
    flat_world();
    test_math();
    test_flight();
    flat_world();
    test_units();
    test_defences();
    world_free();
    test_missions();
    test_air_war();
    test_tank_hunting();
    test_fighters();
    test_friendly();
    test_soviet_1944();
    test_scramble_stays();
    test_campaign();
    test_display();
    game_free_assets();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
