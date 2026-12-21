/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 *
 * The sound effects in data/sfx come from Triplane Classic,
 * Copyright (C) 1996,1997,2009  Dodekaedron Software Creations Oy (GPLv3+).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "audio.h"
#include "plat.h"
#include "player.h"
#include "game.h"
#include "config.h"
#include "types.h"
#include "gfx.h"
#include "units.h"
#include "mission.h"
#include "weapons.h"

int audio_muted = 0;
#define MAX_VARIANTS 9

static int snd[SND_COUNT][MAX_VARIANTS], nvar[SND_COUNT];
static int loop_engine = -1, loop_engine_hi = -1, loop_siren = -1, loop_wind = -1;
/* engine note in pitch units (256 = the recording): idle, and the rise
   at full throttle */
#define ENG_IDLE  225
#define ENG_RANGE 125
static int engine_rpm = 0;          /* the note, spooling after the throttle (pitch units) */
static int loop_jet_whine = -1, loop_jet_roar = -1;
static int jet_rpm = 0;             /* turbine speed, 0..256 */

/* What each engine sounds like. Piston engines share the propeller
   recording, at their own note (256 = the Ju 87's Jumo 211) and with
   their own mix of the soft and the hard, rasping layer. */
typedef struct {
    const char *name;
    int note;                       /* pitch scale, 256 = the recording */
    int lo, hi;                     /* soft layer at idle, hard layer at full power */
    int jet;
} EngineSound;
static const EngineSound engine_sounds[] = {
    { "jumo211", 256, 100, 130, 0 },   /* Ju 87: the deep inverted V-12 (first: the default) */
    { "db601",   284,  95, 110, 0 },   /* Bf 109 E, F: smoother, higher revs */
    { "db605",   300,  95, 125, 0 },   /* Bf 109 G, K */
    { "bmw801",  208, 120, 175, 0 },   /* Fw 190 A, F: the big radial, low and gruff */
    { "jumo213", 322,  90, 145, 0 },   /* Fw 190 D-9: fast-revving, hard */
    { "jumo004",   0,   0,   0, 1 }    /* Me 262: turbojets, whine and roar */
};

static const EngineSound *engine_sound(const PlaneDef *d) {
    int i;
    for (i = 0; d && i < (int)(sizeof(engine_sounds) / sizeof(engine_sounds[0])); i++)
        if (!strcmp(d->engine, engine_sounds[i].name))
            return &engine_sounds[i];
    return &engine_sounds[0];
}
static int loop_whistle = -1, loop_horn = -1, loop_alarm = -1, loop_brake = -1;
static int music_track = MUS_NONE, music_vol = 192;

/* the air-raid siren of an alerted airfield */
static int alarm_seen = 0, alarm_timer = 0, alarm_x = 0, alarm_y = 0;

/* variety in pitch and in the choice of sample; never the simulation's
   random numbers, so that sound cannot change a replay */
static u32 vary_seed = 0x2545f491u;

static int vary(int n) {
    vary_seed = vary_seed * 1103515245u + 12345u;
    return (int)((vary_seed >> 16) % (u32)n);
}

#define SYNTH_RATE 22050

/* Synthesised loops are generated once at start-up. Floating point is
   used here only for sample generation, never in the simulation. */
static int make_siren(void) {
    int n = SYNTH_RATE, i, h;
    s16 *buf = (s16 *)malloc(sizeof(s16) * (size_t)n);
    if (!buf)
        return -1;
    for (i = 0; i < n; i++) {
        double t = (double)i / SYNTH_RATE, v = 0.0;
        /* 330 Hz fundamental with a reedy set of harmonics; 330 whole
           cycles per second keeps the loop seamless */
        for (h = 1; h <= 6; h++)
            v += sin(2.0 * 3.14159265358979 * 330.0 * h * t) / (h * 0.9 + 0.3);
        v *= 0.85 + 0.15 * sin(2.0 * 3.14159265358979 * 10.0 * t);   /* rotor flutter */
        buf[i] = (s16)(v * 6500.0);
    }
    i = plat_loop_from_pcm(buf, n, SYNTH_RATE);
    free(buf);
    return i;
}

