/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdlib.h>
#include <string.h>
#include "gfx.h"
#include "fixmath.h"

/*
 * The frame is what the window shows. In retro mode it is 320x200 and
 * the platform scales it up; the UI layer is the frame itself. In full
 * resolution mode the frame has the window's size and the world is drawn
 * 1:1 into it, while the HUD and text go to a separate, smaller UI layer
 * that gfx_compose() scales up over the frame. Index 0 is transparent in
 * the UI layer.
 */
static u8 retro_buf[SCREEN_W * SCREEN_H];
static u8 *frame_buf = NULL, *ui_buf = NULL, *zoom_buf = NULL;
static size_t frame_cap = 0, ui_cap = 0, zoom_cap = 0;
static int fullres = 0, frame_w = SCREEN_W, frame_h = SCREEN_H, ui_clear = 0;
static int zoom = 1;           /* retro view zoomed out: the world in zoom_buf */

u8 *g_fb = retro_buf;
int g_fb_w = SCREEN_W, g_fb_h = SCREEN_H;
int g_view_w = SCREEN_W, g_view_h = SCREEN_H - HUD_H;
int g_ui_w = SCREEN_W, g_ui_h = SCREEN_H, g_ui_scale = 1;

const u8 bayer4[16] = {
    0, 8, 2, 10,
    12, 4, 14, 6,
    3, 11, 1, 9,
    15, 7, 13, 5
};

static int clip_x0 = 0, clip_y0 = 0, clip_x1 = SCREEN_W, clip_y1 = SCREEN_H;

static int grow(u8 **buf, size_t *cap, size_t need) {
    u8 *p;
    if (need <= *cap)
        return 1;
    p = (u8 *)realloc(*buf, need);
    if (!p)
        return 0;
    *buf = p;
    *cap = need;
    return 1;
}

int gfx_ui_auto_scale(int win_w, int win_h) {
    /* about 360 UI pixels high: 3x at 1080p, 4x at 1440p, 6x at 4K */
    int s = (win_h + 180) / 360;
    s = MIN(s, win_w / SCREEN_W);
    s = MIN(s, win_h / SCREEN_H);
    return MAX(1, s);
}

int gfx_layout(int full, int win_w, int win_h, int ui_scale, int want_zoom) {
    int old_w = g_view_w, old_h = g_view_h, s;

    win_w = MAX(win_w, SCREEN_W);
    win_h = MAX(win_h, SCREEN_H);
    if (full && grow(&frame_buf, &frame_cap, (size_t)win_w * win_h)) {
        s = ui_scale > 0 ? ui_scale : gfx_ui_auto_scale(win_w, win_h);
        s = MAX(1, MIN(s, MIN(win_w / SCREEN_W, win_h / SCREEN_H)));
        g_ui_scale = s;
        g_ui_w = (win_w + s - 1) / s;      /* covers the frame; the last column may be cut */
        g_ui_h = (win_h + s - 1) / s;
        if (!grow(&ui_buf, &ui_cap, (size_t)g_ui_w * g_ui_h))
            full = 0;
    }
    if (full) {
        fullres = 1;
        frame_w = win_w;
        frame_h = win_h;
        g_view_w = win_w;
        g_view_h = MIN(win_h, (g_ui_h - HUD_H) * g_ui_scale);
    } else {
        fullres = 0;
        frame_w = SCREEN_W;
        frame_h = SCREEN_H;
        g_ui_scale = 1;
        g_ui_w = SCREEN_W;
        g_ui_h = SCREEN_H;
        g_view_w = SCREEN_W;
        g_view_h = SCREEN_H - HUD_H;
    }
    zoom = 1;
    if (!full && want_zoom == 2 &&
        grow(&zoom_buf, &zoom_cap, (size_t)SCREEN_W * 2 * (SCREEN_H - HUD_H) * 2)) {
        zoom = 2;
        g_view_w = SCREEN_W * 2;
        g_view_h = (SCREEN_H - HUD_H) * 2;
        g_ui_scale = 2;                /* world positions on the UI layer */
    }
    gfx_target_world();
    return old_w != g_view_w || old_h != g_view_h;
}

int gfx_fullres(void) {
    return fullres;
}

int gfx_zoom(void) {
    return zoom;
}

int gfx_frame_w(void) {
    return frame_w;
}

int gfx_frame_h(void) {
    return frame_h;
}

