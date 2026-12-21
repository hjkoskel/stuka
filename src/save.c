/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "save.h"
#include "audio.h"
#include "ini.h"
#include "plat.h"
#include "game.h"
#include "config.h"

SaveData save;
static const char *path = NULL;

void save_defaults(void) {
    int i;
    memset(&save, 0, sizeof(save));
    save.settings.difficulty = DIFF_NORMAL;
    save.settings.autopull = 1;
    save.settings.aim_aid = 0;
    save.settings.all_missions = 0;
    save.settings.volume = 256;
    save.settings.music = 192;
    save.settings.fullscreen = 0;
    save.settings.display = DISPLAY_DEFAULT;
    save.settings.ui_scale = 0;
    for (i = 0; i < N_BINDABLE; i++)
        save.settings.keys[i] = bindable[i].def;
    strcpy(save.settings.name, "JU ");
}

void save_set_path(const char *p) {
    path = p;
}

const char *save_get_path(void) {
    return path;
}

MissionRecord *save_record(const char *id, int create) {
    int i;
    for (i = 0; i < save.nrec; i++)
        if (!strcmp(save.rec[i].id, id))
            return &save.rec[i];
    if (!create || save.nrec >= MAX_RECORDS)
        return NULL;
    memset(&save.rec[save.nrec], 0, sizeof(MissionRecord));
    strncpy(save.rec[save.nrec].id, id, sizeof(save.rec[0].id) - 1);
    return &save.rec[save.nrec++];
}

int save_best(const char *id) {
    MissionRecord *r = save_record(id, 0);
    return r ? r->best : BEST_NONE;
}

void save_result(const char *id, int result) {
    MissionRecord *r = save_record(id, 1);
    int b = result == RESULT_WON ? BEST_WON : result == RESULT_PARTIAL ? BEST_PARTIAL : BEST_FAILED;
    if (r && b > r->best)
        r->best = b;
}

int save_score_rank(const char *id, int score) {
    MissionRecord *r = save_record(id, 0);
    int i;
    if (score <= 0)
        return -1;
    if (!r)
        return 0;
    for (i = 0; i < r->nscores; i++)
        if (score > r->scores[i].score)
            return i;
    return r->nscores < MAX_SCORES ? r->nscores : -1;
}

void save_add_score(const char *id, int score, const char *name) {
    int rank = save_score_rank(id, score), i;
    MissionRecord *r = save_record(id, 1);
    if (rank < 0 || !r)
        return;
    if (r->nscores < MAX_SCORES)
        r->nscores++;
    for (i = r->nscores - 1; i > rank; i--)
        r->scores[i] = r->scores[i - 1];
    r->scores[rank].score = score;
    memset(r->scores[rank].name, 0, sizeof(r->scores[rank].name));
    for (i = 0; i < 3 && name[i]; i++)
        r->scores[rank].name[i] = name[i];
}

/* ---------------------------------------------------------------- file */

static const char *best_names[] = { "none", "failed", "partial", "won" };

/* Version 2 of the controls swapped the default pitch keys (Down pulls
   up, like a stick). A file from before keeps rebound keys, but the old
   defaults are swapped once. */
#define CONTROLS_VERSION 2
static int file_controls;

