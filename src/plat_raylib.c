/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * plat_raylib.c -- raylib implementation of plat.h.
 *
 * This is the only file that includes raylib.h. It is compiled as C99
 * because raylib.h is not C89 clean. Everything else is C89.
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "raylib.h"
#include "plat.h"
#include "config.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#define MAX_SOUNDS   64
#define SOUND_VOICES 4
#define MAX_LOOPS    16

static Texture2D screen_tex;
static int tex_w = 0, tex_h = 0;
static unsigned int *rgba = NULL;
static unsigned int pal_rgba[256];
static int want_w = 0, want_h = 0;

/* audio */
static int audio_ok = 0;
static Sound sounds[MAX_SOUNDS][SOUND_VOICES];
static int sound_next_voice[MAX_SOUNDS];
static int sound_count = 0;

static Music loops[MAX_LOOPS];
static unsigned char *loop_mem[MAX_LOOPS];
static int loop_playing[MAX_LOOPS];
static int loop_count = 0;

static Music music;
static int music_on = 0;

/* the streaming texture, resized with the frame */
static int frame_texture(int w, int h) {
    Image blank;
    unsigned int *p;
    if (w == tex_w && h == tex_h)
        return 1;
    p = (unsigned int *)realloc(rgba, (size_t)w * h * sizeof(*rgba));
    if (!p)
        return 0;
    rgba = p;
    if (tex_w)
        UnloadTexture(screen_tex);
    blank = GenImageColor(w, h, BLACK);
    screen_tex = LoadTextureFromImage(blank);
    UnloadImage(blank);
    SetTextureFilter(screen_tex, TEXTURE_FILTER_POINT);
    tex_w = w;
    tex_h = h;
    return 1;
}

/* ---------------------------------------------------------------- files */

void plat_find_data(void) {
    SetTraceLogLevel(LOG_WARNING);
    if (DirectoryExists(DATA_DIR))
        return;
    /* a release started from another directory, or from a desktop icon:
       the data lies next to the program */
    ChangeDirectory(GetApplicationDirectory());
}

#ifdef __EMSCRIPTEN__
/* The browser's file system is in memory and gone with the page: the save
   file is copied to localStorage after every write and back at start. */
EM_JS(void, web_restore, (const char *path), {
    var p = UTF8ToString(path);
    var s = null;
    try { s = window.localStorage.getItem("stuka:" + p); } catch (e) {}
    if (s !== null)
        FS.writeFile(p, s);
});

EM_JS(void, web_keep, (const char *path), {
    var p = UTF8ToString(path);
    try { window.localStorage.setItem("stuka:" + p, FS.readFile(p, { encoding: "utf8" })); } catch (e) {}
});

void plat_file_restore(const char *path) {
    web_restore(path);
}

void plat_file_saved(const char *path) {
    web_keep(path);
}
#else
void plat_file_restore(const char *path) {
    (void)path;
}

void plat_file_saved(const char *path) {
    (void)path;
}
#endif

int plat_init(const char *title, int scale) {
    if (scale < 1)
        scale = 3;
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(want_w > 0 ? want_w : SCREEN_W * scale, want_h > 0 ? want_h : SCREEN_H * scale, title);
    if (!IsWindowReady())
        return 0;
    SetExitKey(KEY_NULL);
#ifdef __EMSCRIPTEN__
    /* the browser paces the frames: WindowShouldClose() yields to it
       (raylib, with -sASYNCIFY); a frame limiter would only busy-wait */
    SetTargetFPS(0);
#else
    SetTargetFPS(60);
#endif
    SetWindowMinSize(SCREEN_W, SCREEN_H);
    if (!frame_texture(SCREEN_W, SCREEN_H))
        return 0;

    InitAudioDevice();
    audio_ok = IsAudioDeviceReady();
    return 1;
}

void plat_shutdown(void) {
    int i, v;

    if (audio_ok) {
        for (i = 0; i < sound_count; i++) {
            for (v = 1; v < SOUND_VOICES; v++)
                UnloadSoundAlias(sounds[i][v]);
            UnloadSound(sounds[i][0]);
        }
        for (i = 0; i < loop_count; i++) {
            UnloadMusicStream(loops[i]);
            free(loop_mem[i]);
        }
        if (music_on)
            UnloadMusicStream(music);
        CloseAudioDevice();
    }
    if (tex_w)
        UnloadTexture(screen_tex);
    free(rgba);
    CloseWindow();
}