static int make_wind(void) {
    int n = SYNTH_RATE, i;
    s16 *buf = (s16 *)malloc(sizeof(s16) * (size_t)n);
    u32 seed = 1234567u;
    double lp = 0.0, lp2 = 0.0;
    if (!buf)
        return -1;
    for (i = 0; i < n; i++) {
        double white;
        seed = seed * 1103515245u + 12345u;
        white = ((double)((seed >> 8) & 0xffff) / 32768.0) - 1.0;
        lp += (white - lp) * 0.08;
        lp2 += (lp - lp2) * 0.08;
        buf[i] = (s16)(lp2 * 30000.0);
    }
    /* cross-fade the ends so the loop has no click */
    for (i = 0; i < 2000; i++) {
        double k = i / 2000.0;
        buf[i] = (s16)(buf[i] * k + buf[n - 2000 + i] * (1.0 - k));
    }
    i = plat_loop_from_pcm(buf, n - 2000, SYNTH_RATE);
    free(buf);
    return i;
}

/* a falling whistle: one clean tone, bent down by the pitch control */
static int make_whistle(void) {
    int n = SYNTH_RATE, i;
    s16 *buf = (s16 *)malloc(sizeof(s16) * (size_t)n);
    if (!buf)
        return -1;
    for (i = 0; i < n; i++) {
        double t = (double)i / SYNTH_RATE;
        double v = sin(2.0 * 3.14159265358979 * 1100.0 * t) + 0.2 * sin(2.0 * 3.14159265358979 * 2200.0 * t);
        buf[i] = (s16)(v * 9000.0);
    }
    i = plat_loop_from_pcm(buf, n, SYNTH_RATE);
    free(buf);
    return i;
}

/* the pull-up warning: a harsh buzzer, pulsed by the volume */
static int make_horn(void) {
    int n = SYNTH_RATE, i;
    s16 *buf = (s16 *)malloc(sizeof(s16) * (size_t)n);
    if (!buf)
        return -1;
    for (i = 0; i < n; i++) {
        double t = (double)i / SYNTH_RATE;
        double a = sin(2.0 * 3.14159265358979 * 420.0 * t), b = sin(2.0 * 3.14159265358979 * 630.0 * t);
        double v = (a > 0 ? 0.5 : -0.5) + (b > 0 ? 0.35 : -0.35);
        buf[i] = (s16)(v * 7000.0);
    }
    i = plat_loop_from_pcm(buf, n, SYNTH_RATE);
    free(buf);
    return i;
}

/* an air-raid siren: a hollow rotor tone that the pitch control makes
   wail up and down */
static int make_alarm(void) {
    int n = SYNTH_RATE, i, h;
    s16 *buf = (s16 *)malloc(sizeof(s16) * (size_t)n);
    if (!buf)
        return -1;
    for (i = 0; i < n; i++) {
        double t = (double)i / SYNTH_RATE, v = 0.0;
        for (h = 1; h <= 5; h += 2)
            v += sin(2.0 * 3.14159265358979 * 280.0 * h * t) / h;
        buf[i] = (s16)(v * 9000.0);
    }
    i = plat_loop_from_pcm(buf, n, SYNTH_RATE);
    free(buf);
    return i;
}

/* wheel brakes: tyres scrubbing on grass and concrete (band-limited
   noise) with a thin squeal of the brake shoes riding on it */
static int make_brake(void) {
    int n = SYNTH_RATE, i;
    s16 *buf = (s16 *)malloc(sizeof(s16) * (size_t)n);
    u32 seed = 7654321u;
    double lp = 0.0, hp = 0.0, prev = 0.0;
    if (!buf)
        return -1;
    for (i = 0; i < n; i++) {
        double t = (double)i / SYNTH_RATE, white, band, squeal;
        seed = seed * 1103515245u + 12345u;
        white = ((double)((seed >> 8) & 0xffff) / 32768.0) - 1.0;
        lp += (white - lp) * 0.35;          /* low-pass ... */
        hp = 0.92 * (hp + lp - prev);       /* ... then high-pass: a scrub */
        prev = lp;
        band = hp;
        /* 1.5 kHz with a slow wobble; whole cycles keep the loop seamless */
        squeal = sin(2.0 * 3.14159265358979 * 1500.0 * t + 0.6 * sin(2.0 * 3.14159265358979 * 6.0 * t));
        buf[i] = (s16)((band * 0.75 + squeal * 0.18) * 20000.0);
    }
    /* cross-fade the ends of the noise */
    for (i = 0; i < 1500; i++) {
        double k = i / 1500.0;
        buf[i] = (s16)(buf[i] * k + buf[n - 1500 + i] * (1.0 - k));
    }
    i = plat_loop_from_pcm(buf, n - 1500, SYNTH_RATE);
    free(buf);
    return i;
}

