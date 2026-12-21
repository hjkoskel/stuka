/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * plat.h -- the platform API.
 *
 * Game code (C89) only talks to the outside world through these functions.
 * plat_raylib.c implements them with raylib, plat_null.c without a window
 * (for tests, replays and screenshots).
 */

#ifndef STUKA_PLAT_H
#define STUKA_PLAT_H

#include "types.h"

/* Input actions (bit masks) */
#define ACT_PULL      0x00000001u
#define ACT_PUSH      0x00000002u
#define ACT_FLIP      0x00000004u
#define ACT_THR_UP    0x00000008u
#define ACT_THR_DOWN  0x00000010u
#define ACT_FIRE      0x00000020u
#define ACT_BOMB      0x00000040u
#define ACT_BRAKES    0x00000080u
#define ACT_PAUSE     0x00000100u
#define ACT_MENU      0x00000200u
#define ACT_CONFIRM   0x00000400u
#define ACT_UP        0x00000800u
#define ACT_DOWN      0x00001000u
#define ACT_AUTOPULL  0x00002000u
#define ACT_RESTART   0x00004000u
#define ACT_HELP      0x00010000u   /* F1: the controls help screen */
#define ACT_DEBUG2    0x00020000u
#define ACT_DEBUG3    0x00040000u
#define ACT_SCREENSHOT 0x00080000u
#define ACT_LEFT      0x00100000u   /* menus: arrow keys, fixed */
#define ACT_RIGHT     0x00200000u
#define ACT_DISPLAY   0x00400000u   /* F10: retro / full resolution */
#define ACT_REPLAY    0x00800000u   /* V: watch the replay (debriefing) */

typedef struct {
    u32 held;      /* actions currently held */
    u32 pressed;   /* actions pressed since the last game tick */
} InputState;

/* 8-bit palette indexed image */
typedef struct {
    int w, h;
    u8 *pix;
} Image8;

/* --- system --- */
/* Before anything is loaded: if data/ is not in the working directory,
   change to the directory of the program (a release run from elsewhere). */
void plat_find_data(void);
/* Files that outlive the program: on the web the file system is in
   memory, so the save is kept in the browser's local storage.
   plat_file_restore() puts it back before it is read; plat_file_saved()
   keeps it after it is written. Elsewhere they do nothing. */
void plat_file_restore(const char *path);
void plat_file_saved(const char *path);
int  plat_init(const char *title, int scale);
void plat_shutdown(void);
int  plat_should_quit(void);
u32  plat_time_ms(void);

/* --- video --- */
void plat_set_palette(const u8 pal[256][3]);
/* Shows a w x h frame, scaled to fit the window (1:1 when it has the
   window's size). fb NULL shows the last frame again. */
void plat_present(const u8 *fb, int w, int h);
int  plat_save_png(const u8 *fb, int w, int h, const u8 pal[256][3], const char *path);
/* The window's size in pixels; a size set before plat_init() is the
   window's first size (headless: the size it pretends to have). */
void plat_window_size(int *w, int *h);
void plat_set_window_size(int w, int h);
/* Headless only (tests): the next plat_last_key() and plat_last_char(). */
void plat_null_key(int key, int ch);

/* --- input --- */
/* Updates held and ORs newly pressed actions into in->pressed. */
void plat_poll_input(InputState *in);
/* Game actions have one rebindable key each (key codes as keys.h names
   them). Fixed extra keys (the keypad, a second arrow) still work unless
   they are some action's rebindable key. 0 = no key. */
void plat_bind_key(u32 act, int key);
int  plat_last_key(void);       /* the last key pressed, then 0 until the next */
int  plat_last_char(void);      /* likewise for a typed character */

/* --- display --- */
void plat_set_fullscreen(int on);
int  plat_is_fullscreen(void);

/* --- audio ---
   Volumes are 0..256, pan -256..256, pitch Q8 (256 = normal). */
int  plat_sound_load(const char *path);
void plat_sound_play(int h, int vol, int pan, int pitch);
int  plat_loop_load(const char *path);
int  plat_loop_from_pcm(const s16 *samples, int count, int rate);
void plat_loop_set(int h, int vol, int pan, int pitch);
int  plat_music_play(const char *path, int vol);
void plat_music_stop(void);
int  plat_music_set_volume(int vol);    /* 0 if no music is loaded */
void plat_audio_update(void);
void plat_set_master_volume(int vol);   /* 0..256 */

#endif
