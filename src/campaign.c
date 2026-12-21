/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "campaign.h"
#include "mission.h"
#include "save.h"
#include "ini.h"
#include "config.h"

Campaign campaign;
static char cur_section[64];

/* intro and ending may span several lines: each is a paragraph */
static void append(char *dst, size_t size, const char *text) {
    size_t n = strlen(dst);
    if (n && n + 2 < size) {
        dst[n++] = '\n';            /* a blank line between paragraphs */
        dst[n++] = '\n';
        dst[n] = 0;
    }
    if (n + 1 < size)
        strncat(dst, text, size - n - 1);
}

static void handler(void *user, const char *section, const char *key, const char *value) {
    Chapter *c;
    (void)user;
    if (!strcmp(section, "campaign")) {
        if (!strcmp(key, "ending"))
            append(campaign.ending, sizeof(campaign.ending), value);
        return;
    }
    if (strncmp(section, "chapter", 7))
        return;
    if (strcmp(section, cur_section)) {
        /* a new [chapter N] */
        if (campaign.nchapters >= MAX_CHAPTERS)
            return;
        strncpy(cur_section, section, sizeof(cur_section) - 1);
        campaign.ch[campaign.nchapters].first = campaign.nmissions;
        campaign.nchapters++;
    }
    c = &campaign.ch[campaign.nchapters - 1];
    if (!strcmp(key, "title"))
        strncpy(c->title, value, sizeof(c->title) - 1);
    else if (!strcmp(key, "date"))
        strncpy(c->date, value, sizeof(c->date) - 1);
    else if (!strcmp(key, "intro"))
        append(c->intro, sizeof(c->intro), value);
    else if (!strcmp(key, "missions")) {
        const char *p = value;
        while (*p && c->nmissions < MAX_CH_MISSIONS) {
            char id[16];
            int n = 0;
            while (*p == ' ')
                p++;
            if (sscanf(p, "%15s%n", id, &n) != 1)
                break;
            strcpy(campaign.ids[campaign.nmissions], id);
            campaign.chapter_of[campaign.nmissions] = campaign.nchapters - 1;
            campaign.nmissions++;
            c->nmissions++;
            p += n;
        }
    }
}

int campaign_load(void) {
    static char ids[MAX_MISSIONS][16], titles[MAX_MISSIONS][48];
    int n, i, k;
    memset(&campaign, 0, sizeof(campaign));
    cur_section[0] = 0;
    if (!ini_load(DATA_DIR "campaign.txt", handler, NULL))
        return 0;
    /* titles from the mission files */
    n = mission_list(ids, titles, MAX_MISSIONS);
    for (i = 0; i < campaign.nmissions; i++) {
        strcpy(campaign.titles[i], campaign.ids[i]);
        for (k = 0; k < n; k++)
            if (!strcmp(ids[k], campaign.ids[i]))
                strcpy(campaign.titles[i], titles[k]);
    }
    return campaign.nmissions > 0;
}

int campaign_index(const char *id) {
    int i;
    for (i = 0; id && i < campaign.nmissions; i++)
        if (!strcmp(campaign.ids[i], id))
            return i;
    return -1;
}

int campaign_done(int i) {
    return i >= 0 && i < campaign.nmissions && save_best(campaign.ids[i]) >= BEST_PARTIAL;
}

int campaign_unlocked(int i) {
    if (i < 0 || i >= campaign.nmissions)
        return 0;
    if (save.settings.all_missions)
        return 1;                       /* the option: no restrictions */
    return i == 0 || campaign_done(i - 1);
}

int campaign_next(void) {
    int i;
    for (i = 0; i < campaign.nmissions; i++)
        if (!campaign_done(i))
            return campaign_unlocked(i) ? i : -1;
    return -1;
}

int campaign_complete(void) {
    return campaign.nmissions > 0 && campaign_done(campaign.nmissions - 1);
}