void gfx_target_world(void) {
    if (zoom == 2) {
        g_fb = zoom_buf;
        g_fb_w = g_view_w;
        g_fb_h = g_view_h;
    } else {
        g_fb = fullres ? frame_buf : retro_buf;
        g_fb_w = frame_w;
        g_fb_h = frame_h;
    }
    ui_clear = 1;
    gfx_clip_reset();
}

/* The zoomed-out world, 2:1 into the retro frame. Each frame pixel takes
   the colour most of its four world pixels have; a tie keeps the
   top-left one. A palette has no averages, and a vote keeps edges sharp. */
static void zoom_reduce(void) {
    int x, y, k, w = SCREEN_W * 2;
    for (y = 0; y < SCREEN_H - HUD_H; y++) {
        const u8 *r0 = zoom_buf + (y * 2) * w, *r1 = r0 + w;
        u8 *d = retro_buf + y * SCREEN_W;
        for (x = 0; x < SCREEN_W; x++) {
            u8 q[4];
            int best = 0, best_n = 0;
            q[0] = r0[x * 2];
            q[1] = r0[x * 2 + 1];
            q[2] = r1[x * 2];
            q[3] = r1[x * 2 + 1];
            for (k = 0; k < 3; k++) {
                int n = (q[k] == q[0]) + (q[k] == q[1]) + (q[k] == q[2]) + (q[k] == q[3]);
                if (n > best_n) {
                    best_n = n;
                    best = k;
                }
            }
            d[x] = q[best];
        }
    }
}

void gfx_target_ui(void) {
    if (zoom == 2) {
        if (ui_clear)
            zoom_reduce();
        ui_clear = 0;
        g_fb = retro_buf;
        g_fb_w = SCREEN_W;
        g_fb_h = SCREEN_H;
    } else if (fullres) {
        g_fb = ui_buf;
        g_fb_w = g_ui_w;
        g_fb_h = g_ui_h;
        if (ui_clear)
            memset(ui_buf, 0, (size_t)g_ui_w * g_ui_h);
        ui_clear = 0;
    }
    gfx_clip_reset();
}

void gfx_compose(void) {
    int s = g_ui_scale, ux, uy, k;
    if (fullres && !ui_clear) {
        for (uy = 0; uy < g_ui_h; uy++) {
            const u8 *src = ui_buf + uy * g_ui_w;
            int y0 = uy * s, y1 = MIN(frame_h, y0 + s);
            for (ux = 0; ux < g_ui_w; ux++) {
                int x0, n, y;
                u8 p = src[ux];
                if (!p)
                    continue;
                x0 = ux * s;
                n = MIN(frame_w, x0 + s) - x0;
                for (y = y0; y < y1; y++) {
                    u8 *d = frame_buf + y * frame_w + x0;
                    for (k = 0; k < n; k++)
                        d[k] = p;
                }
            }
        }
    }
    if (zoom == 2 && ui_clear)
        zoom_reduce();                 /* the UI layer was never selected */
    /* select the frame for presenting it */
    g_fb = fullres ? frame_buf : retro_buf;
    g_fb_w = frame_w;
    g_fb_h = frame_h;
    ui_clear = 1;
    gfx_clip_reset();
}

int gfx_to_ui(int v) {
    /* rounds down, also for negative values */
    return v >= 0 ? v / g_ui_scale : -((-v + g_ui_scale - 1) / g_ui_scale);
}

/* ---------------------------------------------------------------- font */

typedef struct {
    char c;
    const char *bits;   /* 5 rows of 3 pixels, row-major */
} GlyphDef;