int plat_should_quit(void) {
    return WindowShouldClose();
}

u32 plat_time_ms(void) {
    return (u32)(GetTime() * 1000.0);
}

void plat_set_palette(const u8 pal[256][3]) {
    int i;
    for (i = 0; i < 256; i++) {
        pal_rgba[i] = (unsigned int)pal[i][0] | ((unsigned int)pal[i][1] << 8) |
                      ((unsigned int)pal[i][2] << 16) | 0xff000000u;
    }
}

void plat_window_size(int *w, int *h) {
    *w = GetScreenWidth();
    *h = GetScreenHeight();
}

void plat_set_window_size(int w, int h) {
    if (IsWindowReady())
        SetWindowSize(w, h);
    want_w = w;
    want_h = h;
}

void plat_present(const u8 *fb, int w, int h) {
    int i, sw, sh, scale, n = w * h;
    float dw, dh;
    Rectangle src, dst;

    if (!frame_texture(w, h))
        return;
    if (fb) {                              /* NULL: show the last frame again */
        for (i = 0; i < n; i++)
            rgba[i] = pal_rgba[fb[i]];
        UpdateTexture(screen_tex, rgba);
    }

#ifndef __EMSCRIPTEN__
    /* on the web F11 is the browser's own fullscreen (the page follows) */
    if (IsKeyPressed(KEY_F11) || (IsKeyPressed(KEY_ENTER) && IsKeyDown(KEY_LEFT_ALT)))
        ToggleBorderlessWindowed();
#endif

    /* the largest whole multiple that fits; 1:1 for a full resolution frame */
    sw = GetScreenWidth();
    sh = GetScreenHeight();
    scale = sw / w;
    if (sh / h < scale)
        scale = sh / h;
    if (scale >= 1) {
        dw = (float)(w * scale);
        dh = (float)(h * scale);
    } else {
        float s = (float)sw / w;
        if ((float)sh / h < s)
            s = (float)sh / h;
        dw = w * s;
        dh = h * s;
    }

    src.x = 0;
    src.y = 0;
    src.width = (float)w;
    src.height = (float)h;
    dst.x = (float)(int)((sw - dw) / 2);
    dst.y = (float)(int)((sh - dh) / 2);
    dst.width = dw;
    dst.height = dh;

    BeginDrawing();
    ClearBackground(BLACK);
    DrawTexturePro(screen_tex, src, dst, (Vector2){ 0, 0 }, 0.0f, WHITE);
    EndDrawing();
}

int plat_save_png(const u8 *fb, int w, int h, const u8 pal[256][3], const char *path) {
    Image img;
    unsigned char *p;
    int i;

    img.width = w;
    img.height = h;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8;
    p = (unsigned char *)malloc((size_t)w * h * 3);
    if (!p)
        return 0;
    for (i = 0; i < w * h; i++) {
        p[i * 3 + 0] = pal[fb[i]][0];
        p[i * 3 + 1] = pal[fb[i]][1];
        p[i * 3 + 2] = pal[fb[i]][2];
    }
    img.data = p;
    i = ExportImage(img, path);
    free(p);
    return i;
}

/* ---------------------------------------------------------------- input */

static int key_down_any(const int *keys) {
    while (*keys) {
        if (IsKeyDown(*keys))
            return 1;
        keys++;
    }
    return 0;
}

static int key_pressed_any(const int *keys) {
    while (*keys) {
        if (IsKeyPressed(*keys))
            return 1;
        keys++;
    }
    return 0;
}

/* Game actions: one rebindable key each, plus fixed extras. */
typedef struct {
    u32 act;
    int extra[6];
    int pad_button;    /* -1 = none */
} GameBinding;

