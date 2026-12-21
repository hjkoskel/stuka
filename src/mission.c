/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mission.h"
#include "palette.h"
#include "ini.h"
#include "units.h"
#include "infantry.h"
#include "fighters.h"
#include "player.h"
#include "game.h"
#include "fixmath.h"
#include "config.h"

Mission mission;

/* ---------------------------------------------------------------- helpers */

/* value of "key=..." in a space-separated parameter list, or NULL */
static const char *param(const char *s, const char *key) {
    size_t n = strlen(key);
    const char *p = s;
    while ((p = strstr(p, key)) != NULL) {
        if ((p == s || p[-1] == ' ') && p[n] == '=')
            return p + n + 1;
        p += n;
    }
    return NULL;
}

static int param_int(const char *s, const char *key, int def) {
    const char *v = param(s, key);
    return v ? atoi(v) : def;
}

/* "a-b" -> a, b */
static int parse_range(const char *v, int *a, int *b) {
    const char *dash;
    if (!v)
        return 0;
    *a = atoi(v);
    dash = strchr(v + 1, '-');
    *b = dash ? atoi(dash + 1) : *a;
    return 1;
}

/* copy a parameter word (up to a space) */
static void param_word(const char *s, const char *key, char *out, int max) {
    const char *v = param(s, key);
    int i = 0;
    out[0] = 0;
    if (!v)
        return;
    while (v[i] && v[i] != ' ' && i < max - 1) {
        out[i] = v[i];
        i++;
    }
    out[i] = 0;
}

static void upcase(char *s) {
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z')
            *s = (char)(*s - 'a' + 'A');
}

u16 mission_tag(const char *name) {
    int i;
    if (!name || !name[0])
        return 0;
    if (!strcmp(name, "target"))
        return UTAG_TARGET;
    for (i = 0; i < mission.ntags; i++)
        if (!strcmp(mission.tags[i], name))
            return (u16)(2u << i);
    if (mission.ntags >= MAX_TAGS - 1) {
        fprintf(stderr, "stuka: too many tags in mission %s\n", mission.id);
        return 0;
    }
    strncpy(mission.tags[mission.ntags], name, sizeof(mission.tags[0]) - 1);
    return (u16)(2u << mission.ntags++);
}

static int surface_type(const char *s) {
    static const char *names[] = { "grass", "runway", "road", "water", "field", "rail", "wheat" };
    int i;
    for (i = 0; i < ARRAY_LEN(names); i++)
        if (!strncmp(s, names[i], strlen(names[i])))
            return i;
    return SURF_GRASS;
}

/* ---------------------------------------------------------------- loading */

static void parse_terrain(const char *key, const char *value) {
    TerrainDef *t = &mission.terrain;
    const char *p = value;
    if (!strcmp(key, "width")) {
        t->width = atoi(value);
    } else if (!strcmp(key, "seed")) {
        t->seed = (u32)atol(value);
    } else if (!strcmp(key, "profile")) {
        /* x:y x:y ... (may continue over several profile lines) */
        while (*p && t->nkeys < MAX_TKEYS) {
            const char *colon;
            while (*p == ' ')
                p++;
            if (!*p)
                break;
            colon = strchr(p, ':');
            if (!colon)
                break;
            t->keys[t->nkeys].x = atoi(p);
            t->keys[t->nkeys].y = atoi(colon + 1);
            t->nkeys++;
            p = strchr(colon, ' ');
            if (!p)
                break;
        }
    } else if (!strcmp(key, "surface")) {
        /* x0-x1:type[/trees] ... */
        while (*p && t->nsegs < MAX_TSEGS) {
            TerrainSeg *g = &t->segs[t->nsegs];
            const char *colon, *slash;
            while (*p == ' ')
                p++;
            if (!*p)
                break;
            colon = strchr(p, ':');
            if (!colon)
                break;
            parse_range(p, &g->x0, &g->x1);
            g->type = surface_type(colon + 1);
            slash = strchr(colon, '/');
            p = strchr(colon, ' ');
            g->trees = (slash && (!p || slash < p)) ? atoi(slash + 1) : 0;
            t->nsegs++;
            if (!p)
                break;
        }
    } else if (!strcmp(key, "craters")) {
        /* x0-x1 count: old shell holes */
        const char *sp = strchr(value, ' ');
        if (t->ncrater_fields < MAX_TFEAT && parse_range(value, &t->crater_x0[t->ncrater_fields],
                                                         &t->crater_x1[t->ncrater_fields])) {
            t->crater_n[t->ncrater_fields] = sp ? atoi(sp + 1) : 4;
            t->ncrater_fields++;
        }
    } else if (!strcmp(key, "trenches")) {
        /* x x x ...: trench lines across the view */
        while (*p && t->ntrenches < MAX_TFEAT) {
            while (*p == ' ')
                p++;
            if (!*p)
                break;
            t->trench_x[t->ntrenches++] = atoi(p);
            p = strchr(p, ' ');
            if (!p)
                break;
        }
    } else if (!strcmp(key, "smoke")) {
        t->far_smoke = atoi(value);
    } else if (!strcmp(key, "clouds")) {
        const char *sp = strchr(value, ' ');
        t->clouds = atoi(value);
        if (sp)
            parse_range(sp + 1, &t->cloud_top, &t->cloud_bottom);
    }
}

