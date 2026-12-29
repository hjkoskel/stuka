/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* rules_host.c -- the reference of game/rules.s */

#include "../game/fighters.h"
#include "../game/flight64.h"
#include "../game/game.h"
#include "../game/mission64.h"
#include "../game/rules.h"
#include "../game/strip.h"
#include "../game/units64.h"
#include "../game/vehicles.h"

u8 ms_result, ms_lost, ms_goal[N_GOALS], ms_fired[N_EVENTS], ms_alarm, ms_told, ms_scan, ms_stop, ms_kills;
u8 tg_total[8], tg_dead[8];

#define W(at, k, size) ((u16)(M8((at) + (k)) | M8((at) + (size) + (k)) << 8))

static u8 tags(int i) {
    return M8(M16(MF_OBJECTS) + 12 * i + 11);
}

static void count(u8 *n, int i) {
    int b;
    for (b = 0; b < 8; b++)
        n[b] += tags(i) >> b & 1;
}

void rules_start(void) {
    int i;
    ms_result = ms_lost = ms_alarm = ms_told = ms_scan = ms_kills = 0;
    ms_stop = NONE;
    for (i = 0; i < N_EVENTS; i++)
        ms_fired[i] = 0;
    for (i = 0; i < 8; i++)
        tg_total[i] = tg_dead[i] = 0;
    for (i = 0; i < N_GOALS; i++) {
        ms_goal[i] = 0;
        if (i < M8(MF_NGOALS) && M8(MF_GO_TYPE + i) == GOAL_STOP)
            ms_stop = (u8)i;
    }
    for (i = 0; i < un_n; i++)
        if (un_flags[i] & UF_ALIVE)
            count(tg_total, i);
}

void rules_lost(u8 i) {
    if (un_flags[i] & UF_SOVIET)
        ms_kills++;
    count(tg_dead, i);
}

/* a wave of units that waited outside the world */
static void arrive(u8 wave) {
    int i, at, from;
    for (i = 0; i < ve_n; i++) {
        at = M16(MF_VEHICLES) + 8 * i;
        from = M16(MF_OBJECTS) + 12 * i;
        if (M8(at + 4) >> 4 != wave)
            continue;
        un_xl[i] = M8(from + 2);
        un_xh[i] = M8(from + 3);
        un_yl[i] = M8(from + 4);
        un_yh[i] = M8(from + 5);
        un_flags[i] |= UF_ALIVE;
        count(tg_total, i);
    }
}

static void event(int k) {
    u16 a = W(MF_EV_A, k, 16), b = W(MF_EV_B, k, 16), arg = W(MF_EV_ARG, k, 16);
    int go = 0, n = M8(MF_EV_B + k), tag = M8(MF_EV_A + k);
    switch (M8(MF_EV_TRIGGER + k)) {
    case 0:
        go = g_tick >= a;
        break;
    case 1:
        go = ms_alarm;
        break;
    case 2:
        go = tg_total[tag] && tg_dead[tag] >= (n ? n : tg_total[tag]);
        break;
    default:
        go = !pl_dead && (u16)fl_x >= a && (u16)fl_x <= b;
        break;
    }
    if (!go)
        return;
    ms_fired[k] = 1;
    if (M8(MF_EV_ACTION + k) == 0)
        news(arg);
    else if (M8(MF_EV_ACTION + k) == 1)
        arrive((u8)arg);
    else if (!fighters_wave(arg))
        ms_fired[k] = 0;                /* no room: when some of them are gone */
}

static void result(u8 r, u16 message) {
    ms_result = r;
    news(message);
}

static void done(int k) {
    ms_goal[k] = 1;
    if (W(MF_GO_DONE, k, 4))
        news(W(MF_GO_DONE, k, 4));
}

static void failed(int k) {
    ms_goal[k] = 2;
    result(RES_FAILED, W(MF_GO_FAILED, k, 4));
}

/* is everything done? But for the landing, if land is 0 */
static int all_done(int land) {
    int k;
    for (k = 0; k < M8(MF_NGOALS); k++)
        if (ms_goal[k] != 1 && M8(MF_GO_TYPE + k) != GOAL_PROTECT && (land || M8(MF_GO_TYPE + k) != GOAL_LAND))
            return 0;
    return 1;
}

static void goal(int k) {
    int tag = M8(MF_GO_TAG + k), n = M8(MF_GO_COUNT + k);
    if (!n)
        n = tg_total[tag];
    switch (M8(MF_GO_TYPE + k)) {
    case GOAL_DESTROY:
    case GOAL_STOP:
        if (tg_total[tag] && tg_dead[tag] >= n)
            done(k);
        break;
    case GOAL_PROTECT:
        if (tg_total[tag] - tg_dead[tag] < n)
            failed(k);
        break;
    default:
        if (!pl_dead && fl_ground && !fl_speed && (u16)fl_x >= M16(MF_HOME_X0) && (u16)fl_x <= M16(MF_HOME_X1) &&
            all_done(0))
            done(k);
        break;
    }
}

/* one vehicle per tick: has it got through? */
static void scan(void) {
    int i = ms_scan;
    if (++ms_scan >= ve_n)
        ms_scan = 0;
    if (ms_stop != NONE && !ms_goal[ms_stop] && i < ve_n && (un_flags[i] & UF_ALIVE) &&
        (tags(i) >> M8(MF_GO_TAG + ms_stop) & 1) &&
        (u16)(UN_X(i) + (un_w[i] >> 1)) < W(MF_GO_X0, ms_stop, 4))
        failed(ms_stop);
}

void rules_tick(void) {
    int k = g_tick & 3;
    if (ms_result)
        return;
    for (; k < M8(MF_NEVENTS); k += 4)
        if (!ms_fired[k])
            event(k);
    k = g_tick & 3;
    if (k < M8(MF_NGOALS) && !ms_goal[k])
        goal(k);
    if (!ms_result)
        scan();
    if (ms_result || k != 3)
        return;
    if (pl_dead) {
        if (pl_dead >= 37) {
            ms_lost = 1;
            k = all_done(0);
            result(k ? RES_PARTIAL : RES_FAILED, M16(k ? MF_SAY_PARTIAL : MF_SAY_LOST));
        }
    } else if (all_done(1)) {
        result(RES_WON, M16(MF_SAY_WON));
    } else if (!ms_told && all_done(0)) {
        ms_told = 1;
        news(M16(MF_SAY_RETURN));
    }
}

void rules_go_on(void) {
    ms_result = ms_lost = 0;
}
