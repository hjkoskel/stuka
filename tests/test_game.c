/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* test_game.c -- headless checks of the game's building blocks: random
   numbers, the INI reader, drawing, palettes, terrain, projectiles, the
   player's aircraft systems, effects, mission events and objectives, the
   save file and the menu screens. Run from the project directory:
   build/test_game */

#include <stdio.h>
#include <string.h>
#include "../src/types.h"
#include "../src/config.h"
#include "../src/fixmath.h"
#include "../src/rng.h"
#include "../src/ini.h"
#include "../src/gfx.h"
#include "../src/palette.h"
#include "../src/flight.h"
#include "../src/world.h"
#include "../src/units.h"
#include "../src/weapons.h"
#include "../src/effects.h"
#include "../src/aa.h"
#include "../src/fighters.h"
#include "../src/player.h"
#include "../src/game.h"
#include "../src/mission.h"
#include "../src/save.h"
#include "../src/keys.h"
#include "../src/menu.h"
#include "../src/screens.h"
#include "../src/plat.h"
#include "../src/replay.h"
#include "../src/airfield.h"
#include "../src/rng.h"

static int failures = 0, checks = 0;

#define CHECK(cond, msg) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

static InputState no_input;

static InputState press(u32 act) {
    InputState in;
    memset(&in, 0, sizeof(in));
    in.pressed = act;
    return in;
}

static InputState hold(u32 act) {
    InputState in;
    memset(&in, 0, sizeof(in));
    in.held = act;
    return in;
}

static int count_colour(u8 c) {
    int i, n = 0;
    for (i = 0; i < g_fb_w * g_fb_h; i++)
        n += g_fb[i] == c;
    return n;
}

/* ---------------------------------------------------------------- rng */

static void test_rng(void) {
    u32 a[8];
    int i, ok, seen[7], lo = 0, hi = 0;

    rng_seed(42);
    for (i = 0; i < 8; i++)
        a[i] = rng_next();
    rng_seed(42);
    for (i = 0, ok = 1; i < 8; i++)
        ok &= rng_next() == a[i];
    CHECK(ok, "the same seed gives the same sequence");
    rng_seed(43);
    CHECK(rng_next() != a[0], "another seed gives another sequence");

    memset(seen, 0, sizeof(seen));
    for (i = 0, ok = 1; i < 7000; i++) {
        s32 v = rng_range(7);
        ok &= v >= 0 && v < 7;
        if (v >= 0 && v < 7)
            seen[v]++;
    }
    CHECK(ok, "rng_range stays in 0..n-1");
    for (i = 0, ok = 1; i < 7; i++)
        ok &= seen[i] > 700 && seen[i] < 1300;
    CHECK(ok, "rng_range is roughly uniform");
    for (i = 0, ok = 1; i < 2000; i++) {
        s32 v = rng_between(-3, 3);
        ok &= v >= -3 && v <= 3;
        lo |= v == -3;
        hi |= v == 3;
    }
    CHECK(ok && lo && hi, "rng_between is inclusive at both ends");

    /* cosmetic randomness must never disturb the simulation's */
    rng_seed(5);
    a[0] = rng_next();
    rng_seed(5);
    for (i = 0; i < 50; i++)
        fx_rand(100);
    CHECK(rng_next() == a[0], "fx_rand leaves the simulation's sequence alone");
}

/* ---------------------------------------------------------------- ini */

static int ini_n;
static char ini_rows[16][3][48];

static void ini_collect(void *user, const char *section, const char *key, const char *value) {
    (void)user;
    if (ini_n >= 16)
        return;
    strncpy(ini_rows[ini_n][0], section, 47);
    strncpy(ini_rows[ini_n][1], key, 47);
    strncpy(ini_rows[ini_n][2], value, 47);
    ini_n++;
}

static int ini_find(const char *key) {
    int i;
    for (i = 0; i < ini_n; i++)
        if (!strcmp(ini_rows[i][1], key))
            return i;
    return -1;
}

static void test_ini(void) {
    int v[8], i, n;
    FILE *f = fopen("build/test.ini", "w");

    CHECK(f != NULL, "write a test INI file");
    if (!f)
        return;
    fputs("# a comment\n; another comment\ntop = 1\n\n[alpha]\nkey = value   ; trailing comment\n"
          "  spaced key   =   spaced value  \nno equals sign here\n[ beta ]\nk=v\nempty =\n", f);
    fclose(f);

    memset(ini_rows, 0, sizeof(ini_rows));
    ini_n = 0;
    CHECK(ini_load("build/test.ini", ini_collect, NULL), "INI file loads");
    CHECK(ini_n == 5, "comments, blank lines and lines without = are skipped");
    i = ini_find("top");
    CHECK(i >= 0 && ini_rows[i][0][0] == 0 && !strcmp(ini_rows[i][2], "1"), "a key before any section");
    i = ini_find("key");
    CHECK(i >= 0 && !strcmp(ini_rows[i][0], "alpha") && !strcmp(ini_rows[i][2], "value"),
          "a trailing ; comment is cut off");
    i = ini_find("spaced key");
    CHECK(i >= 0 && !strcmp(ini_rows[i][2], "spaced value"), "keys and values are trimmed");
    i = ini_find("k");
    CHECK(i >= 0 && !strcmp(ini_rows[i][0], "beta"), "section names are trimmed");
    i = ini_find("empty");
    CHECK(i >= 0 && ini_rows[i][2][0] == 0, "an empty value");
    remove("build/test.ini");
    CHECK(!ini_load("build/no_such_file.ini", ini_collect, NULL), "a missing file reports failure");

    n = ini_ints("10, -20 30x40", v, 8);
    CHECK(n == 4 && v[0] == 10 && v[1] == -20 && v[2] == 30 && v[3] == 40, "ini_ints skips separators");
    CHECK(ini_ints("1 2 3 4", v, 2) == 2 && v[1] == 2, "ini_ints stops at max");
    CHECK(ini_ints("", v, 8) == 0 && ini_ints("none", v, 8) == 0, "ini_ints with no numbers");
}

/* ---------------------------------------------------------------- math */

static void test_math(void) {
    int a, ok = 1, inv = 1;
    for (a = 0; a < 360; a += 7) {
        s32 s = fx_sin(ANG(a)), c = fx_cos(ANG(a));
        double len = (double)s * s + (double)c * c;
        ok &= len > 0.98 * Q14 * Q14 && len < 1.02 * Q14 * Q14;
        inv &= ABS(ang_diff(fx_atan2(s, c), ANG(a))) <= ANG(1);
    }
    CHECK(ok, "sin^2 + cos^2 = 1 all round");
    CHECK(inv, "atan2 undoes sin and cos all round");
    CHECK(ang_norm(-ANG(10)) == ANG(350) && ang_norm(ANG(370)) == ANG(10) && ang_norm(ANG(360)) == 0,
          "angles wrap into 0..360");
    CHECK(fx_sin(ANG(-30)) == -fx_sin(ANG(30)) && fx_cos(ANG(-30)) == fx_cos(ANG(30)), "sin is odd, cos is even");
    CHECK(ang_diff(ANG(10), ANG(350)) == ANG(20) && ang_diff(ANG(350), ANG(10)) == -ANG(20),
          "ang_diff takes the short way round");
    CHECK(fx_dist(3, 4) == 5 && fx_dist(-300, -400) == 500 && fx_dist(0, 0) == 0, "vector lengths");
    CHECK(fx_isqrt(0) == 0 && fx_isqrt(1) == 1 && fx_isqrt(99) == 9 && fx_isqrt(100) == 10, "integer square roots");
}

/* ---------------------------------------------------------------- gfx */