static void parse_objective(const char *key, const char *value) {
    Objective *o;
    const char *text;
    char tagname[16];
    if (mission.nobjectives >= MAX_OBJECTIVES)
        return;
    o = &mission.objectives[mission.nobjectives];
    memset(o, 0, sizeof(*o));
    if (!strcmp(key, "destroy"))
        o->type = OBJ_DESTROY;
    else if (!strcmp(key, "stop"))
        o->type = OBJ_STOP;
    else if (!strcmp(key, "protect"))
        o->type = OBJ_PROTECT;
    else if (!strcmp(key, "reach"))
        o->type = OBJ_REACH;
    else if (!strcmp(key, "land"))
        o->type = OBJ_LAND;
    else
        return;
    param_word(value, "tag", tagname, sizeof(tagname));
    o->tag = mission_tag(tagname);
    {
        const char *c = param(value, "count");
        o->count = (c && strncmp(c, "all", 3)) ? atoi(c) : 0;
    }
    if (param(value, "x"))
        parse_range(param(value, "x"), &o->x0, &o->x1);

    text = param(value, "text");
    if (text) {
        strncpy(o->text, text, sizeof(o->text) - 1);
    } else {
        switch (o->type) {
        case OBJ_DESTROY:
            if (o->count)
                sprintf(o->text, "DESTROY %d %.20s", o->count, tagname);
            else
                sprintf(o->text, "DESTROY ALL %.20s", tagname);
            break;
        case OBJ_STOP:
            sprintf(o->text, "STOP THE %.20s", tagname);
            break;
        case OBJ_PROTECT:
            sprintf(o->text, "PROTECT THE %.20s", tagname);
            break;
        case OBJ_REACH:
            strcpy(o->text, "REACH THE TARGET AREA");
            break;
        default:
            strcpy(o->text, "LAND AT HOME BASE");
            break;
        }
    }
    upcase(o->text);
    mission.nobjectives++;
}

static void parse_event(const char *value) {
    MissionEvent *e;
    const char *colon = strchr(value, ':');
    char trig[16];
    if (!colon || mission.nevents >= MAX_EVENTS)
        return;
    e = &mission.events[mission.nevents];
    memset(e, 0, sizeof(*e));
    sscanf(value, "%15s", trig);
    if (!strcmp(trig, "time")) {
        e->trigger = EV_TIME;
        e->t = atoi(value + 4);
    } else if (!strcmp(trig, "alarm")) {
        e->trigger = EV_ALARM;
    } else if (!strcmp(trig, "destroyed")) {
        char tagname[16];
        e->trigger = EV_DESTROYED;
        param_word(value, "tag", tagname, sizeof(tagname));
        e->tag = mission_tag(tagname);
        e->count = param_int(value, "count", 0);
    } else if (!strcmp(trig, "enter")) {
        e->trigger = EV_ENTER;
        parse_range(value + 5, &e->x0, &e->x1);
    } else {
        fprintf(stderr, "stuka: unknown event '%s'\n", trig);
        return;
    }
    colon++;
    while (*colon == ' ')
        colon++;
    strncpy(e->action, colon, sizeof(e->action) - 1);
    mission.nevents++;
}