/* ---- the jet: a Jumo 004's turbine whine, two engines beating slowly
   against each other (1500 and 1506 Hz, whole cycles in the one-second
   loop) over a compressor hum, and the roar of the exhaust (noise). The
   pitch control spools both up and down. */
static int make_jet_whine(void) {
    int n = SYNTH_RATE, i;
    s16 *buf = (s16 *)malloc(sizeof(s16) * (size_t)n);
    if (!buf)
        return -1;
    for (i = 0; i < n; i++) {
        double t = (double)i / SYNTH_RATE, w = 2.0 * 3.14159265358979 * t;
        double v = sin(w * 1500.0) + 0.8 * sin(w * 1506.0)    /* the two turbines */
                   + 0.30 * sin(w * 3000.0) + 0.12 * sin(w * 4511.0)
                   + 0.35 * sin(w * 250.0) + 0.15 * sin(w * 500.0);   /* compressor hum */
        buf[i] = (s16)(v * 6000.0);
    }
    i = plat_loop_from_pcm(buf, n, SYNTH_RATE);
    free(buf);
    return i;
}

static int make_jet_roar(void) {
    int n = SYNTH_RATE, i;
    s16 *buf = (s16 *)malloc(sizeof(s16) * (size_t)n);
    u32 seed = 2468013u;
    double lp = 0.0, lp2 = 0.0, hp = 0.0, prev = 0.0;
    if (!buf)
        return -1;
    for (i = 0; i < n; i++) {
        double white;
        seed = seed * 1103515245u + 12345u;
        white = ((double)((seed >> 8) & 0xffff) / 32768.0) - 1.0;
        lp += (white - lp) * 0.30;               /* a deep rumble ... */
        lp2 += (lp - lp2) * 0.30;
        hp = 0.85 * (hp + white - prev);         /* ... and a hiss on top */
        prev = white;
        buf[i] = (s16)((lp2 * 1.6 + hp * 0.25) * 14000.0);
    }
    for (i = 0; i < 2000; i++) {
        double k = i / 2000.0;
        buf[i] = (s16)(buf[i] * k + buf[n - 2000 + i] * (1.0 - k));
    }
    i = plat_loop_from_pcm(buf, n - 2000, SYNTH_RATE);
    free(buf);
    return i;
}

/* ---- the engine: Triplane's propeller sample, cleaned up.
   It is 8-bit at 11025 Hz. Played as it is, the mixer's simple
   upsampling mirrors it up around 9-11 kHz: a thin whine, like a jet.
   So it is upsampled here, once, to 44100 Hz through a low-pass
   (windowed sinc, applied round the loop so the seam stays smooth), and
   its loop point is cross-faded.
   Two loops are made from it: a soft one (3 kHz) that idles, and a hard
   one, driven into saturation for the rasp of an engine under power and
   cut at 5 kHz, that comes in as the throttle opens. */

#define ENG_UP    4
#define ENG_TAPS  161
#define ENG_FADE  220

static float *read_wav_mono(const char *path, int *count, int *rate) {
    FILE *f = fopen(path, "rb");
    unsigned char hdr[12], ck[8];
    int channels = 1, bits = 8, i;
    long len;
    float *out = NULL;
    *count = 0;
    if (!f)
        return NULL;
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) {
        fclose(f);
        return NULL;
    }
    while (fread(ck, 1, 8, f) == 8) {
        len = (long)ck[4] | ((long)ck[5] << 8) | ((long)ck[6] << 16) | ((long)ck[7] << 24);
        if (!memcmp(ck, "fmt ", 4)) {
            unsigned char fmt[16];
            if (len < 16 || fread(fmt, 1, 16, f) != 16)
                break;
            channels = fmt[2] | (fmt[3] << 8);
            *rate = (int)((long)fmt[4] | ((long)fmt[5] << 8) | ((long)fmt[6] << 16) | ((long)fmt[7] << 24));
            bits = fmt[14] | (fmt[15] << 8);
            fseek(f, len - 16 + (len & 1), SEEK_CUR);
        } else if (!memcmp(ck, "data", 4)) {
            int bytes = bits / 8, frames;
            unsigned char *raw;
            if ((bits != 8 && bits != 16) || channels < 1)
                break;
            frames = (int)(len / (bytes * channels));
            raw = (unsigned char *)malloc((size_t)len);
            out = (float *)malloc(sizeof(float) * (size_t)(frames > 0 ? frames : 1));
            if (!raw || !out || fread(raw, 1, (size_t)len, f) != (size_t)len) {
                free(raw);
                free(out);
                out = NULL;
                break;
            }
            for (i = 0; i < frames; i++) {
                /* the first channel is enough */
                const unsigned char *p = raw + (long)i * bytes * channels;
                out[i] = bits == 8 ? (p[0] - 128) / 128.0f : (float)(short)(p[0] | (p[1] << 8)) / 32768.0f;
            }
            free(raw);
            *count = frames;
            break;
        } else {
            fseek(f, len + (len & 1), SEEK_CUR);
        }
    }
    fclose(f);
    return out;
}

