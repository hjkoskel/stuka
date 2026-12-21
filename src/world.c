/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "config.h"
#include "palette.h"
#include "gfx.h"
#include "rng.h"
#include "fixmath.h"

World world;

#define STRIP(x, sy) world.strip[(sy) * world.w + (x)]

/* ---------------------------------------------------------------- queries */

int world_material(int x, int y) {
    if (x < 0 || x >= world.w)
        return MAT_SOLID;              /* world edges are walls */
    if (y < STRIP_TOP)
        return MAT_AIR;
    if (y >= WORLD_H)
        return MAT_SOLID;
    return material[STRIP(x, y - STRIP_TOP)];
}

int world_ground_y(int x) {
    x = CLAMP(x, 0, world.w - 1);
    return world.ground[x];
}

int world_surface_y(int x) {
    x = CLAMP(x, 0, world.w - 1);
    return world.surface[x];
}

int world_surface_type(int x) {
    x = CLAMP(x, 0, world.w - 1);
    return world.surf_type[x];
}

int world_slope(int x) {
    return world_surface_y(x + 4) - world_surface_y(x - 4);
}

/* things standing on the ground that are not the ground: trees and wheat */
static int is_tree(u8 p) {
    return (p >= PAL_TREE && p < PAL_TREE + 8) || (p >= PAL_WHEAT && p < PAL_WHEAT + 8);
}

static void recalc_column(int x) {
    int sy;
    world.ground[x] = WORLD_H - 1;
    world.surface[x] = WORLD_H - 1;
    for (sy = 0; sy < STRIP_H; sy++) {
        if (STRIP(x, sy)) {
            world.ground[x] = (s16)(sy + STRIP_TOP);
            break;
        }
    }
    for (; sy < STRIP_H; sy++) {
        u8 p = STRIP(x, sy);
        if (p && !is_tree(p)) {
            world.surface[x] = (s16)(sy + STRIP_TOP);
            break;
        }
    }
}

/* ---------------------------------------------------------------- generation */

static int key_height(const TerrainDef *def, int x) {
    int i;
    if (def->nkeys == 0)
        return WORLD_H - 100;
    if (x <= def->keys[0].x)
        return def->keys[0].y;
    for (i = 1; i < def->nkeys; i++) {
        const TerrainKey *a = &def->keys[i - 1], *b = &def->keys[i];
        if (x <= b->x) {
            int span = b->x - a->x;
            if (span <= 0)
                return b->y;
            /* smoothstep between keys for rolling hills */
            {
                s32 t = (s32)(x - a->x) * 256 / span;
                s32 s = t * t * (768 - 2 * t) / 65536;
                return a->y + (b->y - a->y) * s / 256;
            }
        }
    }
    return def->keys[def->nkeys - 1].y;
}

static void put(int x, int y, u8 c) {
    int sy = y - STRIP_TOP;
    if (x < 0 || x >= world.w || sy < 0 || sy >= STRIP_H)
        return;
    STRIP(x, sy) = c;
}

static u8 get(int x, int y) {
    int sy = y - STRIP_TOP;
    if (x < 0 || x >= world.w || sy < 0 || sy >= STRIP_H)
        return 0;
    return STRIP(x, sy);
}

static void stamp_conifer(int x, int base) {
    int h = 10 + rng_range(8), y, w;
    for (y = 0; y < h; y++) {
        int yy = base - h + y;
        w = (y * 4) / h + (y > h - 3 ? 0 : 0);
        {
            int k;
            for (k = -w; k <= w; k++) {
                int shade = 2 + (k > 0) * 2 + rng_range(2) + (y * 2 / h);
                put(x + k, yy, (u8)(PAL_TREE + CLAMP(shade, 0, 7)));
            }
        }
    }
    put(x, base, PAL_WOOD + 6);
    put(x, base + 1, PAL_WOOD + 6);
}

static void stamp_leafy(int x, int base) {
    int r = 4 + rng_range(3), dx, dy;
    int cy = base - 3 - r;
    for (dy = -r; dy <= r; dy++) {
        for (dx = -r - 1; dx <= r + 1; dx++) {
            if (dx * dx * 4 / 5 + dy * dy <= r * r + rng_range(3)) {
                int shade = (dy + r) * 4 / (2 * r + 1) + (dx > 0) + rng_range(2);
                put(x + dx, cy + dy, (u8)(PAL_TREE + CLAMP(shade, 0, 7)));
            }
        }
    }
    for (dy = cy + r - 1; dy <= base + 1; dy++)
        put(x, dy, PAL_WOOD + 6);
}