static void test_gfx(void) {
    Image8 *img;
    int x, y, n16, n8;

    gfx_layout(0, 320, 200, 0, 1);
    gfx_clear(C_BLUE);
    CHECK(g_fb[0] == C_BLUE && g_fb[320 * 200 - 1] == C_BLUE, "clear fills the frame");
    gfx_pixel(5, 5, C_RED);
    gfx_pixel(-1, 0, C_RED);
    gfx_pixel(320, 0, C_RED);
    gfx_pixel(0, 200, C_RED);
    CHECK(g_fb[5 * 320 + 5] == C_RED && count_colour(C_RED) == 1, "pixels off the frame are dropped");

    gfx_clear(C_BLACK);
    gfx_clip(10, 10, 20, 20);
    gfx_fill_rect(0, 0, 320, 200, C_RED);
    gfx_clip_reset();
    CHECK(count_colour(C_RED) == 100 && g_fb[10 * 320 + 10] == C_RED && g_fb[19 * 320 + 19] == C_RED &&
          g_fb[9 * 320 + 10] == C_BLACK && g_fb[20 * 320 + 20] == C_BLACK, "the clip rectangle holds");
    gfx_clip(-50, -50, 9999, 9999);
    gfx_fill_rect(0, 0, 320, 200, C_GREEN);
    gfx_clip_reset();
    CHECK(count_colour(C_GREEN) == 320 * 200, "a clip larger than the frame is cut to it");

    gfx_clear(C_BLACK);
    gfx_hline(30, 20, 50, C_GREEN);
    gfx_vline(100, 60, 40, C_YELLOW);
    CHECK(count_colour(C_GREEN) == 11 && g_fb[50 * 320 + 20] == C_GREEN && g_fb[50 * 320 + 30] == C_GREEN,
          "hline with its ends swapped");
    CHECK(count_colour(C_YELLOW) == 21 && g_fb[40 * 320 + 100] == C_YELLOW, "vline with its ends swapped");
    gfx_clear(C_BLACK);
    gfx_rect(50, 50, 10, 8, C_WHITE);
    CHECK(count_colour(C_WHITE) == 2 * 10 + 2 * 6 && g_fb[53 * 320 + 54] == C_BLACK, "rect is an outline");
    gfx_clear(C_BLACK);
    gfx_line(0, 0, 9, 9, C_WHITE);
    CHECK(count_colour(C_WHITE) == 10 && g_fb[9 * 320 + 9] == C_WHITE, "a diagonal line");
    gfx_clear(C_BLACK);
    gfx_dotted_line(0, 0, 19, 0, C_WHITE, 1, 3);
    CHECK(count_colour(C_WHITE) == 5, "a dotted line: one on, three off");
    gfx_clear(C_BLACK);
    gfx_fill_circle(100, 100, 0, C_WHITE);
    CHECK(count_colour(C_WHITE) == 1, "a circle of radius 0 is a pixel");

    /* dithering: level 16 is solid, 8 about half, 0 nothing */
    gfx_clear(C_BLACK);
    gfx_fill_circle_dither(100, 100, 20, C_WHITE, 16);
    n16 = count_colour(C_WHITE);
    gfx_clear(C_BLACK);
    gfx_fill_circle_dither(100, 100, 20, C_WHITE, 8);
    n8 = count_colour(C_WHITE);
    gfx_clear(C_BLACK);
    gfx_fill_circle_dither(100, 100, 20, C_WHITE, 0);
    CHECK(n16 > 1200 && ABS(n8 * 2 - n16) < n16 / 10 && count_colour(C_WHITE) == 0, "dither levels");

    /* the 3x5 font */
    CHECK(gfx_text_width("ABC", 1) == 11 && gfx_text_width("ABC", 2) == 22 && gfx_text_width("", 1) == 0,
          "text width");
    CHECK(gfx_text_width("AB\nABCD", 1) == 15, "the widest line of several");
    gfx_clear(C_BLACK);
    CHECK(gfx_text(0, 0, "ABC", C_WHITE, 1) == 12, "gfx_text returns the advance");
    gfx_clear(C_BLACK);
    gfx_text(0, 0, "1", C_WHITE, 1);
    CHECK(count_colour(C_WHITE) == 8 && g_fb[1] == C_WHITE && g_fb[0] == C_BLACK && g_fb[4 * 320 + 2] == C_WHITE,
          "the glyph for 1");
    gfx_clear(C_BLACK);
    gfx_text(0, 0, "1", C_WHITE, 2);
    CHECK(count_colour(C_WHITE) == 32, "scale 2 doubles each pixel");
    gfx_clear(C_BLACK);
    gfx_text(0, 0, "q", C_WHITE, 1);
    gfx_text(10, 0, "Q", C_WHITE, 1);
    {
        int same = 1;
        for (y = 0; y < 5; y++)
            for (x = 0; x < 3; x++)
                same &= g_fb[y * 320 + x] == g_fb[y * 320 + 10 + x];
        CHECK(same && count_colour(C_WHITE) > 0, "lower case draws as upper case");
    }
    gfx_clear(C_BLACK);
    gfx_text_shadow(10, 10, "A", C_WHITE, C_RED, 1);
    CHECK(count_colour(C_WHITE) > 0 && count_colour(C_RED) > 0, "shadowed text");

    /* blits: 0 is transparent */
    img = image8_new(3, 3);
    CHECK(img != NULL, "image8_new");
    if (!img)
        return;
    memset(img->pix, 7, 9);
    img->pix[4] = 0;
    gfx_clear(C_BLACK);
    gfx_blit(img, 100, 100);
    CHECK(count_colour(7) == 8 && g_fb[101 * 320 + 101] == C_BLACK, "blit skips transparent pixels");
    gfx_clear(C_BLACK);
    gfx_blit_color(img, 100, 100, C_RED);
    CHECK(count_colour(C_RED) == 8, "a silhouette in one colour");
    gfx_clear(C_BLACK);
    gfx_blit(img, -1, -1);
    gfx_blit(img, 318, 198);
    CHECK(count_colour(7) == 3 + 3 && g_fb[0] == C_BLACK && g_fb[1 * 320 + 1] == 7, "blits are clipped at the edges");
    gfx_clear(C_BLACK);
    gfx_blit_dither(img, 100, 100, 0);
    CHECK(count_colour(7) == 0, "a fully dithered-out blit draws nothing");
    image8_free(img);
}

/* ---------------------------------------------------------------- palette */

static void test_palette(void) {
    int i, ok, c;
    u8 summer[3], winter[3];

    palette_season(SEASON_SUMMER);
    memcpy(summer, master_pal[PAL_GRASS + 3], 3);
    palette_season(SEASON_WINTER);
    memcpy(winter, master_pal[PAL_GRASS + 3], 3);
    CHECK(memcmp(summer, winter, 3) != 0 && winter[0] > summer[0], "winter whitens the grass");
    palette_season(SEASON_SUMMER);

    palette_update(0, 256, 0, 0);
    for (i = 1, ok = 1; i < 256; i++)
        for (c = 0; c < 3; c++)
            ok &= current_pal[i][c] == 0;
    CHECK(ok, "a full blackout is black");
    palette_update(0, 0, 256, 0);
    for (i = 1, ok = 1; i < 256; i++)
        for (c = 0; c < 3; c++)
            ok &= current_pal[i][c] == 255;
    CHECK(ok, "a full flash is white");
    palette_update(0, 128, 0, 0);
    {
        int r = current_pal[C_RED][0], g = current_pal[C_RED][1];
        CHECK(r < master_pal[C_RED][0] && ABS(r - g) < 20, "a half blackout drains colour first");
    }
    palette_update(0, 0, 0, 0);
    CHECK(!memcmp(current_pal[C_RED], master_pal[C_RED], 3) &&
          !memcmp(current_pal[PAL_WATER], master_pal[PAL_WATER], 3), "no effects: the master palette");
    palette_update(6, 0, 0, 0);
    CHECK(!memcmp(current_pal[PAL_WATER], master_pal[PAL_WATER + 1], 3), "the water shimmers");
    palette_update(24, 0, 0, 0);
    CHECK(!memcmp(current_pal[PAL_WATER], master_pal[PAL_WATER], 3), "the shimmer repeats every 24 ticks");
    palette_update(0, 0, 0, 160);
    CHECK(current_pal[C_WHITE][0] >= master_pal[C_WHITE][0] && current_pal[C_WHITE][1] < master_pal[C_WHITE][1] &&
          current_pal[PAL_GRASS][0] > master_pal[PAL_GRASS][0],
          "a hit tints red");
    {
        u8 day[3], dusk[3], fire[3];
        memcpy(day, master_pal[PAL_GRASS + 3], 3);
        memcpy(fire, master_pal[PAL_FIRE + 4], 3);
        palette_light(LIGHT_DUSK);
        memcpy(dusk, master_pal[PAL_GRASS + 3], 3);
        CHECK(dusk[0] < day[0] && dusk[1] < day[1], "dusk darkens the ground");
        CHECK(master_pal[PAL_SKY + PAL_SKY_N - 1][0] > master_pal[PAL_SKY + PAL_SKY_N - 1][2],
              "and reddens the horizon");
        CHECK(!memcmp(fire, master_pal[PAL_FIRE + 4], 3), "fire keeps its own light");
        palette_season(SEASON_SUMMER);
        CHECK(!memcmp(day, master_pal[PAL_GRASS + 3], 3), "a new season resets the light");
    }

    CHECK(material[0] == MAT_AIR && material[PAL_SOIL] == MAT_SOLID && material[PAL_TREE] == MAT_SOLID &&
          material[PAL_WATER] == MAT_WATER && material[PAL_WHEAT] == MAT_AIR, "materials of the palette");
}

