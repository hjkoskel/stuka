/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* airfield.c -- towers, hangars and flags beside the runways. */

#include <stdlib.h>
#include "airfield.h"
#include "world.h"
#include "sprite.h"
#include "gfx.h"
#include "palette.h"
#include "config.h"

#define MAX_AF_ITEMS 24
#define POLE_H 30          /* flagpole height, px */
#define GAP 8              /* between buildings, and from the runway */

enum { IT_TOWER, IT_HANGAR, IT_FLAG };

typedef struct {
    const Sprite *spr;     /* NULL for the flagpole */
    const char *name;
    int x, y;              /* foot: centre of the base, world */
    int side;              /* AF_* */
} Item;

static Item items[MAX_AF_ITEMS];
static int nitems = 0;
static const Sprite *flags[2][2];

static const char *const names[2][3] = {
    { "tower_de", "hangar_de", "flag" },
    { "tower_su", "hangar_su", "flag" }
};

static int item_width(int side, int kind) {
    const Sprite *s;
    if (kind == IT_FLAG)
        return 3;
    s = sprite_get(names[side][kind]);
    return s ? s->img->w : 0;
}

/* Can something w wide stand with its left edge at x0? Dry, not on a
   runway, and level enough. Returns the base y, or -1. */
static int footing(int x0, int w) {
    int x, lo = 1 << 30, hi = -1;
    if (x0 < 4 || x0 + w > world.w - 4 || w <= 0)
        return -1;
    for (x = x0; x < x0 + w; x++) {
        int t = world.surf_type[x], y = world.surface[x];
        if (t == SURF_WATER || t == SURF_RUNWAY || t == SURF_RAIL)
            return -1;
        lo = MIN(lo, y);
        hi = MAX(hi, y);
    }
    if (hi - lo > 8)
        return -1;
    return hi + 1;          /* sunk into the lowest point: never floating */
}

/* Put a row of items beyond one end of a runway, going outward from
   edge (dir +1 right, -1 left). Returns 1 if all of them fit. */
static int place_row(int edge, int dir, int side, const int *kinds, int n) {
    Item row[4];
    int i, x = edge + dir * GAP;
    for (i = 0; i < n; i++) {
        int w = item_width(side, kinds[i]);
        int x0 = dir > 0 ? x : x - w, y = footing(x0, w);
        if (y < 0)
            return 0;
        row[i].spr = kinds[i] == IT_FLAG ? NULL : sprite_get(names[side][kinds[i]]);
        row[i].name = names[side][kinds[i]];
        row[i].x = x0 + w / 2;
        row[i].y = y;
        row[i].side = side;
        x += dir * (w + GAP);
    }
    for (i = 0; i < n && nitems < MAX_AF_ITEMS; i++)
        items[nitems++] = row[i];
    return 1;
}

static void place_field(int x0, int x1, int side) {
    /* the flag and the tower at the far end, the hangar at the near
       one; whatever does not fit goes to the other end, else nowhere */
    static const int tower_row[2] = { IT_FLAG, IT_TOWER }, hangar_row[1] = { IT_HANGAR };
    static const int all_row[3] = { IT_FLAG, IT_TOWER, IT_HANGAR };
    int t_right = place_row(x1, 1, side, tower_row, 2);
    if (!t_right && !place_row(x0, -1, side, tower_row, 2))
        return;
    if (place_row(t_right ? x0 : x1, t_right ? -1 : 1, side, hangar_row, 1))
        return;
    /* the hangar's end is blocked: beyond the tower instead */
    nitems -= 2;
    if (!place_row(t_right ? x1 : x0, t_right ? 1 : -1, side, all_row, 3))
        place_row(t_right ? x1 : x0, t_right ? 1 : -1, side, tower_row, 2);
}

void airfield_build(int home_x0, int home_x1) {
    static const char *const flag_names[2][2] = { { "flag_de0", "flag_de1" }, { "flag_su0", "flag_su1" } };
    int x = 0, side, f;
    nitems = 0;
    for (side = 0; side < 2; side++)
        for (f = 0; f < 2; f++)
            flags[side][f] = sprite_get(flag_names[side][f]);
    if (!world.surf_type)
        return;
    while (x < world.w) {
        int x0;
        if (world.surf_type[x] != SURF_RUNWAY) {
            x++;
            continue;
        }
        x0 = x;
        while (x < world.w && world.surf_type[x] == SURF_RUNWAY)
            x++;
        if (x - x0 < 150)
            continue;               /* a strip of concrete, not a field */
        side = home_x1 > home_x0 && x0 < home_x1 && x > home_x0 ? AF_GERMAN : AF_SOVIET;
        place_field(x0, x, side);
    }
}

int airfield_count(void) {
    return nitems;
}

void airfield_item(int i, const char **sprite, int *x, int *side) {
    *sprite = items[i].name;
    *x = items[i].x;
    *side = items[i].side;
}

void airfield_draw(int cam_x, int cam_y, int tick) {
    int i;
    for (i = 0; i < nitems; i++) {
        const Item *it = &items[i];
        int sx = it->x - cam_x, sy = it->y - cam_y;
        if (sx < -64 || sx > VIEW_W + 64 || sy < -8 || sy > VIEW_H + 64)
            continue;
        if (it->spr) {
            gfx_blit(it->spr->img, sx - it->spr->px, sy - it->spr->py);
        } else {
            /* flagpole with a gilded knob, and the flag flying off it */
            const Sprite *fl = flags[it->side][((tick / 12) + (it->x >> 3)) & 1];
            gfx_vline(sx, sy - POLE_H, sy, PAL_METAL + 2);
            gfx_vline(sx + 1, sy - POLE_H, sy, PAL_METAL + 5);
            gfx_pixel(sx, sy - POLE_H - 1, PAL_LW + 6);
            gfx_pixel(sx + 1, sy - POLE_H - 1, PAL_LW + 6);
            if (fl)
                gfx_blit(fl->img, sx + 2, sy - POLE_H + 1);
        }
    }
}