static int make_engine(const char *path, double cutoff, float drive) {
    int n, rate = 11025, len, out_n, i, j;
    float *x = read_wav_mono(path, &n, &rate);
    double h[ENG_TAPS], sum = 0.0, fc;
    float *y;
    s16 *buf;
    if (!x || n < ENG_FADE * 4) {
        free(x);
        return plat_loop_load(path);   /* as it is, then */
    }
    /* loop seam: the last samples fade into the first */
    len = n - ENG_FADE;
    for (i = 0; i < ENG_FADE; i++) {
        float k = (float)i / ENG_FADE;
        x[i] = x[i] * k + x[len + i] * (1.0f - k);
    }
    /* the hard layer: a pre-emphasis lifts the exhaust crackle over the
       drone, and saturation adds the harmonics of a hard-working engine */
    if (drive > 1.0f) {
        float norm = (float)tanh(drive * 0.5), prev = x[len - 1], peak = 0.0f, cur;
        for (i = 0; i < len; i++) {
            cur = x[i];
            x[i] = cur - 0.8f * prev;
            prev = cur;
            peak = MAX(peak, (float)fabs(x[i]));
        }
        for (i = 0; i < len && peak > 0.0f; i++)
            x[i] = (float)tanh(drive * x[i] * 0.5f / peak) / norm * 0.5f;
    }
    /* Blackman-windowed sinc low-pass at the output rate, below the
       first image of the source rate */
    fc = MIN(cutoff, rate / 2.0 - 300.0) / (rate * ENG_UP);
    for (j = 0; j < ENG_TAPS; j++) {
        double t = j - (ENG_TAPS - 1) / 2.0, s = t == 0.0 ? 2.0 * fc : sin(2.0 * 3.14159265358979 * fc * t) / (3.14159265358979 * t);
        double w = 0.42 - 0.5 * cos(2.0 * 3.14159265358979 * j / (ENG_TAPS - 1)) +
                   0.08 * cos(4.0 * 3.14159265358979 * j / (ENG_TAPS - 1));
        h[j] = s * w;
        sum += h[j];
    }
    for (j = 0; j < ENG_TAPS; j++)
        h[j] *= ENG_UP / sum;
    out_n = len * ENG_UP;
    y = (float *)malloc(sizeof(float) * (size_t)out_n);
    buf = (s16 *)malloc(sizeof(s16) * (size_t)out_n);
    if (!y || !buf) {
        free(x);
        free(y);
        free(buf);
        return plat_loop_load(path);
    }
    /* zero-stuffed upsampling, filtered round the loop: only every
       ENG_UP-th tap meets a real sample */
    for (i = 0; i < out_n; i++) {
        double acc = 0.0;
        for (j = 0; j < ENG_TAPS; j++) {
            int k = i + j - (ENG_TAPS - 1) / 2;
            k = ((k % out_n) + out_n) % out_n;
            if (k % ENG_UP == 0)
                acc += h[j] * x[k / ENG_UP];
        }
        y[i] = (float)acc;
    }
    for (i = 0; i < out_n; i++)
        buf[i] = (s16)CLAMP((int)(y[i] * 30000.0f), -32767, 32767);
    i = plat_loop_from_pcm(buf, out_n, rate * ENG_UP);
    free(x);
    free(y);
    free(buf);
    return i;
}