/* ---------------------------------------------------------------- world */

static void build_world(int sloped) {
    TerrainDef t;
    memset(&t, 0, sizeof(t));
    t.width = 3000;
    t.seed = 7;
    t.nkeys = 2;
    t.keys[0].x = 0;
    t.keys[0].y = 900;
    t.keys[1].x = 3000;
    t.keys[1].y = sloped ? 800 : 900;
    t.nsegs = 3;
    t.segs[0].x0 = 0;
    t.segs[0].x1 = 1000;
    t.segs[0].type = SURF_RUNWAY;
    t.segs[1].x0 = 1000;
    t.segs[1].x1 = 1200;
    t.segs[1].type = SURF_WATER;
    t.segs[2].x0 = 1200;
    t.segs[2].x1 = 3000;
    t.segs[2].type = SURF_GRASS;
    world_build(&t);
}

static void test_world(void) {
    int s0, before, i, ok;

    build_world(0);
    s0 = world_surface_y(500);
    CHECK(world.w == 3000 && s0 >= 890 && s0 <= 910, "a flat world at its key height");
    CHECK(world_surface_y(100) == s0 && world_surface_y(900) == s0 && world_slope(500) == 0, "the runway is flat");
    CHECK(world_surface_type(500) == SURF_RUNWAY && world_surface_type(1100) == SURF_WATER &&
          world_surface_type(2000) == SURF_GRASS, "surface types follow the segments");
    CHECK(world_material(500, s0 + 2) == MAT_SOLID && world_material(500, s0 - 5) == MAT_AIR &&
          world_material(500, 10) == MAT_AIR, "solid below, air above");
    CHECK(world_material(1100, world_surface_y(1100) + 1) == MAT_WATER, "the river is water");
    CHECK(world_material(-5, 10) == MAT_SOLID && world_material(world.w + 5, 10) == MAT_SOLID,
          "the world's edges are walls");
    CHECK(world_material(500, WORLD_H + 5) == MAT_SOLID, "below the world is solid");
    CHECK(world_surface_y(-100) == world_surface_y(0) && world_surface_y(world.w + 100) == world_surface_y(world.w - 1),
          "queries off the edge clamp");
    for (i = 0, ok = 1; i < world.w; i++)
        ok &= world.ground[i] <= world.surface[i];
    CHECK(ok, "trees stand on the ground, never under it");

    before = world_surface_y(2000);
    i = world_surface_y(1970);
    ok = world_surface_y(2030);
    CHECK(!world_crater(2000, before, 8), "a crater on dry land");
    CHECK(world_surface_y(2000) > before + 4, "the crater is a hole");
    CHECK(world_surface_y(1970) == i && world_surface_y(2030) == ok, "the ground beside it is untouched");
    CHECK(world_crater(1100, world_surface_y(1100), 6) == 1, "a bomb in the river splashes");
    before = world_surface_y(10);
    world_crater(2, before, 10);
    CHECK(world_surface_y(2) > before, "a crater at the world's edge");

    build_world(1);
    CHECK(world_surface_y(2900) < world_surface_y(100) && world_slope(1500) < 0, "the ground rises to the right");
    s0 = world_surface_y(1500);
    CHECK(s0 > 835 && s0 < 865, "keys are interpolated");
    world_free();
}

/* ---------------------------------------------------------------- weapons */

static void test_weapons(void) {
    int b, b2, i, sx, last_x = 0, ix, iy, before, ok;

    CHECK(bomb_type_find("SC500") == 2 && bomb_type_find("SC50") == 0 && bomb_type_find("NONE") < 0,
          "bomb types by name");
    /* the German SC series, in order (Soviet bombs follow it) */
    for (i = 1, ok = 1; bomb_types[i].id[0] && !strncmp(bomb_types[i].id, "SC", 2); i++)
        ok &= bomb_types[i].mass > bomb_types[i - 1].mass && bomb_types[i].radius > bomb_types[i - 1].radius &&
              bomb_types[i].damage > bomb_types[i - 1].damage && bomb_types[i].crater > bomb_types[i - 1].crater;
    CHECK(ok && i == 4, "bigger bombs are heavier and do more");
    CHECK(bomb_type_find("FAB100") >= 4, "the Il-2's FAB-100");

    CHECK(game_start("range", NULL), "start range");
    aa_enabled = 0;
    fighters_enabled = 0;
    weapons_clear();

    /* bullets: they fall a little, burn out, and stop in the ground */
    /* fire_bullet() reports success; the bullet takes the first free slot */
    CHECK(fire_bullet(TO_FX(1500), TO_FX(200), TO_FX(10), 0, OWNER_PLAYER, 9, 1, 10) == 1, "a bullet is fired");
    b = 0;
    CHECK(proj[b].type == PROJ_BULLET, "into the first free slot");
    weapons_tick();
    CHECK(proj[b].vy > 0 && proj[b].x == TO_FX(1510), "a bullet drops as it flies");
    for (i = 0; i < 9; i++)
        weapons_tick();
    CHECK(proj[b].type == PROJ_BULLET, "it flies for its life");
    weapons_tick();
    CHECK(proj[b].type == 0, "then burns out");
    sx = world_surface_y(1500);
    weapons_clear();
    fire_bullet(TO_FX(1500), TO_FX(sx - 10), 0, TO_FX(5), OWNER_PLAYER, 9, 1, 100);
    b = 0;
    for (i = 0; i < 4; i++)
        weapons_tick();
    CHECK(proj[b].type == 0, "a bullet stops in the ground");
    {
        Projectile p;
        memset(&p, 0, sizeof(p));
        p.pen = 6;
        p.age = 0;
        CHECK(proj_penetration(&p) == 6, "full penetration at the muzzle");
        p.age = 400;
        CHECK(proj_penetration(&p) == PEN_MIN, "penetration fades to its floor");
        p.pen = 1;
        CHECK(proj_penetration(&p) == 1, "a light bullet keeps its penetration");
    }

    /* bombs: gravity, the crutch, the impact prediction and the crater */
    weapons_clear();
    b = drop_bomb(TO_FX(1500), TO_FX(300), 0, 0, 0, OWNER_PLAYER, 0);
    for (i = 0; i < 10; i++)
        weapons_tick();
    CHECK(proj[b].type == PROJ_BOMB && proj[b].vy == 10 * G_FALL && proj[b].x == TO_FX(1500),
          "a bomb dropped from a standstill falls straight");
    weapons_clear();
    b = drop_bomb(TO_FX(1400), TO_FX(300), TO_FX(2), 0, 0, OWNER_PLAYER, 0);
    b2 = drop_bomb(TO_FX(1400), TO_FX(300), TO_FX(2), 0, 0, OWNER_PLAYER, 0);
    bomb_crutch(b2, TO_FX(1), 0, 6);
    for (i = 0; i < 10; i++)
        weapons_tick();
    CHECK(proj[b2].x - proj[b].x == TO_FX(6) && proj[b2].y == proj[b].y, "the crutch swings the bomb 6 px clear");

    weapons_clear();
    /* over the runway: no trees to stop the bomb short of the ground */
    predict_impact(TO_FX(300), TO_FX(500), TO_FX(3), TO_FX(1), &ix, &iy);
    before = world_surface_y(ix);
    b = drop_bomb(TO_FX(300), TO_FX(500), TO_FX(3), TO_FX(1), 0, OWNER_PLAYER, 0);
    for (i = 0; i < 600 && proj[b].type == PROJ_BOMB; i++) {
        last_x = FX_INT(proj[b].x);
        weapons_tick();
    }
    CHECK(proj[b].type == 0 && ABS(last_x - ix) <= 4, "the bomb lands where the aid predicted");
    CHECK(world_surface_y(ix) > before, "and leaves a crater");
    CHECK(ABS(iy - before) <= 4, "the predicted impact is on the ground");

    /* the projectile pool never overflows */
    weapons_clear();
    for (i = 0, ok = 1; i < MAX_PROJ + 100; i++)
        ok &= fire_bullet(TO_FX(1500), TO_FX(100), TO_FX(1), 0, OWNER_PLAYER, 1, 1, 1000) < MAX_PROJ;
    CHECK(ok, "a full projectile pool is handled");
    weapons_clear();
    game_end();
}

