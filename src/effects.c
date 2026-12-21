/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <string.h>
#include "effects.h"
#include "gfx.h"
#include "palette.h"
#include "rng.h"
#include "world.h"
#include "flight.h"
#include "config.h"

typedef struct {
    u8 type;
    u8 color;
    s16 size;
    s16 age, life;
    s32 x, y, vx, vy;
} Effect;

static Effect fx[MAX_EFFECTS];
static int fx_next = 0;

int fx_shake = 0;
int fx_flash_level = 0;
int fx_hurt = 0;

void effects_clear(void) {
    memset(fx, 0, sizeof(fx));
    fx_shake = 0;
    fx_flash_level = 0;
    fx_hurt = 0;
}

static Effect *alloc_fx(int type) {
    int i;
    for (i = 0; i < MAX_EFFECTS; i++) {
        int k = (fx_next + i) % MAX_EFFECTS;
        if (!fx[k].type) {
            fx_next = (k + 1) % MAX_EFFECTS;
            memset(&fx[k], 0, sizeof(Effect));
            fx[k].type = (u8)type;
            return &fx[k];
        }
    }
    /* pool full: overwrite the oldest-ish slot so new effects still show */
    fx_next = (fx_next + 1) % MAX_EFFECTS;
    memset(&fx[fx_next], 0, sizeof(Effect));
    fx[fx_next].type = (u8)type;
    return &fx[fx_next];
}

void fx_smoke(s32 x, s32 y, int size, int dark) {
    Effect *e = alloc_fx(FX_SMOKE);
    e->x = x;
    e->y = y;
    e->vx = fx_rand(41) - 20 + 24;      /* drift with the wind */
    e->vy = -40 - fx_rand(40);
    e->size = (s16)size;
    e->life = (s16)(50 + fx_rand(40) + size * 4);
    e->color = (u8)(dark ? PAL_SMOKE + 4 : PAL_SMOKE);
}

void fx_flak(s32 x, s32 y, int size) {
    Effect *e = alloc_fx(FX_FLAK);
    e->x = x;
    e->y = y;
    e->vx = 10 + fx_rand(10);
    e->vy = -3;
    e->size = (s16)size;
    e->life = (s16)(140 + fx_rand(60));
    e->color = PAL_FLAK;
}

void fx_debris(s32 x, s32 y, int count, int speed, u8 color) {
    int i;
    for (i = 0; i < count; i++) {
        Effect *e = alloc_fx(FX_DEBRIS);
        e->x = x;
        e->y = y;
        e->vx = (fx_rand(2 * speed + 1) - speed);
        e->vy = -fx_rand(speed + 1) - speed / 3;
        e->life = (s16)(40 + fx_rand(50));
        e->color = color ? color : (u8)(PAL_DSOIL + fx_rand(6));
        e->size = (s16)(fx_rand(4) == 0 ? 2 : 1);
    }
}

void fx_explosion(s32 x, s32 y, int size) {
    Effect *e = alloc_fx(FX_EXPLOSION);
    int i;
    e->x = x;
    e->y = y;
    e->size = (s16)size;
    e->life = (s16)(10 + size / 2);
    /* secondary fireballs */
    for (i = 0; i < size / 6; i++) {
        Effect *s = alloc_fx(FX_EXPLOSION);
        s->x = x + TO_FX(fx_rand(size + 1) - size / 2);
        s->y = y - TO_FX(fx_rand(size / 2 + 1));
        s->size = (s16)(size / 2 + fx_rand(size / 3 + 1));
        s->life = (s16)(8 + fx_rand(8));
        s->age = (s16)(-fx_rand(6));
    }
    for (i = 0; i < 2 + size / 5; i++)
        fx_smoke(x + TO_FX(fx_rand(size + 1) - size / 2), y - TO_FX(fx_rand(size / 2 + 1)), size / 3 + 3, 1);
    fx_debris(x, y, 6 + size, 300 + size * 20, 0);
    for (i = 0; i < size / 3; i++) {
        Effect *f = alloc_fx(FX_FLAME);
        f->x = x;
        f->y = y;
        f->vx = fx_rand(400) - 200;
        f->vy = -fx_rand(300) - 100;
        f->life = (s16)(14 + fx_rand(14));
    }
    fx_shake = MAX(fx_shake, size / 3);
    fx_flash_level = MAX(fx_flash_level, size * 3);
}

void fx_splash(s32 x, s32 y, int size) {
    int i;
    for (i = 0; i < size * 3; i++) {
        Effect *e = alloc_fx(FX_DEBRIS);
        e->x = x + TO_FX(fx_rand(size + 1) - size / 2);
        e->y = y;
        e->vx = fx_rand(160) - 80;
        e->vy = -200 - fx_rand(100 + size * 30);
        e->life = (s16)(40 + fx_rand(30));
        e->color = (u8)(fx_rand(3) ? PAL_CLOUD + fx_rand(3) : PAL_WATER + 1);
        e->size = 1;
    }
    fx_smoke(x, y, size / 2 + 2, 0);
}