static Image8 *make_cloud(int w, int h) {
    Image8 *img = image8_new(w, h);
    int n = 4 + w / 12, i, x, y;
    /* union of puffs, shaded top-light / bottom-grey */
    for (i = 0; i < n; i++) {
        int r = h / 4 + rng_range(h / 4 + 1);
        int cx = r + rng_range(MAX(1, w - 2 * r));
        int cy = h - r - rng_range(MAX(1, h / 3));
        for (y = cy - r; y <= cy + r; y++) {
            for (x = cx - r; x <= cx + r; x++) {
                int dx = x - cx, dy = y - cy;
                if (x < 0 || y < 0 || x >= w || y >= h)
                    continue;
                if (dx * dx + dy * dy <= r * r) {
                    int shade = (y * 6) / h + (dy > r / 2 ? 1 : 0);
                    u8 c = (u8)(PAL_CLOUD + CLAMP(shade, 0, 7));
                    u8 *p = &img->pix[y * w + x];
                    if (*p == 0 || *p > c)
                        *p = c;
                }
            }
        }
    }
    return img;
}

int world_build(const TerrainDef *def) {
    int x, y, i;

    world_free();
    world.w = CLAMP(def->width, SCREEN_W, MAX_LEVEL_W);
    world.strip = (u8 *)calloc((size_t)world.w * STRIP_H, 1);
    world.ground = (s16 *)malloc(sizeof(s16) * (size_t)world.w);
    world.surface = (s16 *)malloc(sizeof(s16) * (size_t)world.w);
    world.surf_type = (u8 *)calloc((size_t)world.w, 1);
    if (!world.strip || !world.ground || !world.surface || !world.surf_type)
        return 0;

    rng_seed(def->seed);

    for (i = 0; i < def->nsegs; i++)
        for (x = MAX(0, def->segs[i].x0); x < MIN(world.w, def->segs[i].x1); x++)
            world.surf_type[x] = (u8)def->segs[i].type;

    /* columns */
    {
        int wobble = 0, horizon_sum = 0;
        for (x = 0; x < world.w; x++) {
            int type = world.surf_type[x];
            int top = key_height(def, x);
            int water_top = top;

            if (type == SURF_GRASS || type == SURF_FIELD || type == SURF_WHEAT) {
                if (rng_range(6) == 0)
                    wobble += rng_range(3) - 1;
                wobble = CLAMP(wobble, -2, 2);
                top += wobble;
            } else {
                wobble = 0;
            }
            if (type == SURF_WATER) {
                /* river bed: parabola below the water line */
                int x0 = x, x1 = x, d;
                while (x0 > 0 && world.surf_type[x0 - 1] == SURF_WATER)
                    x0--;
                while (x1 < world.w - 1 && world.surf_type[x1 + 1] == SURF_WATER)
                    x1++;
                d = (x - x0) * (x1 - x) * 4 * 14 / MAX(1, (x1 - x0) * (x1 - x0));
                water_top = key_height(def, x0) + 3;
                top = water_top + 2 + d;
            }
            top = CLAMP(top, STRIP_TOP + 40, WORLD_H - 20);
            horizon_sum += top;

            for (y = water_top; y < top; y++)
                put(x, y, (u8)(PAL_WATER + (y - water_top < 2 ? rng_range(4) : 4 + MIN(3, (y - water_top) / 3))));

            for (y = top; y < WORLD_H; y++) {
                int d = y - top;
                u8 c;
                switch (type) {
                case SURF_RUNWAY:
                    if (d < 2)
                        c = (u8)(PAL_RUNWAY + d + ((x / 7 + d) % 9 == 0 ? 2 : 0));
                    else if (d < 4)
                        c = (u8)(PAL_SOIL + rng_range(2));
                    else
                        c = 0;
                    break;
                case SURF_ROAD:
                    c = d < 2 ? (u8)(PAL_ROAD + rng_range(2) + d) : 0;
                    break;
                case SURF_RAIL:
                    /* rail, sleepers, then a grey ballast bed */
                    if (d == 0)
                        c = (u8)(PAL_METAL + 2);
                    else if (d == 1)
                        c = (u8)((x % 4) < 2 ? PAL_WOOD + 6 : PAL_CONCRETE + 5);
                    else if (d < 5)
                        c = (u8)(PAL_CONCRETE + 3 + rng_range(3));
                    else
                        c = 0;
                    break;
                case SURF_FIELD:
                    c = d < 3 ? (u8)(PAL_SOIL + ((x / 3) & 1) * 2 + d) : 0;
                    break;
                case SURF_WHEAT:
                    c = d < 2 ? (u8)(PAL_WHEAT + 6 + d) : 0;
                    break;
                case SURF_WATER:
                    c = d < 3 ? (u8)(PAL_DSOIL + 2 + rng_range(3)) : 0;
                    break;
                default:
                    if (d == 0)
                        c = (u8)(PAL_GRASS + rng_range(2));
                    else if (d < 3)
                        c = (u8)(PAL_GRASS + 2 + rng_range(2));
                    else if (d < 5)
                        c = (u8)(rng_range(2) ? PAL_GRASS + 5 : PAL_SOIL + 1);
                    else
                        c = 0;
                    break;
                }
                if (!c) {
                    /* subsoil: soil getting darker with depth, some stones */
                    int depth_shade = MIN(7, d / 6);
                    if (d > 24)
                        c = (u8)(PAL_DSOIL + MIN(7, (d - 24) / 10 + rng_range(2)));
                    else
                        c = (u8)(PAL_SOIL + depth_shade / 2 + rng_range(3));
                    if (rng_range(90) == 0)
                        c = (u8)(PAL_CONCRETE + 4 + rng_range(3));
                }
                put(x, y, c);
            }
            if (type == SURF_WHEAT) {
                /* standing stalks, 2-4 px, in waves; brighter ears on top */
                int h = 2 + ((x * 7 + (x >> 3) * 3) % 5 == 0) + (fx_sin(ANG(x * 9)) > 0) +
                        (rng_range(4) == 0);
                for (y = 1; y <= h; y++)
                    put(x, top - y, (u8)(PAL_WHEAT + (y == h ? rng_range(2) : 2 + rng_range(3))));
            }
        }
        world.horizon_y = horizon_sum / MAX(1, world.w);
    }

    /* trees */
    for (i = 0; i < def->nsegs; i++) {
        const TerrainSeg *s = &def->segs[i];
        if (s->trees <= 0 || s->type != SURF_GRASS)
            continue;
        for (x = s->x0 + 4; x < s->x1 - 4; x += 3) {
            if (rng_range(300) < s->trees) {
                int base = key_height(def, x);
                int k;
                /* find the actual surface here */
                for (k = STRIP_TOP; k < WORLD_H; k++)
                    if (get(x, k)) {
                        base = k;
                        break;
                    }
                if (rng_range(3))
                    stamp_conifer(x, base);
                else
                    stamp_leafy(x, base);
                x += 3 + rng_range(6);
            }
        }
    }

    for (x = 0; x < world.w; x++)
        recalc_column(x);

    /* trench lines across the view: a narrow notch with a spoil parapet
       and some sandbags on the enemy side */
    for (i = 0; i < def->ntrenches; i++) {
        int tx = def->trench_x[i], top, k;
        if (tx < 3 || tx >= world.w - 3)
            continue;
        top = world.surface[tx];
        for (x = tx - 3; x <= tx + 3; x++)
            for (y = world.ground[x]; y < top; y++)
                put(x, y, 0);       /* clear wheat and grass */
        for (x = tx - 1; x <= tx + 1; x++)
            for (y = top; y < top + 5; y++)
                put(x, y, 0);
        for (k = 0; k < 2; k++) {
            put(tx - 2 - k, top - 1, (u8)(PAL_SOIL + 2 + k));
            put(tx + 2 + k, top - 1, (u8)(PAL_CONCRETE + 4));
        }
        put(tx + 2, top - 2, (u8)(PAL_CONCRETE + 3));
        for (x = tx - 4; x <= tx + 4; x++)
            recalc_column(x);
    }

    /* old shell holes */
    for (i = 0; i < def->ncrater_fields; i++) {
        int n;
        for (n = 0; n < def->crater_n[i]; n++) {
            int cx = def->crater_x0[i] + rng_range(MAX(1, def->crater_x1[i] - def->crater_x0[i]));
            if (cx < 8 || cx >= world.w - 8 || world.surf_type[cx] == SURF_WATER)
                continue;
            world_crater(cx, world.surface[cx], 2 + rng_range(4));
        }
    }

    /* smoke from burning villages and tanks, far away on the steppe */
    world.nsmoke = MIN(def->far_smoke, MAX_FAR_SMOKE);
    for (i = 0; i < world.nsmoke; i++) {
        world.smoke_x[i] = (s16)rng_range(1024);
        world.smoke_size[i] = (u8)(3 + rng_range(4));
    }

    /* parallax profiles */
    {
        s32 p1 = rng_range(360), p2 = rng_range(360), p3 = rng_range(360);
        for (i = 0; i < 1024; i++) {
            s32 a = ANG(i * 360 / 1024);
            s32 h = fx_sin(a * 2 + ANG(p1)) * 22 + fx_sin(a * 5 + ANG(p2)) * 9 +
                    fx_sin(a * 13 + ANG(p3)) * 3;
            world.hills_far[i] = (s16)(36 + h / Q14);
            h = fx_sin(a * 3 + ANG(p2)) * 8 + fx_sin(a * 11 + ANG(p1)) * 4;
            world.hills_near[i] = (s16)(14 + h / Q14 + ((i * 7919) % 5 == 0 ? 3 : 0) + (i % 3));
        }
    }

    /* clouds */
    world.ncl = 0;
    for (i = 0; i < def->clouds && i < MAX_CLOUDS; i++) {
        Cloud *c = &world.clouds[world.ncl++];
        int w = 40 + rng_range(70), h = 14 + rng_range(14);
        c->img = make_cloud(w, h);
        c->x = rng_range(world.w);
        c->y = def->cloud_top + rng_range(MAX(1, def->cloud_bottom - def->cloud_top));
        c->front = rng_range(3) == 0;
    }
    return 1;
}

