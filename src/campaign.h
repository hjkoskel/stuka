/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* campaign.h -- the campaign: chapters of missions flown in order
   (data/campaign.txt). A mission is unlocked when it is the first one, or
   when the mission before it was accomplished (also when the aircraft
   was lost afterwards). Accomplished missions can be flown again. */

#ifndef STUKA_CAMPAIGN_H
#define STUKA_CAMPAIGN_H

#define MAX_CHAPTERS    8
#define MAX_CH_MISSIONS 8

typedef struct {
    char title[40];
    char date[40];
    char intro[700];
    int first;               /* flat index of its first mission */
    int nmissions;
} Chapter;

typedef struct {
    int nchapters;
    Chapter ch[MAX_CHAPTERS];
    int nmissions;           /* all chapters */
    char ids[MAX_CHAPTERS * MAX_CH_MISSIONS][16];
    char titles[MAX_CHAPTERS * MAX_CH_MISSIONS][48];
    int chapter_of[MAX_CHAPTERS * MAX_CH_MISSIONS];
    char ending[700];
} Campaign;

extern Campaign campaign;

int  campaign_load(void);                 /* 0 = missing or empty */
int  campaign_index(const char *id);      /* flat index, -1 = not in it */
int  campaign_unlocked(int i);       /* always, with the all-missions option */
int  campaign_done(int i);                /* accomplished at least once */
int  campaign_next(void);                 /* first unlocked, not done; -1 = all done */
int  campaign_complete(void);

#endif