/* ---------------------------------------------------------------- player */

static void fly(int ticks, const InputState *in) {
    int i;
    for (i = 0; i < ticks; i++) {
        game.tick++;
        player_tick(in);
    }
}

static void test_player(void) {
    const PlaneDef *d;
    InputState in;
    int ammo, mass, fuel0, burn_full, burn_idle, lost[2], k;

    CHECK(game_start("range", NULL), "start range");
    aa_enabled = 0;
    d = player.fl.def;
    player.fl.throttle = 256;
    for (k = 0; k < 60; k++)
        fly(1, &no_input);
    CHECK(player.fl.on_ground && player.fl.speed > 600 && !(player.warn & WARN_BRAKE),
          "no brake reminder on the take-off run");
    game_end();
    CHECK(game_start("range", NULL), "start range again");
    aa_enabled = 0;
    CHECK(player.fl.on_ground && game.home_x0 == 110 && game.home_x1 == 730 && FX_INT(player.fl.x) == 160,
          "on the runway at home");
    CHECK(player.centre_bomb == bomb_type_find("SC500") && player.wing_bombs == 4 && player.gun_type == 0,
          "the B-2 loadout");

    /* bombs: the centreline bomb first, then the wing bombs in pairs */
    player_spawn_air(d, 1500, 400, ANG(0), 2200);
    mass = player.fl.extra_mass;
    in = press(ACT_BOMB);
    fly(1, &in);
    CHECK(player.centre_bomb < 0 && player.wing_bombs == 4 && player.bombs_dropped == 1, "the SC 500 goes first");
    CHECK(player.fl.extra_mass == mass - bomb_types[bomb_type_find("SC500")].mass, "and the aircraft is lighter");
    fly(1, &in);
    CHECK(player.wing_bombs == 2 && player.bombs_dropped == 3, "then two SC 50s");
    fly(1, &in);
    fly(1, &in);
    CHECK(player.wing_bombs == 0 && player.bombs_dropped == 5, "and nothing when they are gone");

    /* a gentle touchdown on the runway: the message names the brakes, and
       holding the dive-brake key brakes the roll on the wheels */
    player_spawn_air(d, 300, world_surface_y(300) - 7 - 14, ANG(357), 1300);
    player.fl.throttle = 0;
    for (k = 0; k < 300 && !player.fl.on_ground; k++)
        fly(1, &no_input);
    CHECK(player.fl.on_ground && player.state != PS_DEAD, "touched down on the runway");
    CHECK(strstr(game.message, "HOLD B TO BRAKE") != NULL, "the landing message names the wheel brakes");
    fly(1, &no_input);
    CHECK(player.warn & WARN_BRAKE, "rolling fast unbraked: the HUD says brake");
    CHECK(!strcmp(player_brake_key(), "B"), "naming the dive-brake key");
    {
        s32 x0 = player.fl.x;
        in = hold(ACT_BRAKES);
        fly(1, &in);
        CHECK(!(player.warn & WARN_BRAKE), "and not while braking");
        CHECK(!player.fl.brakes, "holding B on the ground leaves the dive brakes in");
        CHECK(player.wheel_braking, "the brakes sound while they work");
        for (k = 0; k < 150 && player.fl.speed > 0; k++)
            fly(1, &in);
        CHECK(player.fl.speed == 0 && FX_INT(player.fl.x - x0) < 160, "and the brakes stop the roll");
        fly(1, &in);
        CHECK(!player.wheel_braking, "standing still they are silent");
    }

    /* guns: five rounds a shot, every other tick */
    player_spawn_air(d, 1500, 400, ANG(0), 2200);
    ammo = player.gun_ammo;
    in = hold(ACT_FIRE);
    fly(1, &in);
    CHECK(player.gun_ammo == ammo - 5, "the MG 17s fire");
    fly(1, &in);
    CHECK(player.gun_ammo == ammo - 5, "the guns cycle");
    fly(4, &in);
    CHECK(player.gun_ammo == ammo - 15, "a burst");
    player.gun_ammo = 0;
    fly(3, &in);
    CHECK(player.gun_ammo == 0, "an empty gun stays empty");
    player_spawn_ground(d, 300, 0);
    ammo = player.gun_ammo;
    fly(5, &in);
    CHECK(player.gun_ammo == ammo, "no firing on the ground");

    /* controls */
    player_spawn_air(d, 1500, 400, ANG(0), 2200);
    player.fl.throttle = 0;
    in = hold(ACT_THR_UP);
    fly(10, &in);
    CHECK(player.fl.throttle == 80, "throttle up 8 a tick");
    fly(40, &in);
    CHECK(player.fl.throttle == 256, "full throttle is the limit");
    in = press(ACT_BRAKES);
    fly(1, &in);
    CHECK(player.fl.brakes == 1, "dive brakes out");
    fly(1, &in);
    CHECK(player.fl.brakes == 0, "and in again");
    in = press(ACT_AUTOPULL);
    k = player.autopull;
    fly(1, &in);
    CHECK(player.autopull == !k, "the pull-out switch");
    player.autopull = 1;
    in = press(ACT_FLIP);
    k = player.fl.upside_down;
    fly(1, &in);
    CHECK(player.fl.upside_down == !k && player.fl.roll_timer > 0, "a roll");
    fly(1, &in);
    CHECK(player.fl.upside_down == !k, "no second roll while rolling");
    player_spawn_ground(d, 300, 0);
    fly(1, &in);
    CHECK(player.fl.upside_down == 1 && fx_cos(player.fl.angle) < 0, "turning round on the ground");

    /* fuel: more at full throttle; a leak drains it */
    player_spawn_air(d, 1500, 300, ANG(0), 2400);
    player.fl.throttle = 256;
    fuel0 = player.fl.fuel;
    fly(30, &no_input);
    burn_full = fuel0 - player.fl.fuel;
    player_spawn_air(d, 1500, 300, ANG(0), 2400);
    player.fl.throttle = 0;
    fuel0 = player.fl.fuel;
    fly(30, &no_input);
    burn_idle = fuel0 - player.fl.fuel;
    CHECK(burn_full > burn_idle && burn_idle > 0, "full throttle burns more fuel than idling");
    player_spawn_air(d, 1500, 300, ANG(0), 2400);
    player.fl.throttle = 0;
    player.fuel_leak = 5;
    fuel0 = player.fl.fuel;
    fly(30, &no_input);
    CHECK(fuel0 - player.fl.fuel == burn_idle + 150, "a leak drains 5 a tick");
    player.fl.fuel = d->fuel / 10;
    fly(1, &no_input);
    CHECK(player.warn & WARN_FUEL, "low fuel warning");

    /* rearming at home after a minute on the ground */
    player_spawn_ground(d, 300, 0);
    player.gun_ammo = 0;
    player.wing_bombs = 0;
    fly(59, &no_input);
    CHECK(player.gun_ammo == 0, "rearming takes time");
    fly(1, &no_input);
    CHECK(player.gun_ammo == d->gun_count * d->gun_ammo && player.wing_bombs == 4, "rearmed and refuelled");
    game.home_x1 = 200;
    player_spawn_ground(d, 300, 0);
    player.gun_ammo = 0;
    fly(120, &no_input);
    CHECK(player.gun_ammo == 0, "no rearming away from home");
    game.home_x1 = 730;

    /* the bomb crutch cannot clear the propeller past the vertical */
    player_spawn_air(d, 1500, 300, ANG(260), 2400);
    player.fl.upside_down = 0;            /* nose down, belly up */
    fly(1, &no_input);
    CHECK(player.warn & WARN_PROP, "past-vertical warning");
    in = press(ACT_BOMB);
    weapons_clear();
    fly(1, &in);
    CHECK(player.centre_bomb < 0 && player.hp_engine == d->hp_engine - 45 && player.bombs_dropped == 0,
          "the bomb hits the propeller");

    /* the automatic pull-out */
    player_spawn_air(d, 1500, world_surface_y(1500) - 110, ANG(280), 3000);
    player.fl.brakes = 1;
    fly(1, &no_input);
    CHECK(!player.autopull_active, "no pull-out above its height (95 px, 570 m)");
    player_spawn_air(d, 1500, world_surface_y(1500) - 80, ANG(280), 3000);
    player.fl.brakes = 1;
    fly(1, &no_input);
    CHECK(player.autopull_active, "the pull-out engages low in a braked dive");
    in = hold(ACT_PUSH);
    fly(1, &in);
    CHECK(!player.autopull_active, "pushing overrides it");
    player_spawn_air(d, 1500, world_surface_y(1500) - 80, ANG(280), 3000);
    player.fl.brakes = 1;
    player.autopull = 0;
    fly(1, &no_input);
    CHECK(!player.autopull_active && (player.warn & WARN_PULLUP), "switched off: only a warning");

    /* warnings and the siren */
    player_spawn_air(d, 1500, 300, ANG(0), d->vstall + 50);
    fly(1, &no_input);
    CHECK(player.warn & WARN_STALL, "stall warning");
    player_spawn_air(d, 1500, 100, ANG(280), d->vne);
    player.fl.brakes = 1;
    fly(1, &no_input);
    CHECK(player.warn & WARN_OVERSPEED, "overspeed warning");
    fly(20, &no_input);
    CHECK(player.siren > 0, "the siren wails in a fast dive");
    player_spawn_air(d, 1500, 300, ANG(0), 2400);
    fly(20, &no_input);
    CHECK(player.siren == 0, "and not in level flight");

    /* fire: a fast dive blows it out, slow flight lets it burn */
    player_spawn_air(d, 1500, 100, ANG(270), d->vne * 9 / 10);
    player.fl.brakes = 1;
    player.fire = 1;
    fly(60, &no_input);
    CHECK(player.fire == 0 && player.state == PS_FLYING, "diving puts the fire out");
    player_spawn_air(d, 1500, 300, ANG(0), 2400);
    player.fire = 1;
    k = player.hp_airframe;
    fly(60, &no_input);
    CHECK(player.fire == 1 && player.hp_airframe < k, "a fire eats the airframe");

    /* damage */
    player_spawn_air(d, 1500, 300, ANG(0), 2400);
    player_damage(10, 1);
    CHECK(player.hp_engine == d->hp_engine - 10 && player.fl.power_q8 < 256, "a damaged engine loses power");
    player_damage(d->hp_engine, 1);
    CHECK(player.hp_engine == 0 && player.fl.power_q8 == 0 && player.state == PS_FLYING, "a dead engine: gliding");
    player_damage(d->hp_airframe, 0);
    CHECK(player.state == PS_DEAD && player.hp_airframe == 0, "airframe failure");
    player_damage(10, 0);
    CHECK(player.hp_airframe == 0, "no damage after death");

    /* easy difficulty: the same hits do less */
    for (k = 0; k < 2; k++) {
        int i;
        save.settings.difficulty = k ? DIFF_EASY : DIFF_NORMAL;
        player_spawn_air(d, 1500, 300, ANG(0), 2400);
        rng_seed(1234);
        for (i = 0; i < 6; i++)
            player_hit(8);
        lost[k] = (d->hp_airframe - player.hp_airframe) + (d->hp_engine - player.hp_engine) + (100 - player.hp_gunner);
    }
    save.settings.difficulty = DIFF_NORMAL;
    CHECK(lost[1] < lost[0] && lost[1] > 0, "hits do less on easy");
    game_end();
}