void world_free(void) {
    int i;
    free(world.strip);
    free(world.ground);
    free(world.surface);
    free(world.surf_type);
    for (i = 0; i < world.ncl; i++)
        image8_free(world.clouds[i].img);
    memset(&world, 0, sizeof(world));
}

/* ---------------------------------------------------------------- damage */

void world_scorch(int x, int y, int r) {
    int dx, dy;
    for (dx = -r; dx <= r; dx++) {
        int cx = x + dx, top;
        if (cx < 0 || cx >= world.w)
            continue;
        if (fx_rand(r + 1) < ABS(dx))
            continue;
        top = world.surface[cx];
        if (ABS(top - y) > r)
            continue;
        for (dy = 0; dy < 2 + fx_rand(2); dy++) {
            u8 p = get(cx, top + dy);
            if (p && material[p] == MAT_SOLID)
                put(cx, top + dy, (u8)(PAL_SCORCH + fx_rand(4) + dy));
        }
    }
}

int world_crater(int x, int y, int r) {
    int dx, dy, water = 0;
    int cy = y - r / 3;

    if (world_material(x, y + 1) == MAT_WATER || world_material(x, y) == MAT_WATER)
        water = 1;

    for (dy = -r - 2; dy <= r + 2; dy++) {
        for (dx = -r - 2; dx <= r + 2; dx++) {
            int px = x + dx, py = cy + dy, d2 = dx * dx + dy * dy;
            u8 p = get(px, py);
            if (!p || material[p] == MAT_WATER)
                continue;
            if (d2 <= r * r) {
                put(px, py, 0);
            } else if (d2 <= (r + 2) * (r + 2)) {
                put(px, py, (u8)(PAL_SCORCH + fx_rand(5)));
            }
        }
    }
    /* loose things above the crater fall away: clear floating pixels */
    for (dx = -r - 2; dx <= r + 2; dx++) {
        int px = x + dx;
        if (px < 0 || px >= world.w)
            continue;
        recalc_column(px);
    }
    world_scorch(x, y, r * 2);
    return water;
}