static void mission_handler(void *user, const char *section, const char *key, const char *value) {
    (void)user;
    if (!strcmp(section, "mission")) {
        if (!strcmp(key, "id"))
            strncpy(mission.id, value, sizeof(mission.id) - 1);
        else if (!strcmp(key, "title"))
            strncpy(mission.title, value, sizeof(mission.title) - 1);
        else if (!strcmp(key, "date"))
            strncpy(mission.date, value, sizeof(mission.date) - 1);
        else if (!strcmp(key, "season"))
            mission.season = !strcmp(value, "winter") ? SEASON_WINTER :
                             !strcmp(value, "autumn") ? SEASON_AUTUMN :
                             !strcmp(value, "steppe") ? SEASON_STEPPE : SEASON_SUMMER;
        else if (!strcmp(key, "light"))
            mission.light = !strcmp(value, "dawn") ? LIGHT_DAWN : !strcmp(value, "dusk") ? LIGHT_DUSK : LIGHT_DAY;
        else if (!strcmp(key, "plane"))
            strncpy(mission.plane, value, sizeof(mission.plane) - 1);
        else if (!strcmp(key, "escort"))
            strncpy(mission.escort, value, sizeof(mission.escort) - 1);
        else if (!strcmp(key, "time"))
            mission.time_limit = atoi(value);
        else if (!strcmp(key, "briefing")) {
            char path[128];
            FILE *f;
            size_t n;
            sprintf(path, DATA_DIR "%.100s", value);
            f = fopen(path, "r");
            if (f) {
                n = fread(mission.briefing, 1, MAX_BRIEF - 1, f);
                mission.briefing[n] = 0;
                fclose(f);
            }
        }
    } else if (!strcmp(section, "terrain")) {
        parse_terrain(key, value);
    } else if (!strcmp(section, "home")) {
        if (!strcmp(key, "runway"))
            parse_range(value, &mission.home_x0, &mission.home_x1);
        else if (!strcmp(key, "start")) {
            mission.start_x = atoi(value);
            mission.start_left = strchr(value, 'L') != NULL;
        }
    } else if (!strcmp(section, "objects")) {
        if (mission.nobjs < MAX_MOBJ)
            strncpy(mission.objs[mission.nobjs++], value, sizeof(mission.objs[0]) - 1);
    } else if (!strcmp(section, "objectives")) {
        parse_objective(key, value);
    } else if (!strcmp(section, "events")) {
        parse_event(value);
    }
}

int mission_load(const char *id) {
    char path[128];
    memset(&mission, 0, sizeof(mission));
    strncpy(mission.id, id, sizeof(mission.id) - 1);
    strcpy(mission.plane, "ju87b2");
    mission.terrain.clouds = 16;
    mission.terrain.cloud_top = 160;
    mission.terrain.cloud_bottom = 620;
    sprintf(path, DATA_DIR "missions/%.40s.txt", id);
    if (!ini_load(path, mission_handler, NULL)) {
        fprintf(stderr, "stuka: cannot read mission %s\n", path);
        return 0;
    }
    if (mission.terrain.width < SCREEN_W * 2 || mission.terrain.nkeys < 2) {
        fprintf(stderr, "stuka: mission %s has no terrain\n", id);
        return 0;
    }
    if (!mission.start_x)
        mission.start_x = mission.home_x0 + 50;
    return 1;
}

/* index.txt: one mission id per line */
static char list_title[48];
static void title_handler(void *user, const char *section, const char *key, const char *value) {
    (void)user;
    if (!strcmp(section, "mission") && !strcmp(key, "title"))
        strncpy(list_title, value, sizeof(list_title) - 1);
}

int mission_list(char ids[][16], char titles[][48], int max) {
    FILE *f = fopen(DATA_DIR "missions/index.txt", "r");
    char line[256], path[128];
    int n = 0;
    if (!f)
        return 0;
    while (n < max && fgets(line, sizeof(line), f)) {
        char id[16];
        if (line[0] == '#' || sscanf(line, "%15s", id) != 1)
            continue;
        strcpy(ids[n], id);
        memset(list_title, 0, sizeof(list_title));
        sprintf(path, DATA_DIR "missions/%.40s.txt", id);
        ini_load(path, title_handler, NULL);
        strcpy(titles[n], list_title[0] ? list_title : id);
        n++;
    }
    fclose(f);
    return n;
}

/* ---------------------------------------------------------------- spawning */

/* "<type> <x> [L|R] [flags]" -- flags: target tag=NAME route=A-B patrol
   count=N spacing=PX cars=A,B,C cartag=NAME n=N (squads) nocrew german
   wreck (already burnt out: scenery, not a target).
   Train cars get the locomotive's tags, or target + cartag if given. */