void audio_init(void) {
    /* variants of one sound are listed together, up to a NULL */
    static const char *files[SND_COUNT][MAX_VARIANTS + 1] = {
        { "konsu.wav", NULL },
        { "itexpl1.wav", NULL },
        { "hit2.wav", NULL },
        { "hit3.wav", NULL },
        { "hit1.wav", NULL },
        { "crash1.wav", "crash2.wav", NULL },
        { "spla1.wav", "spla2.wav", NULL },
        { "bomb2.wav", NULL },
        { "bomb1.wav", NULL },
        { "kk.wav", NULL },
        { "kk.wav", NULL },
        { "it.wav", NULL },
        { "itexpl2.wav", NULL },
        { "konsu1.wav", NULL },
        { "aargh1.wav", "aargh2.wav", "aargh3.wav", "aargh4.wav", "aargh5.wav", "aargh6.wav",
          "aargh7.wav", "aargh8.wav", "aargh9.wav", NULL },
        { "bomb3.wav", NULL }
    };
    char path[128];
    int i, v;
    for (i = 0; i < SND_COUNT; i++) {
        nvar[i] = 0;
        for (v = 0; v < MAX_VARIANTS && files[i][v]; v++) {
            sprintf(path, DATA_DIR "sfx/%s", files[i][v]);
            snd[i][nvar[i]++] = plat_sound_load(path);
        }
    }
    loop_engine = make_engine(DATA_DIR "sfx/propelli.wav", 3000.0, 1.0f);
    loop_engine_hi = make_engine(DATA_DIR "sfx/propelli.wav", 5000.0, 6.0f);
    loop_jet_whine = make_jet_whine();
    loop_jet_roar = make_jet_roar();
    loop_siren = make_siren();
    loop_wind = make_wind();
    loop_whistle = make_whistle();
    loop_brake = make_brake();
    loop_horn = make_horn();
    loop_alarm = make_alarm();
}

/* volume and pan of a sound at a world position, heard from the middle
   of the view */
static int place(int wx, int wy, int loud, int *pan) {
    int cx = game.cam_x + VIEW_W / 2, cy = game.cam_y + VIEW_H / 2;
    int dx = wx - cx, dy = wy - cy;
    int dist = ABS(dx) + ABS(dy) / 2;
    /* a wide view hears further: the edge of the screen is as loud as
       the edge of the retro view */
    int half = MAX(SCREEN_W / 2, VIEW_W / 2);
    *pan = CLAMP(dx * (SCREEN_W / 2) / half, -256, 256) / 2;
    return MAX(0, loud - dist * (SCREEN_W / 2) / (3 * half));
}

void audio_play(int s, int wx, int wy) {
    int pan, vol, pitch = 256, base;
    if (s < 0 || s >= SND_COUNT || audio_muted || !nvar[s])
        return;
    vol = place(wx, wy, 256, &pan);
    if (vol <= 0)
        return;
    if (s == SND_DIE) {
        /* a blast among a squad: two cries are enough */
        static int last_tick = -1, count = 0;
        if (game.tick != last_tick) {
            last_tick = game.tick;
            count = 0;
        }
        if (++count > 2)
            return;
    }
    switch (s) {
    case SND_MG:
    case SND_AA_MG:
    case SND_RIFLE:
        pitch = 244 + vary(25);
        break;
    case SND_DIE:                       /* voices differ more */
        pitch = 232 + vary(49);
        vol = vol * 3 / 4;
        break;
    case SND_EXPLO_HUGE:
        pitch = 200 + vary(17);         /* deeper still */
        break;
    default:
        pitch = 248 + vary(17);
        break;
    }
    if (s == SND_RIFLE)
        vol = vol / 2;
    base = snd[s][nvar[s] > 1 ? vary(nvar[s]) : 0];
    plat_sound_play(base, vol, pan, pitch);
}

/* the player's bomb that is falling the longest, if any */
static const Projectile *falling_bomb(void) {
    const Projectile *best = NULL;
    int i;
    for (i = 0; i < MAX_PROJ; i++) {
        const Projectile *p = &proj[i];
        if (p->type == PROJ_BOMB && p->owner == OWNER_PLAYER && p->vy > 0 && (!best || p->age > best->age))
            best = p;
    }
    return best;
}

