/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sprite.h"
#include "gfx.h"
#include "fixmath.h"

#define MAX_SPRITES 128
#define MAX_ROWS    96
#define MAX_COLS    128

static Sprite sprites[MAX_SPRITES];
static int sprite_count = 0;

static u8 legend_index[256];
static u8 legend_tag[256];

static void legend_reset(void) {
    memset(legend_index, 0, sizeof(legend_index));
    memset(legend_tag, 0, sizeof(legend_tag));
}

static u8 parse_tag(const char *t) {
    if (!strcmp(t, "brake"))
        return TAG_BRAKE;
    if (!strcmp(t, "bomb"))
        return TAG_BOMB;
    if (!strcmp(t, "wingbomb"))
        return TAG_WINGBOMB;
    if (!strcmp(t, "gun"))
        return TAG_GUN;
    return 0;
}

static void strip_eol(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r'))
        s[--n] = 0;
}

int sprites_load(const char *path) {
    FILE *f = fopen(path, "r");
    char line[512];
    static char rows[MAX_ROWS][MAX_COLS + 1];
    int nrows = 0, in_sprite = 0, w = 0, x, y;
    char name[32];
    int px = 0, py = 0;

    if (!f) {
        fprintf(stderr, "stuka: cannot open %s\n", path);
        return 0;
    }
    legend_reset();
    name[0] = 0;
    while (fgets(line, sizeof(line), f)) {
        strip_eol(line);
        if (!in_sprite) {
            char a[64], b[64], c[64];
            int idx;
            if (line[0] == '#' || line[0] == 0)
                continue;
            if (!strncmp(line, "legend ", 7)) {
                c[0] = 0;
                if (sscanf(line + 7, "%63s %d %63s", a, &idx, c) >= 2) {
                    legend_index[(unsigned char)a[0]] = (u8)idx;
                    legend_tag[(unsigned char)a[0]] = c[0] ? parse_tag(c) : 0;
                }
            } else if (!strncmp(line, "sprite ", 7)) {
                if (sscanf(line + 7, "%31s %d %d", b, &px, &py) == 3) {
                    strcpy(name, b);
                    in_sprite = 1;
                    nrows = 0;
                    w = 0;
                }
            }
            continue;
        }
        if (!strcmp(line, "end")) {
            Sprite *s;
            in_sprite = 0;
            if (sprite_count >= MAX_SPRITES || nrows == 0)
                continue;
            s = &sprites[sprite_count++];
            strcpy(s->name, name);
            s->px = px;
            s->py = py;
            s->img = image8_new(w, nrows);
            s->tags = (u8 *)calloc((size_t)(w * nrows), 1);
            for (y = 0; y < nrows; y++) {
                int len = (int)strlen(rows[y]);
                for (x = 0; x < w && x < len; x++) {
                    unsigned char ch = (unsigned char)rows[y][x];
                    if (ch == '.' || ch == ' ')
                        continue;
                    s->img->pix[y * w + x] = legend_index[ch];
                    s->tags[y * w + x] = legend_tag[ch];
                }
            }
            continue;
        }
        if (nrows < MAX_ROWS) {
            int len = (int)strlen(line);
            if (len > MAX_COLS)
                len = MAX_COLS;
            memcpy(rows[nrows], line, (size_t)len);
            rows[nrows][len] = 0;
            if (len > w)
                w = len;
            nrows++;
        }
    }
    fclose(f);
    return 1;
}

void sprites_free(void) {
    int i;
    for (i = 0; i < sprite_count; i++) {
        image8_free(sprites[i].img);
        free(sprites[i].tags);
    }
    sprite_count = 0;
}

Sprite *sprite_get(const char *name) {
    int i;
    for (i = 0; i < sprite_count; i++)
        if (!strcmp(sprites[i].name, name))
            return &sprites[i];
    fprintf(stderr, "stuka: missing sprite '%s'\n", name);
    return NULL;
}

Image8 *sprite_variant(const Sprite *s, u8 hide_tags) {
    Image8 *img;
    int i;
    if (!s)
        return NULL;
    img = image8_copy(s->img);
    for (i = 0; i < img->w * img->h; i++)
        if (s->tags[i] & hide_tags)
            img->pix[i] = 0;
    return img;
}

/* ---------------------------------------------------------------- images */

Image8 *image8_copy(const Image8 *src) {
    Image8 *d = image8_new(src->w, src->h);
    memcpy(d->pix, src->pix, (size_t)(src->w * src->h));
    return d;
}