/* ---------------------------------------------------------------- effects */

static void test_effects(void) {
    int i;
    u32 a;

    effects_clear();
    CHECK(effects_count(0) == 0, "no effects after clearing");
    fx_label(TO_FX(500), TO_FX(500), LABEL_HIT);
    fx_label(TO_FX(505), TO_FX(498), LABEL_KILL);
    CHECK(effects_count(FX_LABEL) == 1, "a new word replaces the old one over the same target");
    fx_label(TO_FX(700), TO_FX(500), LABEL_RICOCHET);
    CHECK(effects_count(FX_LABEL) == 2, "another target gets its own word");
    for (i = 0; i < 60; i++)
        effects_tick();
    CHECK(effects_count(FX_LABEL) == 0, "the words fade");

    for (i = 0; i < 3 * MAX_EFFECTS; i++)
        fx_smoke(TO_FX(500 + i % 50), TO_FX(500), 3, 0);
    CHECK(effects_count(0) <= MAX_EFFECTS && effects_count(FX_SMOKE) > 0, "a full effect pool is handled");
    effects_clear();

    rng_seed(9);
    a = rng_next();
    rng_seed(9);
    fx_explosion(TO_FX(500), TO_FX(500), 20);
    fx_debris(TO_FX(500), TO_FX(500), 30, 500, C_GREY);
    for (i = 0; i < 30; i++)
        effects_tick();
    CHECK(rng_next() == a, "effects never touch the simulation's random numbers");
    effects_clear();
}

/* ---------------------------------------------------------------- missions */

static MissionEvent *add_event(int trigger, const char *action) {
    MissionEvent *e = &mission.events[mission.nevents++];
    memset(e, 0, sizeof(*e));
    e->trigger = trigger;
    strncpy(e->action, action, sizeof(e->action) - 1);
    return e;
}

static Objective *add_objective(int type, u16 tag, int count) {
    Objective *o = &mission.objectives[mission.nobjectives++];
    memset(o, 0, sizeof(*o));
    o->type = type;
    o->tag = tag;
    o->count = count;
    strcpy(o->text, "TEST");
    return o;
}

static void test_mission_events(void) {
    MissionEvent *e;
    Objective *o;
    u16 armour, extra;
    int i, u;

    CHECK(game_start("range", NULL), "start range");
    aa_enabled = 0;
    fighters_enabled = 0;

    /* tags */
    armour = mission_tag("armour");
    CHECK(armour && mission_tag("armour") == armour && mission_tag("other") != armour &&
          (mission_tag("other") & armour) == 0, "tags are distinct bits");
    CHECK(mission_tag("target") == UTAG_TARGET && mission_tag("") == 0 && mission_tag(NULL) == 0, "special tags");

    /* the object line parser */
    u = mission_spawn_line("truck 1600 R tag=convoy count=3 spacing=20");
    CHECK(u && mission_total_with_tag(mission_tag("convoy")) == 3, "a column of three");
    for (i = 0, u = 0; i < MAX_UNITS; i++)
        if (units[i].active && (units[i].tag & mission_tag("convoy")))
            u += (units[i].x == 1600 || units[i].x == 1580 || units[i].x == 1560) && units[i].dir == 1;
    CHECK(u == 3, "spaced out behind the leader");
    CHECK(mission_spawn_line("depot 1700 L wreck tag=ruin") && mission_total_with_tag(mission_tag("ruin")) == 0,
          "a wreck is scenery");
    CHECK(!mission_spawn_line("rubbish") && !mission_spawn_line("nosuchunit 100 L"), "bad object lines are refused");

    /* events */
    mission.nevents = 0;
    add_event(EV_TIME, "message HELLO THERE")->t = 2;
    e = add_event(EV_ENTER, "message ENTERED");
    e->x0 = 5000;
    e->x1 = 5100;
    e = add_event(EV_DESTROYED, "spawn truck 1500 R tag=extra");
    e->tag = armour;
    e->count = 1;
    add_event(EV_ALARM, "message ALARM RAISED");
    game_message("", 0);

    game.tick = 59;
    mission_tick();
    CHECK(strcmp(game.message, "HELLO THERE") != 0, "a timed event waits for its time");
    game.tick = 60;
    mission_tick();
    CHECK(!strcmp(game.message, "HELLO THERE") && mission.events[0].fired, "then fires");
    game_message("", 0);
    mission_tick();
    CHECK(game.message[0] == 0, "and fires only once");

    player.fl.x = TO_FX(5050);
    mission_tick();
    CHECK(!strcmp(game.message, "ENTERED"), "flying over an area fires its event");

    extra = mission_tag("extra");
    CHECK(mission_total_with_tag(extra) == 0, "nothing spawned yet");
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && units[i].alive && (units[i].tag & armour)) {
            unit_damage(i, 10000);
            break;
        }
    mission_tick();
    CHECK(mission_total_with_tag(extra) == 1, "a destroyed unit spawns reinforcements");

    mission_alarm();
    mission_tick();
    CHECK(mission.alarm && strstr(game.message, "ALARM") != NULL, "the alarm fires its event");

    /* objectives: reach and protect (a landing keeps the mission open) */
    mission.nobjectives = 0;
    add_objective(OBJ_LAND, 0, 0);
    o = add_objective(OBJ_REACH, 0, 0);
    o->x0 = 6000;
    o->x1 = 6100;
    player_spawn_air(player.fl.def, 5900, 300, ANG(0), 2400);
    mission_tick();
    CHECK(o->state == OS_PENDING, "not there yet");
    player.fl.x = TO_FX(6050);
    mission_tick();
    CHECK(o->state == OS_DONE, "reached");
    o = add_objective(OBJ_PROTECT, mission_tag("convoy"), 2);
    mission_tick();
    CHECK(o->state == OS_PENDING && game.result == RESULT_NONE, "three of three alive");
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && units[i].alive && (units[i].tag & mission_tag("convoy"))) {
            unit_damage(i, 10000);
            break;
        }
    mission_tick();
    CHECK(o->state == OS_PENDING && game.result == RESULT_NONE, "two left is enough");
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && units[i].alive && (units[i].tag & mission_tag("convoy"))) {
            unit_damage(i, 10000);
            break;
        }
    mission_tick();
    CHECK(o->state == OS_FAILED && game.result == RESULT_FAILED, "losing too many fails the mission");
    game_end();

    /* every mission file parses into something sensible */
    {
        char ids[MAX_MISSIONS][16], titles[MAX_MISSIONS][48];
        int n = mission_list(ids, titles, MAX_MISSIONS), ok = 1, k;
        for (i = 0; i < n; i++) {
            if (!mission_load(ids[i])) {
                ok = 0;
                printf("  (mission %s)\n", ids[i]);
                continue;
            }
            ok &= mission.title[0] && mission.terrain.width >= 640 && mission.home_x0 < mission.home_x1 &&
                  mission.start_x >= mission.home_x0 && mission.start_x <= mission.home_x1 &&
                  mission.season >= 0 && mission.season <= SEASON_STEPPE;
            for (k = 0; k < mission.nevents; k++)
                ok &= !strncmp(mission.events[k].action, "message ", 8) ||
                      !strncmp(mission.events[k].action, "spawn ", 6) ||
                      !strncmp(mission.events[k].action, "fighters ", 9);
            for (k = 0; k < mission.nevents; k++)
                if (!strncmp(mission.events[k].action, "message ", 8))
                    ok &= strlen(mission.events[k].action + 8) < sizeof(game.message);
        }
        CHECK(n >= 9 && ok, "every mission: title, terrain, home field, sane events");
    }
}