static const GameBinding game_bindings[] = {
    { ACT_PULL,     { KEY_KP_2, 0 }, GAMEPAD_BUTTON_LEFT_FACE_DOWN },
    { ACT_PUSH,     { KEY_KP_8, 0 }, GAMEPAD_BUTTON_LEFT_FACE_UP },
    { ACT_FLIP,     { KEY_LEFT, KEY_RIGHT, KEY_X, KEY_KP_4, KEY_KP_6, 0 }, GAMEPAD_BUTTON_RIGHT_FACE_UP },
    { ACT_THR_UP,   { KEY_LEFT_SHIFT, 0 }, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 },
    { ACT_THR_DOWN, { 0 }, GAMEPAD_BUTTON_LEFT_TRIGGER_2 },
    { ACT_FIRE,     { 0 }, GAMEPAD_BUTTON_RIGHT_FACE_DOWN },
    { ACT_BOMB,     { KEY_RIGHT_CONTROL, KEY_ENTER, 0 }, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT },
    { ACT_BRAKES,   { 0 }, GAMEPAD_BUTTON_RIGHT_TRIGGER_1 },
    { ACT_AUTOPULL, { 0 }, GAMEPAD_BUTTON_LEFT_TRIGGER_1 },
    { ACT_PAUSE,    { KEY_F4, 0 }, GAMEPAD_BUTTON_MIDDLE_RIGHT }
};
#define N_GAME_BINDINGS ((int)(sizeof(game_bindings) / sizeof(game_bindings[0])))

/* the rebindable keys, set by the game from its settings */
static int primary[N_GAME_BINDINGS] = {
    KEY_DOWN, KEY_UP, KEY_LEFT, KEY_A, KEY_Z, KEY_SPACE, KEY_LEFT_CONTROL, KEY_B, KEY_C, KEY_P
};

/* Menu and system actions: fixed keys. */
typedef struct {
    u32 act;
    int keys[6];
    int pad_button;
} Binding;

static const Binding bindings[] = {
    { ACT_UP,       { KEY_UP, KEY_KP_8, 0 }, GAMEPAD_BUTTON_LEFT_FACE_UP },
    { ACT_DOWN,     { KEY_DOWN, KEY_KP_2, 0 }, GAMEPAD_BUTTON_LEFT_FACE_DOWN },
    { ACT_LEFT,     { KEY_LEFT, KEY_KP_4, 0 }, GAMEPAD_BUTTON_LEFT_FACE_LEFT },
    { ACT_RIGHT,    { KEY_RIGHT, KEY_KP_6, 0 }, GAMEPAD_BUTTON_LEFT_FACE_RIGHT },
    { ACT_MENU,     { KEY_ESCAPE, 0 }, GAMEPAD_BUTTON_MIDDLE_LEFT },
    { ACT_CONFIRM,  { KEY_ENTER, KEY_SPACE, KEY_KP_ENTER, 0 }, GAMEPAD_BUTTON_RIGHT_FACE_DOWN },
    { ACT_RESTART,  { KEY_R, 0 }, -1 },
    { ACT_HELP,     { KEY_F1, 0 }, -1 },
    { ACT_DEBUG2,   { KEY_F2, 0 }, -1 },
    { ACT_DEBUG3,   { KEY_F3, 0 }, -1 },
    { ACT_SCREENSHOT, { KEY_F12, 0 }, -1 },
    { ACT_DISPLAY,  { KEY_F10, 0 }, -1 },
    { ACT_REPLAY,   { KEY_V, 0 }, GAMEPAD_BUTTON_RIGHT_FACE_LEFT }
};

static int last_key = 0, last_char = 0;

void plat_bind_key(u32 act, int key) {
    int i;
    for (i = 0; i < N_GAME_BINDINGS; i++)
        if (game_bindings[i].act == act)
            primary[i] = key;
}

int plat_last_key(void) {
    int k = last_key;
    last_key = 0;
    return k;
}

int plat_last_char(void) {
    int c = last_char;
    last_char = 0;
    return c;
}

static int is_primary(int key) {
    int i;
    for (i = 0; i < N_GAME_BINDINGS; i++)
        if (primary[i] == key)
            return 1;
    return 0;
}

