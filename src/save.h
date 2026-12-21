/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* save.h -- options, campaign progress and high scores, kept in a small
   text file (stuka.sav). Campaign progress is the best result of each
   mission; campaign.c decides from it what is unlocked. */

#ifndef STUKA_SAVE_H
#define STUKA_SAVE_H

#include "keys.h"

/* zero is normal, so an unloaded save plays as designed */
#define DIFF_NORMAL 0
#define DIFF_EASY   1

#define DISPLAY_RETRO 0          /* 320x200, scaled up */
#define DISPLAY_FULL  1          /* the window's own resolution */
/* The first display style, until the player picks one: retro on the
   desktop, full resolution in a browser, where the page fills a window
   of any shape and size */
#ifdef __EMSCRIPTEN__
#define DISPLAY_DEFAULT DISPLAY_FULL
#else
#define DISPLAY_DEFAULT DISPLAY_RETRO
#endif
#define MAX_UI_SCALE  8

#define MAX_SCORES  5
#define MAX_RECORDS 48

typedef struct {
    int difficulty;          /* DIFF_* */
    int autopull;            /* automatic pull-out on at take-off */
    int aim_aid;             /* aiming aid on at take-off */
    int all_missions;        /* every mission open, whatever the progress */
    int volume;              /* 0..256 */
    int music;               /* music volume 0..256 */
    int fullscreen;
    int display;             /* DISPLAY_RETRO or DISPLAY_FULL, for flying */
    int ui_scale;            /* full resolution: UI pixel size, 0 = automatic */
    int keys[N_BINDABLE];    /* same order as bindable[] */
    char name[4];            /* initials last entered for a high score */
} Settings;

typedef struct {
    int score;
    char name[4];
} ScoreEntry;

/* best results, better ones last */
#define BEST_NONE    0
#define BEST_FAILED  1
#define BEST_PARTIAL 2
#define BEST_WON     3

typedef struct {
    char id[16];
    int best;                /* BEST_* */
    int nscores;
    ScoreEntry scores[MAX_SCORES];   /* highest first */
} MissionRecord;

typedef struct {
    Settings settings;
    int nrec;
    MissionRecord rec[MAX_RECORDS];
} SaveData;

extern SaveData save;

void save_defaults(void);
/* where save_store() writes; NULL (the default) = nowhere, for tests */
void save_set_path(const char *path);
const char *save_get_path(void);
int  save_load(void);                /* 0 = no file: defaults are kept */
int  save_store(void);               /* 0 = could not write */

MissionRecord *save_record(const char *id, int create);
int  save_best(const char *id);      /* BEST_* */
/* the RESULT_* of a finished sortie; keeps the best one */
void save_result(const char *id, int result);
/* the place (0 = top) a score would take in the table, or -1 */
int  save_score_rank(const char *id, int score);
void save_add_score(const char *id, int score, const char *name);

/* push key bindings, volume and fullscreen to the platform */
void save_apply_settings(void);

#endif