/* ---------------------------------------------------------------- save */

static void test_save(void) {
    FILE *f;
    MissionRecord *r;
    int i;

    save_defaults();
    CHECK(!strcmp(save.settings.name, "JU ") && save.settings.volume > 0 && save.settings.ui_scale == 0 &&
          save.settings.display == DISPLAY_RETRO, "defaults");
    for (i = 0; i < N_BINDABLE; i++)
        CHECK(save.settings.keys[i] == bindable[i].def, "default keys");

    save_set_path(NULL);
    CHECK(!save_store(), "no path: nothing written");

    /* a damaged or hand-edited file: junk is ignored, values are clamped */
    f = fopen("build/test_junk.sav", "w");
    CHECK(f != NULL, "write a junk save file");
    if (!f)
        return;
    fputs("garbage line\n[settings]\nvolume = 9999\nmusic = -5\nui_scale = 42\nname = ab_cdef\nkey_fire = NOSUCHKEY\n"
          "key_bomb = Q\nunknown = 1\ndifficulty = easy\n[mission 1-01]\nbest = won\nscore = 300 A_C\n"
          "score = 100\nscore = nonsense\n[mission zz]\nbest = whatever\n[other]\nx = 1\n", f);
    fclose(f);
    save_defaults();
    save_set_path("build/test_junk.sav");
    save_load();
    CHECK(save.settings.volume == 256 && save.settings.music == 0 && save.settings.ui_scale == MAX_UI_SCALE,
          "values are clamped");
    CHECK(!strcmp(save.settings.name, "ab "), "initials: three letters, _ for a space");
    CHECK(save.settings.keys[5] == bindable[5].def && save.settings.keys[6] == 'Q', "unknown key names are ignored");
    CHECK(save.settings.difficulty == DIFF_EASY, "easy is read");
    r = save_record("1-01", 0);
    CHECK(r && r->best == BEST_WON && r->nscores >= 1 && r->scores[0].score == 300, "a record from a junk file");
    CHECK(save_best("zz") == BEST_NONE && save_best("never-flown") == BEST_NONE, "unknown results are none");
    remove("build/test_junk.sav");

    /* many missions, and a name with a space, survive the round trip */
    save_defaults();
    for (i = 0; i < 20; i++) {
        char id[16];
        sprintf(id, "m-%02d", i);
        save_result(id, i % 2 ? RESULT_WON : RESULT_FAILED);
        save_add_score(id, 100 + i, i % 2 ? "A B" : "XYZ");
    }
    save_set_path("build/test_many.sav");
    CHECK(save_store(), "a save file with many missions");
    save_defaults();
    save_load();
    r = save_record("m-07", 0);
    CHECK(r && r->best == BEST_WON && r->scores[0].score == 107 && !strcmp(r->scores[0].name, "A B"),
          "a name with a space survives");
    CHECK(save_best("m-18") == BEST_FAILED && save_record("m-19", 0) != NULL, "all twenty records survive");
    CHECK(save_record("m-99", 0) == NULL && save_record("m-99", 1) != NULL, "records are made on request");
    remove("build/test_many.sav");

    /* controls version 2 swapped the default pitch keys: Down pulls up */
    CHECK(!strcmp(key_name(bindable[0].def), "DOWN") && bindable[0].act == ACT_PULL &&
          !strcmp(key_name(bindable[1].def), "UP") && bindable[1].act == ACT_PUSH,
          "Down pulls up, Up pushes, by default");
    f = fopen("build/test_old.sav", "w");
    CHECK(f != NULL, "write an old save file");
    if (!f)
        return;
    fputs("[settings]\nkey_pull = UP\nkey_push = DOWN\nkey_fire = Q\n", f);
    fclose(f);
    save_set_path("build/test_old.sav");
    save_load();
    CHECK(!strcmp(key_name(save.settings.keys[0]), "DOWN") && !strcmp(key_name(save.settings.keys[1]), "UP") &&
          save.settings.keys[5] == 'Q', "an old file's default pitch keys are swapped, other keys kept");
    CHECK(save_store(), "store the migrated file");
    save_load();
    CHECK(!strcmp(key_name(save.settings.keys[0]), "DOWN"), "a migrated file stays migrated");
    f = fopen("build/test_old.sav", "w");
    if (f) {
        fputs("[settings]\nkey_pull = W\nkey_push = S\n", f);
        fclose(f);
    }
    save_load();
    CHECK(save.settings.keys[0] == 'W' && save.settings.keys[1] == 'S', "an old file's own pitch keys are kept");
    f = fopen("build/test_old.sav", "w");
    if (f) {
        fputs("[settings]\ncontrols = 2\nkey_pull = UP\nkey_push = DOWN\n", f);
        fclose(f);
    }
    save_load();
    CHECK(!strcmp(key_name(save.settings.keys[0]), "UP"), "a new file's choice of Up to pull up is kept");
    remove("build/test_old.sav");
    save_set_path(NULL);
    save_defaults();
}

/* ---------------------------------------------------------------- keys */

static void test_keys(void) {
    int k, ok = 1, n = 0;
    for (k = 1; k < 400; k++)
        if (key_allowed(k)) {
            ok &= key_from_name(key_name(k)) == k;
            n++;
        }
    CHECK(ok && n > 60, "every bindable key's name leads back to it");
    CHECK(!strcmp(key_name(0), "-") && !strcmp(key_name(999), "?") && !key_allowed(999), "no key and unknown keys");
    CHECK(!strcmp(key_name(290), "F1") && !strcmp(key_name(320 + 7), "KP 7") && !strcmp(key_name('7'), "7"),
          "key names");
    CHECK(key_from_name("NOSUCHKEY") == 0 && key_from_name("F1") == 0, "unknown and reserved names give no key");
    for (k = 0, ok = 1; k < N_BINDABLE; k++) {
        int j;
        ok &= key_allowed(bindable[k].def);
        for (j = 0; j < k; j++)
            ok &= bindable[j].def != bindable[k].def && strcmp(bindable[j].id, bindable[k].id) != 0;
    }
    CHECK(ok, "default bindings are distinct and allowed");
}

