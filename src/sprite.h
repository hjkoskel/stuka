/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * sprite.h -- sprites from ASCII-art text files, and rotation caches.
 *
 * File format (data/gfx/NAME.spr):
 *   legend <char> <palette index> [tag]   tag: brake | bomb | wingbomb | gun
 *   sprite <name> <pivot x> <pivot y>
 *   <rows of characters>
 *   end
 * '#' starts a comment line. '.' is always transparent.
 */

#ifndef STUKA_SPRITE_H
#define STUKA_SPRITE_H

#include "types.h"
#include "plat.h"

#define TAG_BRAKE    0x01
#define TAG_BOMB     0x02
#define TAG_WINGBOMB 0x04
#define TAG_GUN      0x08

#define ROT_STEPS 72          /* 5 degree steps */

typedef struct {
    char name[32];
    Image8 *img;
    u8 *tags;                 /* tag bits per pixel */
    int px, py;               /* pivot */
} Sprite;

/* A sprite pre-rotated into ROT_STEPS angles; every image has its pivot
   at (pivot, pivot). */
typedef struct {
    Image8 *img[ROT_STEPS];
    int pivot;
} RotSprite;

int     sprites_load(const char *path);
void    sprites_free(void);
Sprite *sprite_get(const char *name);

/* Copy of the sprite without pixels whose tag is in hide_tags. */
Image8 *sprite_variant(const Sprite *s, u8 hide_tags);

/* Rotate img around (px,py). flip_v mirrors vertically around py first,
   squash_v (Q8, 256 = none) scales vertically (used for the roll). */
void rot_build(RotSprite *rs, const Image8 *img, int px, int py, int flip_v, int squash_v);
void rot_free(RotSprite *rs);
int  rot_index(s32 angle);
/* Draw centred on the pivot at screen position (x, y). */
void rot_draw(const RotSprite *rs, s32 angle, int x, int y);
void rot_draw_dither(const RotSprite *rs, s32 angle, int x, int y, int level);

/* Image helpers */
Image8 *image8_copy(const Image8 *src);
Image8 *image8_flip_h(const Image8 *src);
void    image8_replace_range(Image8 *img, int first, int n, int with_first);

#endif