static void handler(void *user, const char *section, const char *key, const char *value) {
    Settings *s = &save.settings;
    int i;
    (void)user;
    if (!strcmp(section, "settings")) {
        if (!strcmp(key, "difficulty"))
            s->difficulty = !strcmp(value, "easy") ? DIFF_EASY : DIFF_NORMAL;
        else if (!strcmp(key, "autopull"))
            s->autopull = atoi(value) != 0;
        else if (!strcmp(key, "aim_aid"))
            s->aim_aid = atoi(value) != 0;
        else if (!strcmp(key, "all_missions"))
            s->all_missions = atoi(value) != 0;
        else if (!strcmp(key, "volume"))
            s->volume = CLAMP(atoi(value), 0, 256);
        else if (!strcmp(key, "music"))
            s->music = CLAMP(atoi(value), 0, 256);
        else if (!strcmp(key, "fullscreen"))
            s->fullscreen = atoi(value) != 0;
        else if (!strcmp(key, "display"))
            s->display = !strcmp(value, "full") ? DISPLAY_FULL : DISPLAY_RETRO;
        else if (!strcmp(key, "controls"))
            file_controls = atoi(value);
        else if (!strcmp(key, "ui_scale"))
            s->ui_scale = CLAMP(atoi(value), 0, MAX_UI_SCALE);
        else if (!strcmp(key, "name")) {
            /* "_" stands for a space */
            for (i = 0; i < 3; i++)
                s->name[i] = value[i] && value[i] != '_' ? value[i] : ' ';
            s->name[3] = 0;
        }
        else if (!strncmp(key, "key_", 4))
            for (i = 0; i < N_BINDABLE; i++)
                if (!strcmp(key + 4, bindable[i].id)) {
                    int k = key_from_name(value);
                    if (k)
                        s->keys[i] = k;
                }
    } else if (!strncmp(section, "mission ", 8)) {
        MissionRecord *r = save_record(section + 8, 1);
        if (!r)
            return;
        if (!strcmp(key, "best")) {
            for (i = 0; i < ARRAY_LEN(best_names); i++)
                if (!strcmp(value, best_names[i]))
                    r->best = i;
        } else if (!strcmp(key, "score") && r->nscores < MAX_SCORES) {
            ScoreEntry *e = &r->scores[r->nscores];
            char name[8] = "";
            if (sscanf(value, "%d %7s", &e->score, name) >= 1) {
                for (i = 0; i < 3; i++)
                    e->name[i] = name[i] && name[i] != '_' ? name[i] : ' ';
                e->name[3] = 0;
                r->nscores++;
            }
        }
    }
}

int save_load(void) {
    save_defaults();
    if (!path)
        return 0;
    file_controls = 0;                  /* no "controls" line: an old file */
    {
        int ok = ini_load(path, handler, NULL), pull = -1, push = -1, i;
        if (!ok || file_controls >= CONTROLS_VERSION)
            return ok;
        for (i = 0; i < N_BINDABLE; i++) {
            if (bindable[i].act == ACT_PULL)
                pull = i;
            if (bindable[i].act == ACT_PUSH)
                push = i;
        }
        if (pull >= 0 && push >= 0 && save.settings.keys[pull] == bindable[push].def &&
            save.settings.keys[push] == bindable[pull].def) {
            save.settings.keys[pull] = bindable[pull].def;
            save.settings.keys[push] = bindable[push].def;
        }
        return ok;
    }
}

int save_store(void) {
    FILE *f;
    const Settings *s = &save.settings;
    int i, j;
    if (!path)
        return 0;
    f = fopen(path, "w");
    if (!f)
        return 0;
    fprintf(f, "# Stuka: options, campaign progress and high scores\n\n[settings]\n");
    fprintf(f, "difficulty = %s\n", s->difficulty == DIFF_EASY ? "easy" : "normal");
    fprintf(f, "autopull = %d\naim_aid = %d\nall_missions = %d\nvolume = %d\nmusic = %d\nfullscreen = %d\n",
            s->autopull, s->aim_aid, s->all_missions, s->volume, s->music, s->fullscreen);
    fprintf(f, "controls = %d\n", CONTROLS_VERSION);
    fprintf(f, "display = %s\nui_scale = %d\n", s->display == DISPLAY_FULL ? "full" : "retro", s->ui_scale);
    {
        char nm[4];
        for (i = 0; i < 3; i++)
            nm[i] = s->name[i] && s->name[i] != ' ' ? s->name[i] : '_';
        nm[3] = 0;
        fprintf(f, "name = %s\n", nm);
    }
    for (i = 0; i < N_BINDABLE; i++)
        fprintf(f, "key_%s = %s\n", bindable[i].id, key_name(s->keys[i]));
    for (i = 0; i < save.nrec; i++) {
        const MissionRecord *r = &save.rec[i];
        fprintf(f, "\n[mission %s]\nbest = %s\n", r->id, best_names[r->best]);
        for (j = 0; j < r->nscores; j++) {
            const char *n = r->scores[j].name;
            char nm[4];
            int k;
            for (k = 0; k < 3; k++)
                nm[k] = n[k] && n[k] != ' ' ? n[k] : '_';
            nm[3] = 0;
            fprintf(f, "score = %d %s\n", r->scores[j].score, nm);
        }
    }
    fclose(f);
    plat_file_saved(path);
    return 1;
}

void save_apply_settings(void) {
    int i;
    for (i = 0; i < N_BINDABLE; i++)
        plat_bind_key(bindable[i].act, save.settings.keys[i]);
    plat_set_master_volume(save.settings.volume);
    audio_music_volume(save.settings.music);
    plat_set_fullscreen(save.settings.fullscreen);
}