static void alarm_tick(void) {
    int i, pan, vol;
    if (mission.alarm && !alarm_seen) {
        /* the alarm sounds where fighters are parked; elsewhere there is
           no siren to sound it */
        alarm_seen = 1;
        for (i = 0; i < MAX_UNITS; i++) {
            const Unit *u = &units[i];
            if (u->active && u->alive && unit_types[u->type].flies[0]) {
                alarm_x = u->x;
                alarm_y = u->y;
                alarm_timer = TICK_HZ * 16;
                break;
            }
        }
    }
    if (!mission.alarm)
        alarm_seen = 0;
    if (alarm_timer <= 0) {
        plat_loop_set(loop_alarm, 0, 0, 256);
        return;
    }
    alarm_timer--;
    {
        /* the siren winds up, wails with a 4 s period and runs down */
        int t = TICK_HZ * 16 - alarm_timer, ph = t % (TICK_HZ * 4);
        int wail = ph < TICK_HZ * 2 ? ph : TICK_HZ * 4 - ph;      /* 0..60 */
        int env = MIN(MIN(t, alarm_timer), TICK_HZ * 2) * 128 / (TICK_HZ * 2);
        vol = place(alarm_x, alarm_y - 40, env + 40, &pan);
        plat_loop_set(loop_alarm, vol, pan, 150 + wail * 2 + MIN(t, 60));
    }
}

void audio_tick(void) {
    const Flight *f = &player.fl;
    const Projectile *b;
    int alive = player.state != PS_DEAD && !game.paused && !audio_muted;
    int engine_on = alive && f->fuel > 0 && f->power_q8 > 0;
    int vol, pitch, pan;

    if (audio_muted) {
        audio_silence();
        return;
    }

    {
        const EngineSound *es = engine_sound(f->def);
        int sputter = engine_on && f->power_q8 < 200 && (game.tick % 7) < 2;   /* damaged */
        if (es->jet) {
            /* turbojets: the Jumo 004 spools up slowly (opening the
               throttle fast could flame it out), and winds down with a
               falling whine when stopped; the roar follows the thrust */
            int target = engine_on ? 70 + f->throttle * 186 / 256 : 0;
            int whine, roar;
            jet_rpm += (target - jet_rpm) / 24 + (target > jet_rpm) - (target < jet_rpm);
            whine = alive && jet_rpm > 4 ? 40 + jet_rpm * 70 / 256 : 0;
            roar = engine_on ? jet_rpm * jet_rpm / 256 * 170 / 256 : 0;
            if (sputter) {
                whine /= 2;
                roar /= 4;
            }
            plat_loop_set(loop_jet_whine, whine, 0, 120 + jet_rpm * 190 / 256 + CLAMP((f->speed - 3000) / 120, 0, 20));
            plat_loop_set(loop_jet_roar, roar, 0, 170 + jet_rpm * 90 / 256);
            plat_loop_set(loop_engine, 0, 0, 256);
            plat_loop_set(loop_engine_hi, 0, 0, 256);
            engine_rpm = 0;
        } else {
            /* engine: a constant-speed propeller holds its revs, so the
               note follows the throttle, spooling up and down over about
               half a second; airspeed only overspeeds it a little in a
               fast dive. Opening the throttle brings in the hard, rasping
               layer. Each engine has its own note and mix. */
            int load, lo, hi;
            pitch = engine_on ? ENG_IDLE + f->throttle * ENG_RANGE / 256 + CLAMP((f->speed - 2600) / 80, 0, 24) : 150;
            if (engine_rpm <= 0)
                engine_rpm = pitch;
            engine_rpm += (pitch - engine_rpm) / 6 + (pitch > engine_rpm) - (pitch < engine_rpm);
            /* how hard the engine works: the throttle, felt through the revs */
            load = CLAMP((engine_rpm - ENG_IDLE) * 256 / ENG_RANGE, 0, 256);
            lo = engine_on ? es->lo - load * 30 / 256 : 0;
            hi = engine_on ? load * es->hi / 256 : 0;
            if (sputter) {
                lo /= 3;
                hi /= 4;
            }
            pitch = engine_rpm * es->note / 256;
            plat_loop_set(loop_engine, lo, 0, pitch);
            plat_loop_set(loop_engine_hi, hi, 0, pitch);
            plat_loop_set(loop_jet_whine, 0, 0, 256);
            plat_loop_set(loop_jet_roar, 0, 0, 256);
            jet_rpm = 0;
        }
    }

    /* siren */
    vol = alive ? player.siren * 3 / 4 : 0;
    pitch = 150 + player.siren * 3 / 4;
    plat_loop_set(loop_siren, vol, 0, pitch);

    /* wind: rises sharply towards never-exceed speed */
    vol = alive && !f->on_ground ? CLAMP((f->speed - 1600) / 14, 0, 220) : 0;
    pitch = 200 + f->speed / 30;
    plat_loop_set(loop_wind, vol, 0, pitch);

    /* the bomb whistles down: the tone falls the longer it falls */
    b = game.paused ? NULL : falling_bomb();
    if (b && b->age > 8) {
        vol = place(FX_INT(b->x), FX_INT(b->y), MIN(150, (b->age - 8) * 6), &pan);
        plat_loop_set(loop_whistle, vol, pan, MAX(120, 300 - b->age * 2));
    } else {
        plat_loop_set(loop_whistle, 0, 0, 256);
    }

    /* wheel brakes: loud while fast, fading and dropping as it slows */
    if (alive && player.wheel_braking) {
        vol = CLAMP(40 + f->speed / 10, 0, 200);
        plat_loop_set(loop_brake, vol, 0, 200 + MIN(f->speed, 2000) / 25);
    } else {
        plat_loop_set(loop_brake, 0, 0, 256);
    }

    /* the pull-up horn beeps fast; a stall sounds it slow and low */
    vol = 0;
    pitch = 256;
    if (alive && (player.warn & WARN_PULLUP)) {
        vol = (game.tick & 4) ? 120 : 0;
    } else if (alive && (player.warn & WARN_STALL)) {
        vol = (game.tick & 8) ? 90 : 0;
        pitch = 190;
    }
    plat_loop_set(loop_horn, vol, 0, pitch);

    if (game.paused)
        plat_loop_set(loop_alarm, 0, 0, 256);
    else
        alarm_tick();
}