/* ---------------------------------------------------------------- drawing */

void world_draw_sky(int cam_x, int cam_y) {
    int sy;
    int horizon = world.horizon_y > 0 ? world.horizon_y : WORLD_H - 100;
    (void)cam_x;

    for (sy = 0; sy < VIEW_H; sy++) {
        int wy = cam_y + sy;
        s32 f = (s32)CLAMP(wy, 0, horizon) * ((PAL_SKY_N - 1) * 16) / MAX(1, horizon);
        int idx = (int)(f >> 4), frac = (int)(f & 15);
        u8 a = (u8)(PAL_SKY + idx), b = (u8)(PAL_SKY + MIN(idx + 1, PAL_SKY_N - 1));
        u8 *row = &g_fb[sy * g_fb_w];
        int x;
        u8 pat[4];
        for (x = 0; x < 4; x++)
            pat[x] = DITHER_ON(x, sy, frac) ? b : a;
        for (x = 0; x < VIEW_W; x++)
            row[x] = pat[x & 3];
    }
}

/* Vertical parallax: a far layer moves 1/fdiv as fast as the world as
   the eye (the centre of the view) rises. The reference is the retro
   view (184 rows), where d is 0; a taller view has its eye higher. */
static int layer_oy(int cam_y, int fdiv) {
    int ref = world.horizon_y - (SCREEN_H - HUD_H) + 40;
    int d = VIEW_H / 2 - (SCREEN_H - HUD_H) / 2;
    return (cam_y + d) / fdiv + ref - ref / fdiv - d;
}