Image8 *image8_flip_h(const Image8 *src) {
    Image8 *d = image8_new(src->w, src->h);
    int x, y;
    for (y = 0; y < src->h; y++)
        for (x = 0; x < src->w; x++)
            d->pix[y * src->w + x] = src->pix[y * src->w + (src->w - 1 - x)];
    return d;
}

void image8_replace_range(Image8 *img, int first, int n, int with_first) {
    int i;
    for (i = 0; i < img->w * img->h; i++)
        if (img->pix[i] >= first && img->pix[i] < first + n)
            img->pix[i] = (u8)(with_first + (img->pix[i] - first));
}

/* Scale2x (EPX): doubles the image while keeping pixel-art edges sharp.
   Rotating the doubled image gives much cleaner results than rotating
   the original directly (a cheap cousin of RotSprite). */
static Image8 *scale2x(const Image8 *s) {
    Image8 *d = image8_new(s->w * 2, s->h * 2);
    int x, y;
    for (y = 0; y < s->h; y++) {
        for (x = 0; x < s->w; x++) {
            u8 p = s->pix[y * s->w + x];
            u8 a = y > 0 ? s->pix[(y - 1) * s->w + x] : p;
            u8 b = x < s->w - 1 ? s->pix[y * s->w + x + 1] : p;
            u8 c = x > 0 ? s->pix[y * s->w + x - 1] : p;
            u8 dd = y < s->h - 1 ? s->pix[(y + 1) * s->w + x] : p;
            u8 e0 = p, e1 = p, e2 = p, e3 = p;
            if (c == a && c != dd && a != b)
                e0 = a;
            if (a == b && a != c && b != dd)
                e1 = b;
            if (dd == c && dd != b && c != a)
                e2 = c;
            if (b == dd && b != a && dd != c)
                e3 = dd;
            d->pix[(y * 2) * d->w + x * 2] = e0;
            d->pix[(y * 2) * d->w + x * 2 + 1] = e1;
            d->pix[(y * 2 + 1) * d->w + x * 2] = e2;
            d->pix[(y * 2 + 1) * d->w + x * 2 + 1] = e3;
        }
    }
    return d;
}

/* round a Q14 value to the nearest integer */
static int rnd14(s32 v) {
    return v >= 0 ? (int)((v + 8192) >> 14) : -(int)((-v + 8192) >> 14);
}

void rot_build(RotSprite *rs, const Image8 *img, int px, int py, int flip_v, int squash_v) {
    Image8 *big = scale2x(img);
    int maxd, size, i;

    /* furthest pixel from the pivot decides the canvas size */
    maxd = MAX(MAX(px, img->w - px), MAX(py, img->h - py));
    size = fx_dist(maxd, maxd) * 2 + 3;
    rs->pivot = size / 2;
    if (squash_v <= 0)
        squash_v = 256;

    for (i = 0; i < ROT_STEPS; i++) {
        s32 a = ANG(i * 360 / ROT_STEPS);
        s32 c = fx_cos(a), s = fx_sin(a);
        Image8 *d = image8_new(size, size);
        int dx, dy;
        for (dy = 0; dy < size; dy++) {
            for (dx = 0; dx < size; dx++) {
                /* inverse rotation, in half-pixel units of the 2x image */
                s32 x = (dx - rs->pivot) * 2, y = (dy - rs->pivot) * 2;
                s32 sx = x * c - y * s;
                s32 sy = x * s + y * c;
                int ix, iy;
                if (squash_v != 256)
                    sy = sy / squash_v * 256;
                if (flip_v)
                    sy = -sy;
                ix = rnd14(sx) + px * 2;
                iy = rnd14(sy) + py * 2;
                if (ix < 0 || iy < 0 || ix >= big->w || iy >= big->h)
                    continue;
                d->pix[dy * size + dx] = big->pix[iy * big->w + ix];
            }
        }
        rs->img[i] = d;
    }
    image8_free(big);
}

void rot_free(RotSprite *rs) {
    int i;
    for (i = 0; i < ROT_STEPS; i++) {
        image8_free(rs->img[i]);
        rs->img[i] = NULL;
    }
}

int rot_index(s32 angle) {
    s32 step = ANG_FULL / ROT_STEPS;
    return (int)(((ang_norm(angle) + step / 2) / step) % ROT_STEPS);
}

void rot_draw(const RotSprite *rs, s32 angle, int x, int y) {
    gfx_blit(rs->img[rot_index(angle)], x - rs->pivot, y - rs->pivot);
}

void rot_draw_dither(const RotSprite *rs, s32 angle, int x, int y, int level) {
    gfx_blit_dither(rs->img[rot_index(angle)], x - rs->pivot, y - rs->pivot, level);
}