int mission_spawn_line(const char *spec) {
    char type[24], dirc[8];
    int x, dir = -1, count, spacing, k, side;
    u16 tag = 0;
    char tagname[16];
    int r0 = 0, r1 = 0, have_route;

    dirc[0] = 0;
    if (sscanf(spec, "%23s %d %7s", type, &x, dirc) < 2) {
        fprintf(stderr, "stuka: bad object line '%s'\n", spec);
        return 0;
    }
    if (!strcmp(dirc, "R"))
        dir = 1;

    if (!strcmp(type, "squad")) {
        infantry_squad(x, param_int(spec, "n", 4), param_int(spec, "spacing", 7));
        return 1;
    }

    if (strstr(spec, " target"))
        tag |= UTAG_TARGET;
    param_word(spec, "tag", tagname, sizeof(tagname));
    tag |= mission_tag(tagname);
    count = MAX(1, param_int(spec, "count", 1));
    spacing = param_int(spec, "spacing", 34);
    have_route = parse_range(param(spec, "route"), &r0, &r1);
    side = strstr(spec, " german") ? SIDE_GERMAN : SIDE_SOVIET;

    for (k = 0; k < count; k++) {
        /* columns extend behind the leader */
        int u = unit_spawn(type, x - dir * k * spacing, dir, side, tag);
        if (u < 0)
            return 0;
        if (strstr(spec, " wreck")) {
            unit_wreck(u);
            continue;
        }
        if (have_route)
            unit_route(u, r0, r1, strstr(spec, " patrol") ? ROUTE_PATROL : ROUTE_ONEWAY);
        if (unit_types[units[u].type].kind == UK_GUN && !strstr(spec, " nocrew"))
            infantry_crew_gun(u);
        if (param(spec, "cars")) {
            /* a train: cars coupled behind the locomotive */
            const char *c = param(spec, "cars");
            int prev_hw = unit_types[units[u].type].img[0]->w / 2, off = 0;
            u16 car_tag = tag;
            if (param(spec, "cartag")) {
                char ctn[16];
                param_word(spec, "cartag", ctn, sizeof(ctn));
                car_tag = (u16)((tag & UTAG_TARGET) | mission_tag(ctn));
            }
            while (*c && *c != ' ') {
                char car[24];
                int i = 0, cu, hw, ct;
                while (*c && *c != ',' && *c != ' ' && i < 23)
                    car[i++] = *c++;
                car[i] = 0;
                if (*c == ',')
                    c++;
                ct = unit_type_find(car);
                if (ct < 0) {
                    fprintf(stderr, "stuka: unknown car '%s'\n", car);
                    return 0;
                }
                hw = unit_types[ct].img[0]->w / 2;
                off += prev_hw + hw + 1;
                prev_hw = hw;
                cu = unit_spawn(car, x - dir * off, dir, side, car_tag);
                unit_link(cu, u);
            }
            break;          /* trains are never repeated */
        }
    }
    return 1;
}

void mission_spawn(void) {
    int i;
    for (i = 0; i < mission.nobjs; i++)
        mission_spawn_line(mission.objs[i]);
}

/* ---------------------------------------------------------------- state */

int mission_total_with_tag(u16 tag) {
    int i, n = 0;
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && (units[i].tag & tag))
            n++;
    return n;
}

int mission_destroyed_with_tag(u16 tag) {
    int i, n = 0;
    for (i = 0; i < MAX_UNITS; i++)
        if (units[i].active && !units[i].alive && (units[i].tag & tag))
            n++;
    return n;
}

void mission_alarm(void) {
    mission.alarm = 1;
}

int mission_primary_done(void) {
    int i;
    for (i = 0; i < mission.nobjectives; i++) {
        const Objective *o = &mission.objectives[i];
        if (o->type == OBJ_LAND || o->type == OBJ_PROTECT)
            continue;
        if (o->state != OS_DONE)
            return 0;
    }
    return 1;
}

static void run_action(const char *a) {
    if (!strncmp(a, "message ", 8))
        game_message(a + 8, 150);
    else if (!strncmp(a, "spawn ", 6))
        mission_spawn_line(a + 6);
    else if (!strncmp(a, "fighters ", 9))
        fighters_spawn_wave(a + 9);
    else if (!strncmp(a, "escort ", 7))
        fighters_escort_join(a + 7);
    else
        fprintf(stderr, "stuka: unknown event action '%s'\n", a);
}