static void draw_layer(const s16 *prof, int cam_x, int cam_y, int fdiv, int base_y, u8 c0, int shades) {
    int sx;
    int oy = layer_oy(cam_y, fdiv);
    for (sx = 0; sx < VIEW_W; sx++) {
        int wx = (cam_x / fdiv + sx) & 1023;
        int top = base_y - prof[wx] - oy;
        int y;
        if (top >= VIEW_H)
            continue;
        if (top < 0)
            top = 0;
        for (y = top; y < VIEW_H; y++) {
            int shade = MIN(shades - 1, (y - top) / 6);
            g_fb[y * g_fb_w + sx] = (u8)(c0 + shade);
        }
    }
}

/* a smoke column on the far hills: puffs rising and leaning with the wind */
static void far_smoke(int i, int cam_x, int cam_y) {
    int oy = layer_oy(cam_y, 4);
    int wx = world.smoke_x[i], sx = (wx - cam_x / 4) & 1023;
    int base, k, size = world.smoke_size[i];
    if (sx > VIEW_W + 60)
        sx -= 1024;
    if (sx < -60 || sx > VIEW_W + 60)
        return;
    base = world.horizon_y + 10 - world.hills_far[wx & 1023] - oy;
    for (k = 0; k < 20; k++) {
        int t = (k * 3 + world.anim / 4 + i * 7) % 60;    /* puff age */
        int px = sx + t * t / 90, py = base - t * 2 / 3;
        int r = 1 + size * t / 60;
        int level = 14 - t * 10 / 60;
        if (py + r < 0 || py - r >= VIEW_H)
            continue;
        /* hazy with distance: the darker shades of the far hills */
        gfx_fill_circle_dither(px, py, r, (u8)(PAL_HILLS + 7 - t / 20), level);
    }
}

void world_draw_back(int cam_x, int cam_y) {
    int i;
    world.anim++;
    draw_layer(world.hills_far, cam_x, cam_y, 4, world.horizon_y + 10, PAL_HILLS, 3);
    for (i = 0; i < world.nsmoke; i++)
        far_smoke(i, cam_x, cam_y);
    draw_layer(world.hills_near, cam_x, cam_y, 2, world.horizon_y + 14, PAL_HILLS + 4, 4);

    /* clouds behind the aircraft */
    for (i = 0; i < world.ncl; i++) {
        Cloud *c = &world.clouds[i];
        if (c->front)
            continue;
        if (c->x - cam_x > VIEW_W || c->x + c->img->w - cam_x < 0)
            continue;
        gfx_blit(c->img, c->x - cam_x, c->y - cam_y);
    }
}

void world_draw_terrain(int cam_x, int cam_y) {
    int sy;
    for (sy = 0; sy < VIEW_H; sy++) {
        int wy = cam_y + sy, ty, x;
        const u8 *src;
        u8 *dst;
        if (wy < STRIP_TOP || wy >= WORLD_H)
            continue;
        ty = wy - STRIP_TOP;
        src = &world.strip[ty * world.w];
        dst = &g_fb[sy * g_fb_w];
        for (x = 0; x < VIEW_W; x++) {
            int wx = cam_x + x;
            u8 p;
            if (wx < 0 || wx >= world.w)
                continue;
            p = src[wx];
            if (p)
                dst[x] = p;
        }
    }
}

void world_draw_front(int cam_x, int cam_y) {
    int i;
    for (i = 0; i < world.ncl; i++) {
        Cloud *c = &world.clouds[i];
        if (!c->front)
            continue;
        if (c->x - cam_x > VIEW_W || c->x + c->img->w - cam_x < 0)
            continue;
        gfx_blit_dither(c->img, c->x - cam_x, c->y - cam_y, 11);
    }
}
