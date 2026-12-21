/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* world.h -- terrain, sky, parallax layers and clouds */

#ifndef STUKA_WORLD_H
#define STUKA_WORLD_H

#include "types.h"
#include "plat.h"

#define SURF_GRASS  0
#define SURF_RUNWAY 1
#define SURF_ROAD   2
#define SURF_WATER  3
#define SURF_FIELD  4
#define SURF_RAIL   5
#define SURF_WHEAT  6     /* a field with standing wheat */

#define MAX_TKEYS   128
#define MAX_TSEGS   64
#define MAX_CLOUDS  64
#define MAX_TFEAT   64
#define MAX_FAR_SMOKE 8

typedef struct {
    int x, y;
} TerrainKey;

typedef struct {
    int x0, x1;
    int type;          /* SURF_* */
    int trees;         /* tree density 0..100 (per 100 px) */
} TerrainSeg;

typedef struct {
    int width;
    u32 seed;
    int nkeys;
    TerrainKey keys[MAX_TKEYS];
    int nsegs;
    TerrainSeg segs[MAX_TSEGS];
    int clouds;        /* number of clouds */
    int cloud_top, cloud_bottom;
    /* battlefield: old shell holes over ranges, trench lines, and smoke
       columns on the horizon */
    int ncrater_fields;
    int crater_x0[MAX_TFEAT], crater_x1[MAX_TFEAT], crater_n[MAX_TFEAT];
    int ntrenches;
    int trench_x[MAX_TFEAT];
    int far_smoke;
} TerrainDef;

typedef struct {
    int x, y;          /* world position of top-left */
    int front;         /* 1 = drawn in front of aircraft (dithered) */
    Image8 *img;
} Cloud;

typedef struct {
    int w;
    u8 *strip;         /* w * STRIP_H palette indices, 0 = air */
    s16 *ground;       /* first solid or water pixel per column (incl. trees) */
    s16 *surface;      /* ground without trees */
    u8 *surf_type;     /* SURF_* per column */
    s16 hills_far[1024];
    s16 hills_near[1024];
    int horizon_y;     /* average ground level */
    int ncl;
    Cloud clouds[MAX_CLOUDS];
    int nsmoke;
    s16 smoke_x[MAX_FAR_SMOKE];   /* far parallax columns, 0..1023 */
    u8 smoke_size[MAX_FAR_SMOKE];
    int anim;
} World;

extern World world;

int  world_build(const TerrainDef *def);
void world_free(void);

int  world_material(int x, int y);     /* MAT_* at world pixel */
int  world_ground_y(int x);            /* incl. trees */
int  world_surface_y(int x);           /* bare ground */
int  world_surface_type(int x);
int  world_slope(int x);               /* surface height difference over 8 px */

/* Blast a crater of radius r at world (x, y). Returns 1 if water. */
int  world_crater(int x, int y, int r);
void world_scorch(int x, int y, int r);

void world_draw_sky(int cam_x, int cam_y);
void world_draw_back(int cam_x, int cam_y);
void world_draw_terrain(int cam_x, int cam_y);
void world_draw_front(int cam_x, int cam_y);

#endif