static void pad_check(int pad, int button, u32 act, u32 *held, InputState *in) {
    if (!pad || button < 0)
        return;
    if (IsGamepadButtonDown(0, button))
        *held |= act;
    if (IsGamepadButtonPressed(0, button))
        in->pressed |= act;
}

void plat_poll_input(InputState *in) {
    int i, k;
    u32 held = 0;
    int pad = IsGamepadAvailable(0);
    float ay = 0.0f;

    if (pad)
        ay = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);

    for (i = 0; i < N_GAME_BINDINGS; i++) {
        const GameBinding *b = &game_bindings[i];
        if (primary[i] && IsKeyDown(primary[i]))
            held |= b->act;
        if (primary[i] && IsKeyPressed(primary[i]))
            in->pressed |= b->act;
        for (k = 0; b->extra[k]; k++) {
            if (is_primary(b->extra[k]))
                continue;
            if (IsKeyDown(b->extra[k]))
                held |= b->act;
            if (IsKeyPressed(b->extra[k]))
                in->pressed |= b->act;
        }
        pad_check(pad, b->pad_button, b->act, &held, in);
    }
    for (i = 0; i < (int)(sizeof(bindings) / sizeof(bindings[0])); i++) {
        const Binding *b = &bindings[i];
        if (key_down_any(b->keys))
            held |= b->act;
        if (key_pressed_any(b->keys))
            in->pressed |= b->act;
        pad_check(pad, b->pad_button, b->act, &held, in);
    }
    /* menus also follow the pitch keys, like a stick: push = up */
    if (primary[1] && IsKeyPressed(primary[1]))
        in->pressed |= ACT_UP;
    if (primary[0] && IsKeyPressed(primary[0]))
        in->pressed |= ACT_DOWN;
    if (ay < -0.5f)
        held |= ACT_PUSH | ACT_UP;      /* stick forward: nose down */
    if (ay > 0.5f)
        held |= ACT_PULL | ACT_DOWN;    /* stick back: pull up */
    in->held = held;

    /* for key rebinding and name entry */
    k = GetKeyPressed();
    if (k)
        last_key = k;
    k = GetCharPressed();
    if (k > 0 && k < 128)
        last_char = k;
}

#ifdef __EMSCRIPTEN__
EM_JS(void, web_fullscreen, (int on), {
    var d = document;
    try {
        if (on && !d.fullscreenElement)
            d.documentElement.requestFullscreen().catch(function () {});
        else if (!on && d.fullscreenElement)
            d.exitFullscreen().catch(function () {});
    } catch (e) {}
});

EM_JS(int, web_is_fullscreen, (void), {
    return document.fullscreenElement ? 1 : 0;
});
#endif

void plat_set_fullscreen(int on) {
#ifdef __EMSCRIPTEN__
    /* the whole page, as the browser's F11 does; raylib follows the new
       window size. Browsers allow it only just after a key press or a
       click, so the saved setting is not applied at start. */
    web_fullscreen(on);
#else
    if ((IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? 1 : 0) != (on ? 1 : 0))
        ToggleBorderlessWindowed();
#endif
}

int plat_is_fullscreen(void) {
#ifdef __EMSCRIPTEN__
    return web_is_fullscreen();
#else
    return IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? 1 : 0;
#endif
}

/* ---------------------------------------------------------------- audio */

int plat_sound_load(const char *path) {
    int v;
    if (!audio_ok || sound_count >= MAX_SOUNDS || !FileExists(path))
        return -1;
    sounds[sound_count][0] = LoadSound(path);
    if (sounds[sound_count][0].frameCount == 0)
        return -1;
    for (v = 1; v < SOUND_VOICES; v++)
        sounds[sound_count][v] = LoadSoundAlias(sounds[sound_count][0]);
    sound_next_voice[sound_count] = 0;
    return sound_count++;
}

void plat_sound_play(int h, int vol, int pan, int pitch) {
    Sound s;
    if (!audio_ok || h < 0 || h >= sound_count || vol <= 0)
        return;
    s = sounds[h][sound_next_voice[h]];
    sound_next_voice[h] = (sound_next_voice[h] + 1) % SOUND_VOICES;
    SetSoundVolume(s, vol / 256.0f);
    SetSoundPan(s, pan / 256.0f);
    SetSoundPitch(s, pitch / 256.0f);
    PlaySound(s);
}