void audio_silence(void) {
    plat_loop_set(loop_engine, 0, 0, 256);
    plat_loop_set(loop_engine_hi, 0, 0, 256);
    plat_loop_set(loop_jet_whine, 0, 0, 256);
    plat_loop_set(loop_jet_roar, 0, 0, 256);
    engine_rpm = 0;
    plat_loop_set(loop_siren, 0, 0, 256);
    plat_loop_set(loop_wind, 0, 0, 256);
    plat_loop_set(loop_whistle, 0, 0, 256);
    plat_loop_set(loop_horn, 0, 0, 256);
    plat_loop_set(loop_alarm, 0, 0, 256);
    plat_loop_set(loop_brake, 0, 0, 256);
    alarm_timer = 0;
    alarm_seen = 0;
}

/* ---------------------------------------------------------------- music */

void audio_music(int track) {
    /* The title, menus and briefings play the Stukalied (1941), made into
       a MOD by tools/audio2mod.py. A successful debriefing plays
       GERMANY.MID, rendered to OGG with fluidsynth and a Sound Canvas
       sound font (raylib's MOD player cannot measure a song that jumps
       back to its start, and hangs loading one). Any failure, and a
       pilot killed, plays "Ich hatt' einen Kameraden" as slow synthwave
       (tools/mid2synthwave.py). */
    static const char *files[MUS_COUNT] = {
        NULL, "stukalied.mod", "stukalied.mod", "germany.ogg", "kamerad.ogg", "kamerad.ogg"
    };
    char path[128];
    int same;
    if (track < 0 || track >= MUS_COUNT || track == music_track)
        return;
    /* from the menus into a briefing the same song plays on */
    same = files[track] && files[music_track] && !strcmp(files[track], files[music_track]);
    music_track = track;
    if (same)
        return;
    if (!files[track] || music_vol <= 0) {
        plat_music_stop();
        return;
    }
    sprintf(path, DATA_DIR "music/%s", files[track]);
    plat_music_play(path, music_vol);
}

int audio_music_track(void) {
    return music_track;
}

void audio_music_volume(int vol) {
    int track = music_track;
    music_vol = CLAMP(vol, 0, 256);
    if (music_vol <= 0) {
        plat_music_stop();
    } else if (!plat_music_set_volume(music_vol) && track != MUS_NONE) {
        music_track = MUS_NONE;         /* was silent: start it now */
        audio_music(track);
    }
}
