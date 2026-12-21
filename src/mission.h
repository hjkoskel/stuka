/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* mission.h -- missions loaded from data/missions/<id>.txt: terrain,
   objects, objectives and events. Replaces Triplane's hard-coded
   tripmis.cpp. */

#ifndef STUKA_MISSION_H
#define STUKA_MISSION_H

#include "types.h"
#include "world.h"

#define MAX_OBJECTIVES 8
#define MAX_EVENTS     24
#define MAX_TAGS       16
#define MAX_MOBJ       160
#define MAX_BRIEF      2048
#define MAX_MISSIONS   32

#define OBJ_DESTROY 0      /* destroy tagged units: all, or count */
#define OBJ_STOP    1      /* tagged units must not cross x; done when all destroyed */
#define OBJ_PROTECT 2      /* at least count tagged units must survive */
#define OBJ_REACH   3      /* fly over x0..x1 */
#define OBJ_LAND    4      /* land at home once the other objectives are done */

#define OS_PENDING 0
#define OS_DONE    1
#define OS_FAILED  2

#define EV_TIME      0
#define EV_ALARM     1
#define EV_DESTROYED 2
#define EV_ENTER     3

#define SEASON_SUMMER 0
#define SEASON_AUTUMN 1
#define SEASON_WINTER 2
#define SEASON_STEPPE 3   /* dry high summer on the steppe */

typedef struct {
    int type;
    u16 tag;
    int count;           /* 0 = all */
    int x0, x1;
    int side;            /* OBJ_STOP: the units come from this side of x0 */
    int state;           /* OS_* */
    char text[56];
} Objective;

typedef struct {
    int trigger;         /* EV_* */
    int t;               /* EV_TIME: seconds */
    u16 tag;             /* EV_DESTROYED */
    int count;           /* EV_DESTROYED: how many, 0 = all */
    int x0, x1;          /* EV_ENTER */
    int fired;
    char action[160];    /* "message TEXT", "spawn OBJECT", "fighters WAVE", "escort TYPE N" */
} MissionEvent;

typedef struct {
    char id[16];
    char title[48];
    char date[32];
    int season;
    int light;           /* LIGHT_*: dawn and dusk grade the colours */
    char plane[16];
    char escort[32];     /* "TYPE COUNT": German fighters join once airborne */
    int time_limit;      /* seconds, 0 = none */
    char briefing[MAX_BRIEF];
    TerrainDef terrain;
    int home_x0, home_x1, start_x, start_left;
    int nobjs;
    char objs[MAX_MOBJ][160];
    int nobjectives;
    Objective objectives[MAX_OBJECTIVES];
    int nevents;
    MissionEvent events[MAX_EVENTS];
    int ntags;
    char tags[MAX_TAGS][16];
    int alarm;           /* the enemy has been alerted */
    int all_done_shown;
} Mission;

extern Mission mission;

/* the mission list, from data/missions/index.txt */
int  mission_list(char ids[][16], char titles[][48], int max);

int  mission_load(const char *id);
void mission_spawn(void);              /* after the world is built */
int  mission_spawn_line(const char *spec);
void mission_tick(void);               /* events and objectives */
void mission_alarm(void);
u16  mission_tag(const char *name);

int  mission_primary_done(void);       /* everything but landing is done */
int  mission_destroyed_with_tag(u16 tag);
int  mission_total_with_tag(u16 tag);

#endif