int plat_loop_load(const char *path) {
    if (!audio_ok || loop_count >= MAX_LOOPS || !FileExists(path))
        return -1;
    loops[loop_count] = LoadMusicStream(path);
    if (loops[loop_count].frameCount == 0)
        return -1;
    loops[loop_count].looping = true;
    loop_mem[loop_count] = NULL;
    loop_playing[loop_count] = 0;
    return loop_count++;
}

static void put_le32(unsigned char *p, unsigned int v) {
    p[0] = v & 0xff;
    p[1] = (v >> 8) & 0xff;
    p[2] = (v >> 16) & 0xff;
    p[3] = (v >> 24) & 0xff;
}

int plat_loop_from_pcm(const s16 *samples, int count, int rate) {
    unsigned char *wav;
    int bytes = count * 2;

    if (!audio_ok || loop_count >= MAX_LOOPS)
        return -1;
    /* Wrap the samples in a WAV header so raylib can stream and loop it. */
    wav = (unsigned char *)malloc(44 + bytes);
    if (!wav)
        return -1;
    memcpy(wav, "RIFF", 4);
    put_le32(wav + 4, 36 + bytes);
    memcpy(wav + 8, "WAVEfmt ", 8);
    put_le32(wav + 16, 16);
    wav[20] = 1; wav[21] = 0;              /* PCM */
    wav[22] = 1; wav[23] = 0;              /* mono */
    put_le32(wav + 24, rate);
    put_le32(wav + 28, rate * 2);
    wav[32] = 2; wav[33] = 0;              /* block align */
    wav[34] = 16; wav[35] = 0;             /* bits */
    memcpy(wav + 36, "data", 4);
    put_le32(wav + 40, bytes);
    memcpy(wav + 44, samples, bytes);

    loops[loop_count] = LoadMusicStreamFromMemory(".wav", wav, 44 + bytes);
    if (loops[loop_count].frameCount == 0) {
        free(wav);
        return -1;
    }
    loops[loop_count].looping = true;
    loop_mem[loop_count] = wav;            /* must stay alive while streaming */
    loop_playing[loop_count] = 0;
    return loop_count++;
}

void plat_loop_set(int h, int vol, int pan, int pitch) {
    if (!audio_ok || h < 0 || h >= loop_count)
        return;
    if (vol <= 0) {
        if (loop_playing[h]) {
            PauseMusicStream(loops[h]);
            loop_playing[h] = 0;
        }
        return;
    }
    SetMusicVolume(loops[h], vol / 256.0f);
    SetMusicPan(loops[h], pan / 256.0f);
    SetMusicPitch(loops[h], pitch / 256.0f);
    if (!loop_playing[h]) {
        if (!IsMusicStreamPlaying(loops[h]))
            PlayMusicStream(loops[h]);
        ResumeMusicStream(loops[h]);
        loop_playing[h] = 1;
    }
}

int plat_music_play(const char *path, int vol) {
    if (!audio_ok || !FileExists(path))
        return 0;
    plat_music_stop();
    music = LoadMusicStream(path);
    if (music.frameCount == 0)
        return 0;
    music.looping = true;
    SetMusicVolume(music, vol / 256.0f);
    PlayMusicStream(music);
    music_on = 1;
    return 1;
}

int plat_music_set_volume(int vol) {
    if (!audio_ok || !music_on)
        return 0;
    SetMusicVolume(music, vol / 256.0f);
    return 1;
}

void plat_music_stop(void) {
    if (music_on) {
        StopMusicStream(music);
        UnloadMusicStream(music);
        music_on = 0;
    }
}

void plat_audio_update(void) {
    int i;
    if (!audio_ok)
        return;
    for (i = 0; i < loop_count; i++) {
        if (loop_playing[i])
            UpdateMusicStream(loops[i]);
    }
    if (music_on)
        UpdateMusicStream(music);
}

void plat_set_master_volume(int vol) {
    if (audio_ok)
        SetMasterVolume(vol / 256.0f);
}