static const GlyphDef glyph_defs[] = {
    { '0', "111101101101111" }, { '1', "010110010010111" },
    { '2', "111001111100111" }, { '3', "111001111001111" },
    { '4', "101101111001001" }, { '5', "111100111001111" },
    { '6', "111100111101111" }, { '7', "111001010010010" },
    { '8', "111101111101111" }, { '9', "111101111001111" },
    { 'A', "010101111101101" }, { 'B', "110101110101110" },
    { 'C', "011100100100011" }, { 'D', "110101101101110" },
    { 'E', "111100110100111" }, { 'F', "111100110100100" },
    { 'G', "011100101101011" }, { 'H', "101101111101101" },
    { 'I', "111010010010111" }, { 'J', "001001001101010" },
    { 'K', "101101110101101" }, { 'L', "100100100100111" },
    { 'M', "101111111101101" }, { 'N', "110101101101101" },
    { 'O', "010101101101010" }, { 'P', "110101110100100" },
    { 'Q', "010101101110011" }, { 'R', "110101110101101" },
    { 'S', "011100010001110" }, { 'T', "111010010010010" },
    { 'U', "101101101101111" }, { 'V', "101101101101010" },
    { 'W', "101101111111101" }, { 'X', "101101010101101" },
    { 'Y', "101101010010010" }, { 'Z', "111001010100111" },
    { '.', "000000000000010" }, { ',', "000000000010100" },
    { ':', "000010000010000" }, { ';', "000010000010100" },
    { '-', "000000111000000" }, { '+', "000010111010000" },
    { '/', "001001010100100" }, { '%', "101001010100101" },
    { '!', "010010010000010" }, { '?', "110001010000010" },
    { '\'', "010010000000000" }, { '(', "001010010010001" },
    { ')', "100010010010100" }, { '=', "000111000111000" },
    { '*', "000101010101000" }, { '<', "001010100010001" },
    { '>', "100010001010100" }, { '_', "000000000000111" },
    { '#', "101111101111101" }, { '[', "110100100100110" },
    { ']', "011001001001011" }, { '"', "101101000000000" },
    { '@', "010101010000000" },   /* degree sign */
    { '^', "010101000000000" }
};

static u16 glyphs[128];

void gfx_init(void) {
    int i, b;
    memset(glyphs, 0, sizeof(glyphs));
    for (i = 0; i < ARRAY_LEN(glyph_defs); i++) {
        u16 v = 0;
        for (b = 0; b < 15; b++)
            if (glyph_defs[i].bits[b] == '1')
                v |= (u16)(1u << (14 - b));
        glyphs[(int)glyph_defs[i].c] = v;
    }
    gfx_clip_reset();
}

/* ---------------------------------------------------------------- clip */

void gfx_clip(int x0, int y0, int x1, int y1) {
    clip_x0 = MAX(0, x0);
    clip_y0 = MAX(0, y0);
    clip_x1 = MIN(g_fb_w, x1);
    clip_y1 = MIN(g_fb_h, y1);
}

void gfx_clip_reset(void) {
    clip_x0 = 0;
    clip_y0 = 0;
    clip_x1 = g_fb_w;
    clip_y1 = g_fb_h;
}

/* ---------------------------------------------------------------- primitives */

void gfx_clear(u8 c) {
    memset(g_fb, c, (size_t)g_fb_w * g_fb_h);
}

void gfx_pixel(int x, int y, u8 c) {
    if (x >= clip_x0 && x < clip_x1 && y >= clip_y0 && y < clip_y1)
        g_fb[y * g_fb_w + x] = c;
}

void gfx_hline(int x0, int x1, int y, u8 c) {
    if (y < clip_y0 || y >= clip_y1)
        return;
    if (x0 > x1) {
        int t = x0;
        x0 = x1;
        x1 = t;
    }
    x0 = MAX(x0, clip_x0);
    x1 = MIN(x1, clip_x1 - 1);
    if (x0 <= x1)
        memset(&g_fb[y * g_fb_w + x0], c, x1 - x0 + 1);
}

void gfx_vline(int x, int y0, int y1, u8 c) {
    int y;
    if (x < clip_x0 || x >= clip_x1)
        return;
    if (y0 > y1) {
        int t = y0;
        y0 = y1;
        y1 = t;
    }
    y0 = MAX(y0, clip_y0);
    y1 = MIN(y1, clip_y1 - 1);
    for (y = y0; y <= y1; y++)
        g_fb[y * g_fb_w + x] = c;
}

void gfx_rect(int x, int y, int w, int h, u8 c) {
    if (w <= 0 || h <= 0)
        return;
    gfx_hline(x, x + w - 1, y, c);
    gfx_hline(x, x + w - 1, y + h - 1, c);
    gfx_vline(x, y, y + h - 1, c);
    gfx_vline(x + w - 1, y, y + h - 1, c);
}

void gfx_fill_rect(int x, int y, int w, int h, u8 c) {
    int yy;
    for (yy = y; yy < y + h; yy++)
        gfx_hline(x, x + w - 1, yy, c);
}