static void tick_events(void) {
    const Flight *f = &player.fl;
    int i;
    for (i = 0; i < mission.nevents; i++) {
        MissionEvent *e = &mission.events[i];
        int go = 0;
        if (e->fired)
            continue;
        switch (e->trigger) {
        case EV_TIME:
            go = game.tick >= e->t * TICK_HZ;
            break;
        case EV_ALARM:
            go = mission.alarm;
            break;
        case EV_DESTROYED: {
            int total = mission_total_with_tag(e->tag), dead = mission_destroyed_with_tag(e->tag);
            go = total > 0 && (e->count ? dead >= e->count : dead == total);
            break;
        }
        case EV_ENTER:
            go = player.state != PS_DEAD && FX_INT(f->x) >= e->x0 && FX_INT(f->x) <= e->x1;
            break;
        }
        if (go) {
            e->fired = 1;
            run_action(e->action);
        }
    }
}

static void tick_objective(Objective *o) {
    const Flight *f = &player.fl;
    int total, dead, i;
    if (o->state != OS_PENDING && o->type != OBJ_PROTECT)
        return;
    switch (o->type) {
    case OBJ_DESTROY:
        total = mission_total_with_tag(o->tag);
        dead = mission_destroyed_with_tag(o->tag);
        if (total > 0 && dead >= (o->count ? o->count : total))
            o->state = OS_DONE;
        break;
    case OBJ_STOP:
        total = mission_total_with_tag(o->tag);
        dead = mission_destroyed_with_tag(o->tag);
        for (i = 0; i < MAX_UNITS; i++) {
            const Unit *u = &units[i];
            if (!u->active || !u->alive || !(u->tag & o->tag))
                continue;
            if (!o->side)
                o->side = u->x > o->x0 ? 1 : -1;
            if ((u->x - o->x0) * o->side <= 0)
                o->state = OS_FAILED;
        }
        if (o->state == OS_PENDING && total > 0 && dead == total)
            o->state = OS_DONE;
        break;
    case OBJ_PROTECT:
        total = mission_total_with_tag(o->tag);
        dead = mission_destroyed_with_tag(o->tag);
        if (total - dead < (o->count ? o->count : total))
            o->state = OS_FAILED;
        break;
    case OBJ_REACH:
        if (player.state != PS_DEAD && !f->on_ground && FX_INT(f->x) >= o->x0 && FX_INT(f->x) <= o->x1)
            o->state = OS_DONE;
        break;
    case OBJ_LAND:
        if (mission_primary_done() && player.state != PS_DEAD && f->on_ground && f->speed == 0 &&
            FX_INT(f->x) >= game.home_x0 && FX_INT(f->x) <= game.home_x1)
            o->state = OS_DONE;
        break;
    }
}

void mission_tick(void) {
    int i, all = 1, has_land = 0;
    if (game.result != RESULT_NONE)
        return;
    tick_events();
    for (i = 0; i < mission.nobjectives; i++) {
        Objective *o = &mission.objectives[i];
        int before = o->state;
        tick_objective(o);
        if (before != OS_DONE && o->state == OS_DONE && o->type != OBJ_LAND) {
            char msg[72];
            sprintf(msg, "COMPLETE: %.56s", o->text);
            game_message(msg, 120);
        }
        if (o->state == OS_FAILED) {
            game_set_result(RESULT_FAILED, o->text);
            return;
        }
        if (o->type == OBJ_LAND)
            has_land = 1;
        if (o->state != OS_DONE && o->type != OBJ_PROTECT)
            all = 0;
    }
    if (player.state == PS_DEAD) {
        if (player.dead_timer > 45) {
            if (mission_primary_done() && mission.nobjectives > 0)
                game_set_result(RESULT_PARTIAL, "OBJECTIVES COMPLETE - AIRCRAFT LOST");
            else
                game_set_result(RESULT_FAILED, "AIRCRAFT LOST");
            game.result_lost = 1;
        }
        return;
    }
    if (mission.nobjectives > 0 && all) {
        game_set_result(RESULT_WON, "ALL OBJECTIVES COMPLETE");
        return;
    }
    if (has_land && mission_primary_done() && !mission.all_done_shown) {
        mission.all_done_shown = 1;
        game_message("OBJECTIVES COMPLETE - RETURN TO BASE AND LAND", 180);
    }
    if (mission.time_limit && game.tick >= mission.time_limit * TICK_HZ)
        game_set_result(RESULT_FAILED, "OUT OF TIME");
}