/* ---------------------------------------------------------------- screens */

static int tick_screen(int (*tick)(const InputState *), u32 act) {
    InputState in = press(act);
    return tick(&in);
}

static void test_screens(void) {
    char s[32];
    int i, r;
    MissionRecord *rec;

    strcpy(s, "abc Def1-z");
    CHECK(!strcmp(menu_upper(s), "ABC DEF1-Z"), "menu_upper");

    gfx_layout(0, 320, 200, 0, 1);
    CHECK(menu_text_wrap(0, 10, 40, 190, "AAAA BBBB CCCC", C_WHITE) == 10 + 14, "words wrap at the width");
    CHECK(menu_text_wrap(0, 10, 40, 190, "AAAA\nBBBB", C_WHITE) == 10 + 14, "a line break");
    CHECK(menu_text_wrap(0, 10, 40, 190, "AAAA\n\nBBBB", C_WHITE) == 10 + 14 + 4, "a blank line is a paragraph gap");
    CHECK(menu_text_wrap(0, 10, 40, 10, "AAAA BBBB CCCC", C_WHITE) == 10 + 7, "text stops at the bottom");
    CHECK(menu_text_wrap(0, 10, 40, 190, "ABCDEFGHIJKLMNOPQRST", C_WHITE) == 10 + 14, "a long word is split");

    /* initials: up/down changes a letter, right moves on, typing works too */
    save_defaults();
    screen_name_enter("t-01", 500, 0);
    tick_screen(screen_name_tick, ACT_UP);         /* J -> K */
    tick_screen(screen_name_tick, ACT_RIGHT);
    tick_screen(screen_name_tick, ACT_DOWN);       /* U -> T */
    tick_screen(screen_name_tick, ACT_RIGHT);
    plat_null_key(0, 'x');
    tick_screen(screen_name_tick, 0);              /* typed: X */
    r = tick_screen(screen_name_tick, ACT_CONFIRM);
    CHECK(r == MENU_NONE, "a moment before confirming is possible");
    for (i = 0; i < 10; i++)
        tick_screen(screen_name_tick, 0);
    r = tick_screen(screen_name_tick, ACT_CONFIRM);
    rec = save_record("t-01", 0);
    CHECK(r == MENU_NEXT && rec && rec->nscores == 1 && rec->scores[0].score == 500 &&
          !strcmp(rec->scores[0].name, "KTX"), "initials entered");
    CHECK(!strcmp(save.settings.name, "KTX"), "and remembered for next time");
    /* A, back past the start of the alphabet: space, then 9 */
    strcpy(save.settings.name, "AAA");
    screen_name_enter("t-02", 10, 0);
    tick_screen(screen_name_tick, ACT_DOWN);
    tick_screen(screen_name_tick, ACT_DOWN);
    tick_screen(screen_name_tick, ACT_LEFT);       /* already at the first letter */
    for (i = 0; i < 10; i++)
        tick_screen(screen_name_tick, 0);
    tick_screen(screen_name_tick, ACT_MENU);       /* Esc also keeps the name */
    rec = save_record("t-02", 0);
    CHECK(rec && !strcmp(rec->scores[0].name, "9AA"), "letters wrap round");

    /* options */
    save_defaults();
    screen_options_enter();
    tick_screen(screen_options_tick, ACT_RIGHT);
    CHECK(save.settings.difficulty == DIFF_EASY, "difficulty to easy");
    tick_screen(screen_options_tick, ACT_LEFT);
    CHECK(save.settings.difficulty == DIFF_NORMAL, "and back");
    for (i = 0; i < 3; i++)
        tick_screen(screen_options_tick, ACT_DOWN);
    save.settings.volume = 256;
    tick_screen(screen_options_tick, ACT_RIGHT);
    CHECK(save.settings.volume == 256, "volume tops out");
    tick_screen(screen_options_tick, ACT_LEFT);
    CHECK(save.settings.volume == 224, "volume down a step");
    tick_screen(screen_options_tick, ACT_DOWN);    /* music */
    tick_screen(screen_options_tick, ACT_RIGHT);
    CHECK(save.settings.music == 224, "music up a step");
    for (i = 0; i < 9; i++)
        tick_screen(screen_options_tick, ACT_LEFT);
    CHECK(save.settings.music == 0, "music off");
    tick_screen(screen_options_tick, ACT_DOWN);
    tick_screen(screen_options_tick, ACT_DOWN);    /* display */
    tick_screen(screen_options_tick, ACT_CONFIRM);
    CHECK(save.settings.display == DISPLAY_FULL, "full resolution chosen");
    tick_screen(screen_options_tick, ACT_DOWN);    /* UI size */
    tick_screen(screen_options_tick, ACT_RIGHT);
    CHECK(save.settings.ui_scale == 1, "UI size 1x");
    tick_screen(screen_options_tick, ACT_LEFT);
    tick_screen(screen_options_tick, ACT_LEFT);
    CHECK(save.settings.ui_scale == MAX_UI_SCALE, "UI size wraps from auto to the largest");
    tick_screen(screen_options_tick, ACT_DOWN);    /* all missions */
    tick_screen(screen_options_tick, ACT_CONFIRM);
    CHECK(save.settings.all_missions == 1, "all missions open");
    tick_screen(screen_options_tick, ACT_RIGHT);
    CHECK(save.settings.all_missions == 0, "and closed again");
    tick_screen(screen_options_tick, ACT_DOWN);
    CHECK(tick_screen(screen_options_tick, ACT_CONFIRM) == MENU_CONTROLS, "controls...");
    tick_screen(screen_options_tick, ACT_DOWN);
    CHECK(tick_screen(screen_options_tick, ACT_CONFIRM) == MENU_BACK, "back");
    tick_screen(screen_options_tick, ACT_DOWN);
    CHECK(save.settings.difficulty == DIFF_NORMAL, "the list wraps to the top");
    CHECK(tick_screen(screen_options_tick, ACT_MENU) == MENU_BACK, "Esc leaves");

    /* rebinding: a key used elsewhere swaps; Esc cannot be bound */
    save_defaults();
    screen_controls_enter();
    tick_screen(screen_controls_tick, ACT_CONFIRM);             /* pull up */
    for (i = 0; i < 5; i++) {
        plat_null_key('W', 0);
        tick_screen(screen_controls_tick, 0);
    }
    CHECK(save.settings.keys[0] == 'W', "pull up rebound to W");
    tick_screen(screen_controls_tick, ACT_DOWN);                /* push down */
    tick_screen(screen_controls_tick, ACT_CONFIRM);
    for (i = 0; i < 5; i++) {
        plat_null_key('W', 0);
        tick_screen(screen_controls_tick, 0);
    }
    CHECK(save.settings.keys[1] == 'W' && save.settings.keys[0] == bindable[1].def, "a taken key swaps places");
    tick_screen(screen_controls_tick, ACT_CONFIRM);
    for (i = 0; i < 5; i++) {
        plat_null_key(256, 0);                                  /* Esc */
        tick_screen(screen_controls_tick, 0);
    }
    CHECK(save.settings.keys[1] == 'W', "Esc is not bound");
    tick_screen(screen_controls_tick, ACT_MENU);                /* cancel the wait */
    for (i = 0; i < N_BINDABLE - 1; i++)
        tick_screen(screen_controls_tick, ACT_DOWN);            /* reset to defaults */
    tick_screen(screen_controls_tick, ACT_CONFIRM);
    for (i = 0, r = 1; i < N_BINDABLE; i++)
        r &= save.settings.keys[i] == bindable[i].def;
    CHECK(r, "reset to defaults");
    tick_screen(screen_controls_tick, ACT_DOWN);
    CHECK(tick_screen(screen_controls_tick, ACT_CONFIRM) == MENU_BACK, "back from the controls");
    save_defaults();
}

/* ---------------------------------------------------------------- units */