void fx_dust(s32 x, s32 y, int size) {
    Effect *e = alloc_fx(FX_DUST);
    e->x = x;
    e->y = y;
    e->size = (s16)size;
    e->life = (s16)(16 + fx_rand(10));
    e->vy = -30;
}

void fx_fire(s32 x, s32 y, int width, int ticks) {
    Effect *e = alloc_fx(FX_FIRE);
    e->x = x;
    e->y = y;
    e->size = (s16)width;
    e->life = (s16)ticks;
}

void fx_flash(s32 x, s32 y) {
    Effect *e = alloc_fx(FX_FLASH);
    e->x = x;
    e->y = y;
    e->life = 2;
}

void fx_spark(s32 x, s32 y) {
    Effect *e = alloc_fx(FX_SPARK);
    e->x = x;
    e->y = y;
    e->vx = fx_rand(200) - 100;
    e->vy = -fx_rand(200);
    e->life = (s16)(6 + fx_rand(6));
}

static const char *const label_text[] = { "", "RICOCHET", "HIT", "KILL" };
static const u8 label_color[] = { 0, C_LGREY, C_WHITE, C_YELLOW };

void fx_label(s32 x, s32 y, int label) {
    Effect *e = NULL;
    int i;
    /* a new word over the same target replaces the old one */
    for (i = 0; i < MAX_EFFECTS && !e; i++)
        if (fx[i].type == FX_LABEL && ABS(FX_INT(fx[i].x - x)) < 16 && ABS(FX_INT(fx[i].y - y)) < 24)
            e = &fx[i];
    if (e)
        memset(e, 0, sizeof(*e));
    else
        e = alloc_fx(FX_LABEL);
    e->type = FX_LABEL;
    e->x = x;
    e->y = y;
    e->vy = -64;
    e->size = (s16)label;
    e->life = 40;
}

void fx_ricochet(s32 x, s32 y, s32 vx, s32 vy) {
    Effect *e = alloc_fx(FX_RICOCHET);
    e->x = x;
    e->y = y;
    e->vx = vx;
    e->vy = vy;
    e->life = (s16)(10 + fx_rand(6));
    fx_spark(x, y);
    fx_spark(x, y);
}

void effects_tick(void) {
    int i;
    for (i = 0; i < MAX_EFFECTS; i++) {
        Effect *e = &fx[i];
        if (!e->type)
            continue;
        e->age++;
        if (e->age >= e->life) {
            e->type = 0;
            continue;
        }
        if (e->age < 0)
            continue;
        switch (e->type) {
        case FX_SMOKE:
        case FX_FLAK:
            e->x += e->vx;
            e->y += e->vy;
            e->vy = e->vy * 31 / 32;
            break;
        case FX_DEBRIS:
        case FX_FLAME:
        case FX_SPARK:
            e->vy += G_FALL;
            e->x += e->vx;
            e->y += e->vy;
            if (world_material(FX_INT(e->x), FX_INT(e->y)) != MAT_AIR) {
                if (e->type == FX_DEBRIS && e->vy > 200) {
                    e->vy = -e->vy / 3;
                    e->vx /= 2;
                    e->y -= TO_FX(1);
                } else {
                    e->vx = 0;
                    e->vy = 0;
                    e->y -= TO_FX(1);
                }
            }
            if (e->type == FX_FLAME && (e->age & 3) == 0)
                fx_smoke(e->x, e->y, 2, 1);
            break;
        case FX_DUST:
            e->y += e->vy;
            break;
        case FX_LABEL:
            if (e->age < 16)
                e->y += e->vy;
            break;
        case FX_RICOCHET:
            e->vy += G_FALL;
            e->x += e->vx;
            e->y += e->vy;
            break;
        case FX_FIRE:
            if ((e->age & 1) == 0) {
                Effect *f = alloc_fx(FX_FLAME);
                f->x = e->x + TO_FX(fx_rand(e->size + 1) - e->size / 2);
                f->y = e->y;
                f->vx = fx_rand(60) - 30;
                f->vy = -120 - fx_rand(120);
                f->life = (s16)(6 + fx_rand(8));
            }
            if ((e->age % 6) == 0)
                fx_smoke(e->x + TO_FX(fx_rand(e->size + 1) - e->size / 2), e->y - TO_FX(4),
                         3 + e->size / 4, 1);
            break;
        default:
            break;
        }
    }
    if (fx_shake > 0)
        fx_shake--;
    if (fx_flash_level > 0)
        fx_flash_level = fx_flash_level * 3 / 4 - 1;
    if (fx_hurt > 0)
        fx_hurt = MAX(0, fx_hurt * 4 / 5 - 2);
}

