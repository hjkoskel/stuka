/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* audio.h -- game-side sound logic on top of plat_* */

#ifndef STUKA_AUDIO_H
#define STUKA_AUDIO_H

#define SND_MG          0
#define SND_CANNON      1
#define SND_RELEASE     2
#define SND_BRAKES      3
#define SND_HIT         4
#define SND_CRASH       5
#define SND_SPLASH      6
#define SND_EXPLO_SMALL 7
#define SND_EXPLO_BIG   8
#define SND_WARN        9
#define SND_AA_MG       10
#define SND_AA_GUN      11
#define SND_FLAK        12
#define SND_RIFLE       13
#define SND_DIE         14     /* a soldier is hit */
#define SND_EXPLO_HUGE  15     /* 500 kg and up */
#define SND_COUNT       16

/* music, one track playing at a time */
#define MUS_NONE    0
#define MUS_MENU    1          /* title and menus */
#define MUS_BRIEF   2          /* chapter introductions and briefings */
#define MUS_WON     3          /* debriefing after a success */
#define MUS_LOST    4          /* debriefing after a failure (the same tune as MUS_KIA) */
#define MUS_KIA     5          /* debriefing after the pilot was killed */
#define MUS_COUNT   6

/* 1 while a replay is fast-forwarded: no sound at all */
extern int audio_muted;

void audio_init(void);
/* play a one-shot at a world position (volume and pan from the camera) */
void audio_play(int snd, int wx, int wy);
/* per tick: engine, siren, wind, bomb whistle, warning horn, air-raid
   siren */
void audio_tick(void);
void audio_silence(void);

/* switch the music; the same track again keeps it playing */
void audio_music(int track);
int  audio_music_track(void);   /* MUS_*: what plays (or would, unmuted) */
void audio_music_volume(int vol);      /* 0..256 */

#endif
