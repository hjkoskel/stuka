/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* gfx.h -- drawing into 8-bit framebuffers: the frame and the UI layer */

#ifndef STUKA_GFX_H
#define STUKA_GFX_H

#include "types.h"
#include "config.h"
#include "plat.h"

/* The current drawing target and its size (the row stride is its width). */
extern u8 *g_fb;
extern int g_fb_w, g_fb_h;

/* The world view in frame pixels (above the panel), and the UI layer in
   UI pixels, each g_ui_scale frame pixels wide. In retro mode these are
   320x184 and 320x200 at scale 1 (640x368 at scale 2 when zoomed out). */
extern int g_view_w, g_view_h;
extern int g_ui_w, g_ui_h, g_ui_scale;
#define VIEW_W    g_view_w
#define VIEW_H    g_view_h
#define UI_W      g_ui_w
#define UI_H      g_ui_h
#define UI_VIEW_H (g_ui_h - HUD_H)

/* Retro (full = 0) or full resolution for a window of win_w x win_h
   pixels; ui_scale 0 picks one. zoom 2 (retro only) draws the world at
   half size: a 640x368 world view reduced 2:1 into the 320x184 one,
   with the UI at 320x200 over it. Selects the world target. Returns 1
   if the size of the world view changed. */
int  gfx_layout(int full, int win_w, int win_h, int ui_scale, int zoom);
int  gfx_fullres(void);
int  gfx_zoom(void);             /* 1, or 2 when the retro view is zoomed out */
/* the size of the frame the window shows (320x200 in retro mode, also
   when zoomed out: then the world target is bigger than the frame) */
int  gfx_frame_w(void);
int  gfx_frame_h(void);
int  gfx_ui_auto_scale(int win_w, int win_h);
void gfx_target_world(void);     /* the frame */
void gfx_target_ui(void);        /* the UI layer, cleared on first use in a frame */
void gfx_compose(void);          /* the UI layer over the frame; selects the frame */
int  gfx_to_ui(int v);           /* frame pixels to UI pixels */
extern const u8 bayer4[16];

/* 1 if a pixel at (x,y) is drawn at dither level 0..16 */
#define DITHER_ON(x, y, level) (bayer4[(((y) & 3) << 2) | ((x) & 3)] < (level))

void gfx_init(void);
void gfx_clip(int x0, int y0, int x1, int y1);   /* x1, y1 exclusive */
void gfx_clip_reset(void);
void gfx_clear(u8 c);
void gfx_pixel(int x, int y, u8 c);
void gfx_hline(int x0, int x1, int y, u8 c);
void gfx_vline(int x, int y0, int y1, u8 c);
void gfx_rect(int x, int y, int w, int h, u8 c);
void gfx_fill_rect(int x, int y, int w, int h, u8 c);
void gfx_line(int x0, int y0, int x1, int y1, u8 c);
void gfx_dotted_line(int x0, int y0, int x1, int y1, u8 c, int on, int off);
void gfx_fill_circle(int cx, int cy, int r, u8 c);
void gfx_fill_circle_dither(int cx, int cy, int r, u8 c, int level);
void gfx_blit(const Image8 *img, int x, int y);
void gfx_blit_dither(const Image8 *img, int x, int y, int level);
void gfx_blit_color(const Image8 *img, int x, int y, u8 c);  /* silhouette */

/* 3x5 pixel font. scale 1 or 2. Returns the width drawn. */
int  gfx_text(int x, int y, const char *s, u8 c, int scale);
int  gfx_text_width(const char *s, int scale);
void gfx_text_center(int cx, int y, const char *s, u8 c, int scale);
void gfx_text_shadow(int x, int y, const char *s, u8 c, u8 shadow, int scale);

Image8 *image8_new(int w, int h);
void    image8_free(Image8 *img);

#endif
