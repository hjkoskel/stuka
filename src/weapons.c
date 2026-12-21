/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 *
 * Bomb ballistics follow do_bombs() in Triplane Classic,
 * Copyright (C) 1996,1997,2009  Dodekaedron Software Creations Oy,
 * also licensed under the GNU GPL version 3 or later.
 */

#include <string.h>
#include "weapons.h"
#include "sprite.h"
#include "gfx.h"
#include "palette.h"
#include "world.h"
#include "flight.h"
#include "fixmath.h"
#include "effects.h"
#include "units.h"
#include "game.h"
#include "infantry.h"
#include "fighters.h"
#include "config.h"

const BombType bomb_types[] = {
    /* id       mass radius dmg  crater big */
    { "SC50",     5,   10,   90,   5,  0 },
    { "SC250",   25,   20,  240,   9,  1 },
    { "SC500",   50,   28,  420,  12,  1 },
    { "SC1000", 100,   38,  720,  16,  1 },
    { "FAB100",  10,   12,   90,   6,  0 },   /* the Il-2's bombs */
    { "", 0, 0, 0, 0, 0 }
};

Projectile proj[MAX_PROJ];

static RotSprite bomb_rot[2];
static int have_rot = 0;

int bomb_type_find(const char *id) {
    int i;
    for (i = 0; bomb_types[i].id[0]; i++)
        if (!strcmp(bomb_types[i].id, id))
            return i;
    return -1;
}

int weapons_init(void) {
    Sprite *s1 = sprite_get("sc50"), *s2 = sprite_get("sc500");
    if (!s1 || !s2)
        return 0;
    rot_build(&bomb_rot[0], s1->img, s1->px, s1->py, 0, 256);
    rot_build(&bomb_rot[1], s2->img, s2->px, s2->py, 0, 256);
    have_rot = 1;
    return 1;
}

void weapons_free(void) {
    if (have_rot) {
        rot_free(&bomb_rot[0]);
        rot_free(&bomb_rot[1]);
        have_rot = 0;
    }
}

void weapons_clear(void) {
    memset(proj, 0, sizeof(proj));
}

static int last_alloc = -1;

static Projectile *alloc_proj(void) {
    int i;
    for (i = 0; i < MAX_PROJ; i++)
        if (!proj[i].type) {
            memset(&proj[i], 0, sizeof(Projectile));
            last_alloc = i;
            return &proj[i];
        }
    last_alloc = -1;
    return NULL;
}

int fire_bullet(s32 x, s32 y, s32 vx, s32 vy, int owner, int damage, int pen, int life) {
    Projectile *p = alloc_proj();
    if (!p)
        return 0;
    p->type = PROJ_BULLET;
    p->owner = (u8)owner;
    p->kind = (u8)damage;
    p->pen = (u8)pen;
    p->x = x;
    p->y = y;
    p->vx = vx;
    p->vy = vy;
    p->life = (s16)life;
    return 1;
}

int fire_shell(s32 x, s32 y, s32 vx, s32 vy, int damage, int radius, int fuse) {
    Projectile *p = alloc_proj();
    if (!p)
        return 0;
    p->type = PROJ_SHELL;
    p->owner = OWNER_ENEMY;
    p->kind = (u8)MIN(255, damage);
    p->burst = (u8)radius;
    p->x = x;
    p->y = y;
    p->vx = vx;
    p->vy = vy;
    p->life = (s16)MAX(2, fuse);
    return 1;
}

int drop_bomb(s32 x, s32 y, s32 vx, s32 vy, int type, int owner, int dive) {
    Projectile *p = alloc_proj();
    if (!p)
        return -1;
    p->type = PROJ_BOMB;
    p->owner = (u8)owner;
    p->kind = (u8)type;
    p->x = x;
    p->y = y;
    p->vx = vx;
    p->vy = vy;
    p->life = 30 * 30;
    p->release_dive = dive;
    return last_alloc;
}

void bomb_crutch(int index, s32 dx, s32 dy, int ticks) {
    if (index < 0 || index >= MAX_PROJ || proj[index].type != PROJ_BOMB)
        return;
    proj[index].crutch = (s16)ticks;
    proj[index].cdx = dx;
    proj[index].cdy = dy;
}

int predict_shot(s32 x, s32 y, s32 vx, s32 vy, int life, int pen, int *ix, int *iy, int *pen_left) {
    Projectile p;
    int age, step, steps, u = -2;
    memset(&p, 0, sizeof(p));
    p.pen = (u8)pen;
    for (age = 1; age <= life; age++) {
        p.age = (s16)age;
        steps = 1 + (ABS(vx) + ABS(vy)) / TO_FX(3);
        for (step = 0; step < steps; step++) {
            x += vx / steps;
            y += vy / steps;
            u = unit_at(FX_INT(x), FX_INT(y));
            if (u >= 0)
                goto done;
            if (world_material(FX_INT(x), FX_INT(y)) != MAT_AIR) {
                u = -1;
                goto done;
            }
            u = -2;
        }
        vy += G_FALL / 2;
    }
done:
    *ix = FX_INT(x);
    *iy = FX_INT(y);
    *pen_left = proj_penetration(&p);
    return u;
}

void predict_impact(s32 x, s32 y, s32 vx, s32 vy, int *ix, int *iy) {
    int i;
    for (i = 0; i < 600; i++) {
        vy += G_FALL;
        x += vx;
        y += vy;
        if (FX_INT(y) >= STRIP_TOP && world_material(FX_INT(x), FX_INT(y)) != MAT_AIR)
            break;
    }
    *ix = FX_INT(x);
    *iy = FX_INT(y);
}