void gfx_dotted_line(int x0, int y0, int x1, int y1, u8 c, int on, int off) {
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2, n = 0, period = on + off;

    for (;;) {
        if (period <= 0 || (n % period) < on)
            gfx_pixel(x0, y0, c);
        n++;
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void gfx_line(int x0, int y0, int x1, int y1, u8 c) {
    gfx_dotted_line(x0, y0, x1, y1, c, 1, 0);
}

void gfx_fill_circle(int cx, int cy, int r, u8 c) {
    int y;
    if (r <= 0) {
        gfx_pixel(cx, cy, c);
        return;
    }
    for (y = -r; y <= r; y++) {
        int w = (int)fx_isqrt((u32)(r * r - y * y));
        gfx_hline(cx - w, cx + w, cy + y, c);
    }
}

void gfx_fill_circle_dither(int cx, int cy, int r, u8 c, int level) {
    int x, y;
    if (level >= 16) {
        gfx_fill_circle(cx, cy, r, c);
        return;
    }
    if (level <= 0)
        return;
    for (y = -r; y <= r; y++) {
        int yy = cy + y, w;
        if (yy < clip_y0 || yy >= clip_y1)
            continue;
        w = (int)fx_isqrt((u32)(r * r - y * y));
        for (x = cx - w; x <= cx + w; x++) {
            if (x < clip_x0 || x >= clip_x1)
                continue;
            if (DITHER_ON(x, yy, level))
                g_fb[yy * g_fb_w + x] = c;
        }
    }
}

/* ---------------------------------------------------------------- blits */

static void blit_internal(const Image8 *img, int x, int y, int level, int solid) {
    int sx0, sy0, sx1, sy1, sx, sy;

    if (!img)
        return;
    sx0 = MAX(0, clip_x0 - x);
    sy0 = MAX(0, clip_y0 - y);
    sx1 = MIN(img->w, clip_x1 - x);
    sy1 = MIN(img->h, clip_y1 - y);
    for (sy = sy0; sy < sy1; sy++) {
        const u8 *src = img->pix + sy * img->w;
        u8 *dst = g_fb + (y + sy) * g_fb_w + x;
        for (sx = sx0; sx < sx1; sx++) {
            u8 p = src[sx];
            if (!p)
                continue;
            if (level < 16 && !DITHER_ON(x + sx, y + sy, level))
                continue;
            dst[sx] = solid ? (u8)solid : p;
        }
    }
}

void gfx_blit(const Image8 *img, int x, int y) {
    blit_internal(img, x, y, 16, 0);
}

void gfx_blit_dither(const Image8 *img, int x, int y, int level) {
    if (level > 0)
        blit_internal(img, x, y, level, 0);
}

void gfx_blit_color(const Image8 *img, int x, int y, u8 c) {
    blit_internal(img, x, y, 16, c);
}

/* ---------------------------------------------------------------- text */

int gfx_text(int x, int y, const char *s, u8 c, int scale) {
    int x0 = x;
    if (scale < 1)
        scale = 1;
    for (; *s; s++) {
        int ch = (unsigned char)*s, r, k;
        u16 g;
        if (ch == '\n') {
            x = x0;
            y += 7 * scale;
            continue;
        }
        if (ch >= 'a' && ch <= 'z')
            ch -= 32;
        g = ch < 128 ? glyphs[ch] : 0;
        for (r = 0; r < 5; r++) {
            for (k = 0; k < 3; k++) {
                if (g & (1u << (14 - (r * 3 + k)))) {
                    if (scale == 1)
                        gfx_pixel(x + k, y + r, c);
                    else
                        gfx_fill_rect(x + k * scale, y + r * scale, scale, scale, c);
                }
            }
        }
        x += 4 * scale;
    }
    return x - x0;
}

int gfx_text_width(const char *s, int scale) {
    int n = 0, best = 0;
    for (; *s; s++) {
        if (*s == '\n') {
            n = 0;
            continue;
        }
        n++;
        if (n > best)
            best = n;
    }
    return best > 0 ? (best * 4 - 1) * scale : 0;
}

void gfx_text_center(int cx, int y, const char *s, u8 c, int scale) {
    gfx_text(cx - gfx_text_width(s, scale) / 2, y, s, c, scale);
}

void gfx_text_shadow(int x, int y, const char *s, u8 c, u8 shadow, int scale) {
    gfx_text(x + 1, y + 1, s, shadow, scale);
    gfx_text(x, y, s, c, scale);
}

/* ---------------------------------------------------------------- images */

Image8 *image8_new(int w, int h) {
    Image8 *img = (Image8 *)malloc(sizeof(Image8));
    if (!img)
        return NULL;
    img->w = w;
    img->h = h;
    img->pix = (u8 *)calloc((size_t)(w * h > 0 ? w * h : 1), 1);
    if (!img->pix) {
        free(img);
        return NULL;
    }
    return img;
}

void image8_free(Image8 *img) {
    if (img) {
        free(img->pix);
        free(img);
    }
}