void effects_draw(int cam_x, int cam_y) {
    int pass, i;
    /* pass 0: smoke (behind), pass 1: everything else; labels are drawn
       by effects_draw_labels() */
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < MAX_EFFECTS; i++) {
            Effect *e = &fx[i];
            int sx, sy, t;
            if (!e->type || e->age < 0)
                continue;
            if ((e->type == FX_SMOKE || e->type == FX_DUST) != (pass == 0) ||
                (e->type == FX_LABEL) != (pass == 2))
                continue;
            sx = FX_INT(e->x) - cam_x;
            sy = FX_INT(e->y) - cam_y;
            if (sx < -40 || sx > VIEW_W + 40 || sy < -40 || sy > VIEW_H + 40)
                continue;
            t = e->age * 256 / MAX(1, e->life);   /* 0..255 progress */
            switch (e->type) {
            case FX_SMOKE: {
                int r = e->size + e->age / 6;
                int level = 14 - t * 14 / 256;
                u8 c = (u8)(e->color + MIN(3, t / 64));
                gfx_fill_circle_dither(sx, sy, r, c, level);
                if (level > 6)
                    gfx_fill_circle_dither(sx - r / 3, sy - r / 3, r / 2, (u8)(c > PAL_SMOKE ? c - 1 : c), level - 4);
                break;
            }
            case FX_FLAK: {
                if (e->age < 3) {
                    gfx_fill_circle(sx, sy, e->size / 3 + 1, (u8)(PAL_FIRE + 6));
                    gfx_fill_circle(sx, sy, e->size / 5, (u8)PAL_FIRE);
                } else {
                    int r = e->size / 3 + MIN(e->size / 3, e->age / 12);
                    int level = 16 - t * 16 / 256;
                    gfx_fill_circle_dither(sx, sy, r, (u8)(PAL_FLAK + 2 + t / 64), level);
                    gfx_fill_circle_dither(sx + r / 2, sy - r / 3, r * 2 / 3, (u8)(PAL_FLAK + 4), level - 2);
                    gfx_fill_circle_dither(sx - r / 2, sy + r / 4, r / 2, (u8)(PAL_FLAK + 1), level - 3);
                }
                break;
            }
            case FX_DUST: {
                int r = e->size / 2 + e->age / 2;
                gfx_fill_circle_dither(sx, sy, r, (u8)(PAL_SOIL + 1), 10 - t * 10 / 256);
                break;
            }
            case FX_EXPLOSION: {
                int r, c;
                if (t < 64)
                    r = e->size * (t + 64) / 128;
                else
                    r = e->size * (256 - t) / 192 + e->size / 3;
                c = PAL_FIRE + t * (PAL_FIRE_N - 4) / 256;
                gfx_fill_circle(sx, sy, r, (u8)(c + 4));
                gfx_fill_circle(sx, sy - r / 4, r * 2 / 3, (u8)c);
                if (t < 100)
                    gfx_fill_circle(sx, sy - r / 3, r / 3, PAL_FIRE);
                break;
            }
            case FX_DEBRIS:
                if (e->size > 1)
                    gfx_fill_rect(sx, sy, 2, 2, e->color);
                else
                    gfx_pixel(sx, sy, e->color);
                break;
            case FX_FLAME:
                gfx_pixel(sx, sy, (u8)(PAL_FIRE + 2 + t * 20 / 256));
                gfx_pixel(sx, sy - 1, (u8)(PAL_FIRE + t * 16 / 256));
                break;
            case FX_SPARK:
                gfx_pixel(sx, sy, (u8)(PAL_TRACER + (e->age & 1)));
                break;
            case FX_RICOCHET:
                gfx_line(sx - FX_INT(e->vx) / 2, sy - FX_INT(e->vy) / 2, sx, sy, PAL_TRACER + 1);
                gfx_pixel(sx, sy, PAL_TRACER);
                break;
            case FX_FLASH:
                gfx_fill_circle(sx, sy, 2, PAL_FIRE + 1);
                gfx_pixel(sx, sy, PAL_FIRE);
                break;
            default:
                break;
            }
        }
    }
}

/* RICOCHET / HIT / KILL over the target: text, so on the UI layer */
void effects_draw_labels(int cam_x, int cam_y) {
    int i;
    for (i = 0; i < MAX_EFFECTS; i++) {
        const Effect *e = &fx[i];
        const char *s;
        int sx, sy, w, ox, oy;
        if (e->type != FX_LABEL || e->age < 0 || !(e->age < 28 || (e->age & 2)))
            continue;
        sx = FX_INT(e->x) - cam_x;
        sy = FX_INT(e->y) - cam_y;
        if (sx < -40 || sx > VIEW_W + 40 || sy < -40 || sy > VIEW_H + 40)
            continue;
        sx = gfx_to_ui(sx);
        sy = gfx_to_ui(sy);
        s = label_text[e->size];
        w = gfx_text_width(s, 1);
        for (oy = -1; oy <= 1; oy++)
            for (ox = -1; ox <= 1; ox++)
                if (ox || oy)
                    gfx_text(sx - w / 2 + ox, sy + oy, s, C_BLACK, 1);
        gfx_text(sx - w / 2, sy, s, label_color[e->size], 1);
    }
}

int effects_count(int type) {
    int i, n = 0;
    for (i = 0; i < MAX_EFFECTS; i++)
        if (fx[i].type && (!type || fx[i].type == type))
            n++;
    return n;
}