int proj_penetration(const Projectile *p) {
    if (p->pen < 4)
        return p->pen;
    return MAX(PEN_MIN, p->pen - p->age / PEN_FADE);
}

static void bullet_tick(Projectile *p) {
    int step, steps;
    /* move in sub-steps so fast bullets don't skip thin targets */
    steps = 1 + (ABS(p->vx) + ABS(p->vy)) / TO_FX(3);
    for (step = 0; step < steps; step++) {
        int x, y, mat, u;
        p->x += p->vx / steps;
        p->y += p->vy / steps;
        x = FX_INT(p->x);
        y = FX_INT(p->y);
        if (p->owner == OWNER_PLAYER) {
            u = unit_at(x, y);
            if (u >= 0) {
                game_bullet_hit_unit(u, p->kind, proj_penetration(p), p->vx, p->vy);
                p->type = 0;
                return;
            }
            u = infantry_at(x, y);
            if (u >= 0) {
                infantry_kill(u, 1);
                p->type = 0;
                return;
            }
            u = fighter_at(p->x, p->y, SIDE_SOVIET);
            if (u >= 0) {
                fighter_hit(u, p->kind);
                p->type = 0;
                return;
            }
        } else if (p->owner == OWNER_ESCORT) {
            /* an escort's bullets: Soviet fighters only */
            u = fighter_at(p->x, p->y, SIDE_SOVIET);
            if (u >= 0) {
                fighter_hit_by(u, p->kind, OWNER_ESCORT);
                p->type = 0;
                return;
            }
        } else if (game_point_hits_player(p->x, p->y)) {
            if (p->type == PROJ_SHELL) {
                game_flak_burst(p->x, p->y, p->burst, p->kind, 1);
            } else {
                game_bullet_hits_player(p->x, p->y, p->kind);
            }
            p->type = 0;
            return;
        } else if ((u = fighter_at(p->x, p->y, SIDE_GERMAN)) >= 0) {
            /* Soviet fire, guns or flak, finds an escort */
            fighter_hit_by(u, p->kind, OWNER_ENEMY);
            p->type = 0;
            return;
        }
        mat = world_material(x, y);
        if (mat != MAT_AIR) {
            if (mat == MAT_WATER)
                fx_debris(p->x, p->y - TO_FX(1), 2, 120, PAL_CLOUD + 1);
            else
                fx_dust(p->x, p->y - TO_FX(1), 2);
            p->type = 0;
            return;
        }
    }
    if (p->type == PROJ_BULLET)
        p->vy += G_FALL / 2;
}

static void bomb_tick(Projectile *p) {
    int x, y, mat, u, step;
    if (p->crutch > 0) {
        /* the trapeze swings the bomb down and away from the fuselage */
        p->x += p->cdx;
        p->y += p->cdy;
        p->crutch--;
    }
    for (step = 0; step < 2; step++) {
        p->x += p->vx / 2;
        p->y += p->vy / 2;
        x = FX_INT(p->x);
        y = FX_INT(p->y);
        u = unit_at(x, y);
        mat = world_material(x, y);
        if (u >= 0 || mat != MAT_AIR || y >= WORLD_H - 1) {
            p->type = 0;
            if (p->owner == OWNER_ENEMY)
                game_enemy_bomb_impact(x, y, p->kind, u, mat == MAT_WATER);
            else
                game_bomb_impact(x, y, p->kind, u, mat == MAT_WATER, p->release_dive);
            return;
        }
    }
    p->vy += G_FALL;
    if (p->x < 0 || FX_INT(p->x) >= world.w)
        p->type = 0;
}

void weapons_tick(void) {
    int i;
    for (i = 0; i < MAX_PROJ; i++) {
        Projectile *p = &proj[i];
        if (!p->type)
            continue;
        p->age++;
        if (p->age > p->life) {
            if (p->type == PROJ_SHELL)
                game_flak_burst(p->x, p->y, p->burst, p->kind, 0);
            p->type = 0;
            continue;
        }
        if (p->type == PROJ_BULLET || p->type == PROJ_SHELL)
            bullet_tick(p);
        else
            bomb_tick(p);
    }
}

void weapons_draw(int cam_x, int cam_y) {
    int i;
    for (i = 0; i < MAX_PROJ; i++) {
        Projectile *p = &proj[i];
        int sx, sy;
        if (!p->type)
            continue;
        sx = FX_INT(p->x) - cam_x;
        sy = FX_INT(p->y) - cam_y;
        if (sx < -20 || sx > VIEW_W + 20 || sy < -20 || sy > VIEW_H + 20)
            continue;
        if (p->type == PROJ_SHELL) {
            gfx_pixel(sx, sy, PAL_TRACER + 1);
            gfx_pixel(sx - FX_INT(p->vx) / 4, sy - FX_INT(p->vy) / 4, PAL_TRACER + 2);
        } else if (p->type == PROJ_BULLET) {
            /* short tracer streak */
            int tx = FX_INT(p->x - p->vx / 2) - cam_x, ty = FX_INT(p->y - p->vy / 2) - cam_y;
            gfx_line(tx, ty, sx, sy, (u8)(p->owner != OWNER_ENEMY ? PAL_TRACER + 1 : PAL_TRACER + 2));
            gfx_pixel(sx, sy, PAL_TRACER);
        } else if (have_rot) {
            s32 a = fx_atan2(-p->vy, p->vx);
            rot_draw(&bomb_rot[bomb_types[p->kind].big ? 1 : 0], a, sx, sy);
        } else {
            gfx_fill_rect(sx - 1, sy - 1, 3, 3, PAL_LW + 11);
        }
    }
}