static void test_units(void) {
    int t, near, far, w, before;

    CHECK(game_start("range", NULL), "start range");
    aa_enabled = 0;
    units_clear();
    t = unit_spawn("truck", 1500, 1, SIDE_SOVIET, 0);
    CHECK(t >= 0 && unit_at(1500, units[t].y - 2) == t, "a unit is found where it stands");
    CHECK(unit_at(1500, units[t].y - 100) < 0 && unit_at(1700, units[t].y - 2) < 0, "and nowhere else");
    units[t].hidden = 1;
    CHECK(unit_at(1500, units[t].y - 2) < 0, "hidden units cannot be hit");
    units[t].hidden = 0;

    /* blast damage falls off with distance */
    near = unit_spawn("depot", 1300, -1, SIDE_SOVIET, 0);
    far = unit_spawn("depot", 1700, -1, SIDE_SOVIET, 0);
    w = units[near].hp;
    units_blast(1300, units[near].y - 2, 60, 100);
    before = w - units[near].hp;
    units_blast(1700 - 50, units[far].y - 2, 60, 100);
    CHECK(before > 0 && w - units[far].hp > 0 && before > w - units[far].hp, "a blast hurts most at its centre");
    w = units[far].hp;
    units_blast(1700 - 200, units[far].y - 2, 60, 100);
    CHECK(units[far].hp == w, "and not at all beyond its radius");

    CHECK(units_alive_with_tag(0xffff) == 0, "untagged units are not counted");
    unit_wreck(near);
    CHECK(!units[near].alive && units[near].tag == 0 && unit_at(1300, units[near].y - 2) < 0, "a wreck is scenery");
    CHECK(unit_damage(near, 100) == 0 && unit_hit(near, 100, 9, TO_FX(1), 0) == UH_RICOCHET,
          "a wreck takes no more damage");
    CHECK(unit_type_find("t34") >= 0 && unit_type_find("tiger") < 0, "unit types by name");
    CHECK(unit_spawn("tiger", 1500, 1, SIDE_SOVIET, 0) < 0, "unknown types are not spawned");
    game_end();
}

/* ---------------------------------------------------------------- main */

/* ---------------------------------------------------------------- replay */

/* fly a sortie of n ticks from an input function, recording it */
static u32 fly_recorded(int n, u32 (*input)(int tick), int view_w) {
    InputState in;
    u32 prev = 0;
    int t;
    replay_record_begin();
    for (t = 0; t < n; t++) {
        in.held = input(t);
        in.pressed = in.held & ~prev;
        prev = in.held;
        replay_record_tick(in.held, in.pressed, view_w);
        game.sim_view_w = view_w;
        game_tick(&in);
    }
    replay_record_end();
    return replay_last.crc;
}

static u32 sortie_input(int t) {
    if (t < 6)
        return ACT_PUSH | ACT_BRAKES;
    if (t > 40 && t < 44)
        return ACT_BOMB;
    if (t > 60 && t < 120)
        return ACT_FIRE | ACT_PULL;
    return t & 64 ? ACT_THR_UP : 0;
}

static u32 sortie_input2(int t) {
    return sortie_input(t) | (t == 90 ? ACT_FLIP : 0);
}

static void play_back(const Replay *r) {
    InputState in;
    int vw;
    replay_play_begin(r);
    while (replay_play_tick(&in, &vw)) {
        game.sim_view_w = vw;
        game_tick(&in);
    }
    replay_play_end();
}

static void start_sortie(void) {
    game_start("1-01", NULL);
    player_spawn_air(player.fl.def, 4420, world_surface_y(4420) - 420, 0, 2000);
}

static void test_airfield(void) {
    int i, de = 0, su = 0, towers = 0, flags = 0, hangars = 0;
    u32 r0;
    /* the home field at 100-700 is German, the one at 4150-5250 Soviet */
    CHECK(game_start("1-01", NULL), "start 1-01");
    CHECK(airfield_count() == 6, "a tower, a hangar and a flag at each of two fields");
    for (i = 0; i < airfield_count(); i++) {
        const char *name;
        int x, side;
        airfield_item(i, &name, &x, &side);
        if (side == AF_GERMAN) {
            de++;
            CHECK(x < 100 || (x > 700 && x < 900), "German scenery beside the home runway");
        } else {
            su++;
            CHECK(x < 4150 || x > 5250, "Soviet scenery beside the enemy runway, never on it");
        }
        towers += !strncmp(name, "tower_", 6);
        hangars += !strncmp(name, "hangar_", 7);
        flags += !strcmp(name, "flag");
        if (strcmp(name, "flag"))
            CHECK(!strcmp(name + strlen(name) - 2, side == AF_GERMAN ? "de" : "su"), "each side its own buildings");
    }
    CHECK(de == 3 && su == 3 && towers == 2 && hangars == 2 && flags == 2, "three items a side");
    /* scenery only: the simulation's random numbers are untouched */
    r0 = rng_state();
    airfield_build(mission.home_x0, mission.home_x1);
    CHECK(rng_state() == r0 && airfield_count() == 6, "building the scenery draws no random numbers");
    airfield_build(0, 0);
    su = 0;
    for (i = 0; i < airfield_count(); i++) {
        const char *name;
        int x, side;
        airfield_item(i, &name, &x, &side);
        su += side == AF_SOVIET;
    }
    CHECK(airfield_count() == 6 && su == 6, "without a home field every airfield is Soviet");
    game_end();
    CHECK(game_start("range", NULL), "start range");
    CHECK(airfield_count() == 3, "the range has only the home field");
    game_end();
}

static void test_replay(void) {
    static Replay copy;
    u32 crc, crc0;
    int i, ok;

    start_sortie();
    crc0 = replay_checksum();
    CHECK(crc0 == replay_checksum(), "the checksum is stable");
    crc = fly_recorded(200, sortie_input, 320);
    CHECK(crc != crc0, "the checksum follows the state");
    CHECK(replay_last.ticks == 200 && !replay_last.truncated, "200 ticks recorded");
    CHECK(replay_last.nevents < 20, "only changes of input are stored");
    for (i = 0, ok = 1; i < replay_last.nevents; i++)
        ok &= replay_last.ev[i].kind != 'i' || !(replay_last.ev[i].a & ~REPLAY_INPUT_MASK);
    CHECK(ok, "menu keys are not recorded");
    strcpy(replay_last.mission, "1-01");
    strcpy(replay_last.plane, "ju87b2");
    replay_last.air_x = 4420;
    replay_last.air_alt = 420;
    CHECK(replay_save(&replay_last, "build/test.rep"), "a replay is written");
    game_end();

    CHECK(replay_load(&copy, "build/test.rep"), "and read back");
    CHECK(copy.ticks == 200 && copy.crc == crc && copy.nevents == replay_last.nevents &&
          !strcmp(copy.mission, "1-01") && copy.air_x == 4420 && copy.air_alt == 420, "unchanged");
    for (i = 0, ok = 1; i < copy.nevents; i++)
        ok &= copy.ev[i].tick == replay_last.ev[i].tick && copy.ev[i].a == replay_last.ev[i].a &&
              copy.ev[i].b == replay_last.ev[i].b && copy.ev[i].kind == replay_last.ev[i].kind;
    CHECK(ok, "every event survives the file");

    start_sortie();
    play_back(&copy);
    CHECK(replay_checksum() == crc, "playback ends in the recorded state");
    game_end();

    /* the same start with one input changed ends elsewhere */
    start_sortie();
    CHECK(fly_recorded(200, sortie_input2, 320) != crc, "a different flight, a different checksum");
    game_end();

    /* the view width is part of the record */
    start_sortie();
    fly_recorded(50, sortie_input, 1920);
    CHECK(replay_last.nevents > 0 && replay_last.ev[0].kind == 'v' && replay_last.ev[0].a == 1920,
          "the view width is stored");
    game_end();

    CHECK(!replay_load(&copy, "build/no_such.rep"), "a missing file is refused");
    {
        FILE *f = fopen("build/test_bad.rep", "w");
        if (f) {
            fputs("# Stuka replay\nversion 99\nmission 1-01\nplane ju87b2\nticks 5\n", f);
            fclose(f);
        }
        CHECK(!replay_load(&copy, "build/test_bad.rep"), "another version is refused");
    }
}

int main(void) {
    memset(&no_input, 0, sizeof(no_input));
    save_defaults();
    if (!game_load_assets()) {
        printf("FAIL: cannot load the game data\n");
        return 1;
    }
    test_rng();
    test_ini();
    test_math();
    test_gfx();
    test_palette();
    test_world();
    test_weapons();
    test_player();
    test_effects();
    test_mission_events();
    test_units();
    test_save();
    test_keys();
    test_screens();
    test_replay();
    test_airfield();
    game_free_assets();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
