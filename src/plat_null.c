/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * plat_null.c -- headless implementation of plat.h.
 *
 * No window and no audio. Time is virtual: each call to plat_present()
 * advances it by one tick, so the main loop runs as fast as possible.
 * raylib is used only for its CPU-side PNG writer.
 */

#include <stdlib.h>
#include "raylib.h"
#include "plat.h"
#include "config.h"

static u32 virtual_ms = 0;

void plat_find_data(void) {
}

void plat_file_restore(const char *path) {
    (void)path;
}

void plat_file_saved(const char *path) {
    (void)path;
}

int plat_init(const char *title, int scale) {
    (void)title;
    (void)scale;
    SetTraceLogLevel(LOG_WARNING);
    return 1;
}

void plat_shutdown(void) {
}

int plat_should_quit(void) {
    return 0;
}

u32 plat_time_ms(void) {
    return virtual_ms;
}

void plat_set_palette(const u8 pal[256][3]) {
    (void)pal;
}

static int win_w = SCREEN_W, win_h = SCREEN_H;

void plat_window_size(int *w, int *h) {
    *w = win_w;
    *h = win_h;
}

void plat_set_window_size(int w, int h) {
    win_w = w;
    win_h = h;
}

void plat_present(const u8 *fb, int w, int h) {
    (void)fb;
    (void)w;
    (void)h;
    virtual_ms += 1000 / TICK_HZ + 1;
}

int plat_save_png(const u8 *fb, int w, int h, const u8 pal[256][3], const char *path) {
    Image img;
    unsigned char *p;
    int i, ok;

    p = (unsigned char *)malloc((size_t)w * h * 3);
    if (!p)
        return 0;
    for (i = 0; i < w * h; i++) {
        p[i * 3 + 0] = pal[fb[i]][0];
        p[i * 3 + 1] = pal[fb[i]][1];
        p[i * 3 + 2] = pal[fb[i]][2];
    }
    img.data = p;
    img.width = w;
    img.height = h;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8;
    ok = ExportImage(img, path);
    free(p);
    return ok;
}

void plat_poll_input(InputState *in) {
    (void)in;
}

void plat_bind_key(u32 act, int key) {
    (void)act;
    (void)key;
}

static int fed_key = 0, fed_char = 0;

void plat_null_key(int key, int ch) {
    fed_key = key;
    fed_char = ch;
}

int plat_last_key(void) {
    int k = fed_key;
    fed_key = 0;
    return k;
}

int plat_last_char(void) {
    int c = fed_char;
    fed_char = 0;
    return c;
}

static int fullscreen = 0;

void plat_set_fullscreen(int on) {
    fullscreen = on;
}

int plat_is_fullscreen(void) {
    return fullscreen;
}

void plat_set_master_volume(int vol) {
    (void)vol;
}

int plat_sound_load(const char *path) {
    (void)path;
    return -1;
}

void plat_sound_play(int h, int vol, int pan, int pitch) {
    (void)h; (void)vol; (void)pan; (void)pitch;
}

int plat_loop_load(const char *path) {
    (void)path;
    return -1;
}

int plat_loop_from_pcm(const s16 *samples, int count, int rate) {
    (void)samples; (void)count; (void)rate;
    return -1;
}

void plat_loop_set(int h, int vol, int pan, int pitch) {
    (void)h; (void)vol; (void)pan; (void)pitch;
}

int plat_music_play(const char *path, int vol) {
    (void)path; (void)vol;
    return 0;
}

void plat_music_stop(void) {
}

int plat_music_set_volume(int vol) {
    (void)vol;
    return 0;
}

void plat_audio_update(void) {
}
