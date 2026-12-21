/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * main.c -- entry point, fixed-tick main loop and top-level states.
 *
 * Options:
 *   --version          print the version and quit
 *   --scale N          window scale (default 3)
 *   --mission ID       start this mission directly (data/missions/ID.txt)
 *   --plane ID         fly this aircraft instead of the mission's (ju87b2, ju87g1, ju87d5)
 *   --brief            with --mission: show the briefing first
 *   --title            start at the title screen even with --script
 *   --script FILE      scripted input (implies --mission range)
 *   --ticks N          quit after N game ticks
 *   --shot T:FILE      save a screenshot after tick T (repeatable)
 *   --trace N          print the flight state every N ticks
 *   --no-defences      enemy guns and riflemen hold their fire and no
 *                      fighters scramble (testing)
 *   --air X ALT        start airborne at world x, ALT px above the ground,
 *                      heading right (testing)
 *   --save FILE        keep options, progress and scores in FILE (the
 *                      interactive game uses stuka.sav; scripted and timed
 *                      runs save nothing unless given this)
 *   --no-save          never read or write a save file
 *   --window WxH       the window's first size (headless: its pretend size)
 *   --fullres          fly at full resolution, overriding the setting
 *   --ui-scale N       with --fullres: UI pixel size (0 = automatic)
 *   --all-missions     turn on the option that opens every campaign mission
 *   --record FILE      save the replay of the first sortie flown in FILE
 *   --replay FILE      play a replay, check that it ends as recorded, quit
 *   --wave SPEC        spawn a fighter wave at the start, as the mission
 *                      action "fighters SPEC"; commas may stand for spaces
 *                      (e.g. i16,1,left,250)
 *
 * Script lines: "<tick> <ACTION> <ACTION> ..." -- the listed actions are
 * held from that tick until the next line. Actions: PULL PUSH FLIP THR_UP
 * THR_DOWN FIRE BOMB BRAKES AUTOPULL AIM DEBUG CONFIRM MENU UP DOWN LEFT RIGHT
 * RESTART DISPLAY REPLAY
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#include "config.h"
#include "plat.h"
#include "gfx.h"
#include "palette.h"
#include "game.h"
#include "aa.h"
#include "player.h"
#include "flight.h"
#include "sprite.h"
#include "effects.h"
#include "fixmath.h"
#include "world.h"
#include "menu.h"
#include "mission.h"
#include "fighters.h"
#include "save.h"
#include "campaign.h"
#include "screens.h"
#include "replay.h"
#include "audio.h"

#define TICK_MS_NUM 1000
#define MAX_SHOTS 32
#define MAX_SCRIPT 256

#define ST_TITLE    0
#define ST_SELECT   1
#define ST_BRIEF    2
#define ST_PLAY     3
#define ST_DEBRIEF  4
#define ST_CAMPAIGN 5
#define ST_CHAPTER  6
#define ST_SCORES   7
#define ST_OPTIONS  8
#define ST_CONTROLS 9
#define ST_NAME     10
#define ST_END      11
#define ST_AIRCRAFT 12     /* choosing the aircraft after the briefing */

static int state = ST_TITLE;
static int from_campaign = 0;    /* the mission was chosen on the campaign screen */
static int chosen = -1;          /* campaign index waiting behind a chapter intro */
static int recorded = 0;         /* this sortie's result is in the save data */
static int was_complete = 0;     /* campaign complete before this sortie */

/* how the next sortie starts: on the runway, or (testing) in the air and
   with a fighter wave */
static int sortie_air_x = -1, sortie_air_alt = 0;
static char sortie_wave[48] = "";

/* replays: when playback ends, the game goes to play_back (ST_DEBRIEF,
   ST_TITLE, or -1 to quit); the settings a replay overrides wait here */
static Replay loaded;                 /* a demo, or --replay */
static const char *record_path = NULL;
static int play_back = -1;
static const char *verdict = "-";     /* ok / diverged, for --replay */
static int kept_difficulty, kept_autopull, kept_aim, kept_aa, kept_fighters;
static int title_idle = 0, demo_next = 0;
static int help_open = 0;               /* F1: the controls help over any screen */
#define DEMO_IDLE (TICK_HZ * 25)
#define MAX_DEMOS 8

/* scripted input */
static struct { int tick; u32 held; } script[MAX_SCRIPT];
static int script_len = 0;
static struct { int tick; char path[128]; } shots[MAX_SHOTS];
static int shot_count = 0;

static const struct { const char *name; u32 act; } act_names[] = {
    { "PULL", ACT_PULL }, { "PUSH", ACT_PUSH }, { "FLIP", ACT_FLIP },
    { "THR_UP", ACT_THR_UP }, { "THR_DOWN", ACT_THR_DOWN }, { "FIRE", ACT_FIRE },
    { "BOMB", ACT_BOMB }, { "BRAKES", ACT_BRAKES }, { "AUTOPULL", ACT_AUTOPULL },
    { "AIM", ACT_DEBUG2 }, { "DEBUG", ACT_DEBUG3 }, { "CONFIRM", ACT_CONFIRM },
    { "MENU", ACT_MENU }, { "UP", ACT_UP }, { "DOWN", ACT_DOWN }, { "RESTART", ACT_RESTART },
    { "LEFT", ACT_LEFT }, { "RIGHT", ACT_RIGHT }, { "DISPLAY", ACT_DISPLAY },
    { "REPLAY", ACT_REPLAY }, { "HELP", ACT_HELP }
};

static int load_script(const char *path) {
    FILE *f = fopen(path, "r");
    char line[256];
    if (!f)
        return 0;
    while (fgets(line, sizeof(line), f) && script_len < MAX_SCRIPT) {
        char *tok;
        int i;
        if (line[0] == '#' || line[0] == '\n')
            continue;
        tok = strtok(line, " \t\r\n");
        if (!tok)
            continue;
        script[script_len].tick = atoi(tok);
        script[script_len].held = 0;
        while ((tok = strtok(NULL, " \t\r\n")) != NULL)
            for (i = 0; i < ARRAY_LEN(act_names); i++)
                if (!strcmp(tok, act_names[i].name))
                    script[script_len].held |= act_names[i].act;
        script_len++;
    }
    fclose(f);
    return 1;
}

static u32 script_held(int tick) {
    u32 held = 0;
    int i;
    for (i = 0; i < script_len; i++)
        if (script[i].tick <= tick)
            held = script[i].held;
    return held;
}

/* ---------------------------------------------------------------- states */

static int in_mission(void) {
    return state == ST_BRIEF || state == ST_AIRCRAFT || state == ST_PLAY || state == ST_DEBRIEF ||
           state == ST_NAME;
}

static int begin_game(const char *id, const char *plane) {
    static char mid[16];
    strncpy(mid, id, sizeof(mid) - 1);
    mid[sizeof(mid) - 1] = 0;
    if (!game_start(mid, plane)) {
        fprintf(stderr, "stuka: cannot start mission %s\n", mid);
        return 0;
    }
    return 1;
}

static int start_mission(const char *id, const char *plane) {
    if (!begin_game(id, plane))
        return 0;
    recorded = 0;
    was_complete = campaign_complete();
    return 1;
}

/* the testing start options: in the air, and a fighter wave */
static void apply_sortie_start(int air_x, int air_alt, const char *wave) {
    if (air_x >= 0) {
        player_spawn_air(player.fl.def, air_x, world_surface_y(air_x) - air_alt, 0, 2000);
        game_snap_camera();
        game_message("", 0);
    }
    if (wave && wave[0]) {
        char spec[64], *c;
        int was = fighters_enabled;
        strncpy(spec, wave, sizeof(spec) - 1);
        spec[sizeof(spec) - 1] = 0;
        for (c = spec; *c; c++)
            if (*c == ',')
                *c = ' ';
        fighters_enabled = 1;          /* even with --no-defences */
        fighters_spawn_wave(spec);
        fighters_enabled = was;
    }
}

/* ---------------------------------------------------------------- replays */

static void record_begin(void) {
    Replay *r = &replay_last;
    strncpy(r->mission, game.mission_id, sizeof(r->mission) - 1);
    r->mission[sizeof(r->mission) - 1] = 0;
    strncpy(r->plane, game.plane_id, sizeof(r->plane) - 1);
    r->plane[sizeof(r->plane) - 1] = 0;
    r->difficulty = save.settings.difficulty;
    r->autopull = save.settings.autopull;
    r->aim_aid = save.settings.aim_aid;
    r->defences = aa_enabled;
    r->air_x = sortie_air_x;
    r->air_alt = sortie_air_alt;
    strcpy(r->wave, sortie_wave);
    replay_record_begin();
}

static void record_end(void) {
    if (!replay_recording())
        return;
    replay_record_end();
    if (record_path) {
        if (!replay_save(&replay_last, record_path))
            fprintf(stderr, "stuka: cannot write %s\n", record_path);
        record_path = NULL;            /* the first sortie only */
    }
}

static void restore_settings(void) {
    save.settings.difficulty = kept_difficulty;
    save.settings.autopull = kept_autopull;
    save.settings.aim_aid = kept_aim;
    aa_enabled = kept_aa;
    fighters_enabled = kept_fighters;
}

static int start_playback(const Replay *r, int back, const char *banner) {
    kept_difficulty = save.settings.difficulty;
    kept_autopull = save.settings.autopull;
    kept_aim = save.settings.aim_aid;
    kept_aa = aa_enabled;
    kept_fighters = fighters_enabled;
    save.settings.difficulty = r->difficulty;
    save.settings.autopull = r->autopull;
    save.settings.aim_aid = r->aim_aid;
    aa_enabled = fighters_enabled = r->defences;
    if (in_mission())
        game_end();
    if (!begin_game(r->mission, r->plane)) {
        restore_settings();
        return 0;
    }
    apply_sortie_start(r->air_x, r->air_alt, r->wave);
    replay_play_begin(r);
    game.banner = banner;
    play_back = back;
    state = ST_PLAY;
    return 1;
}

static const Replay *playing_replay(void) {
    return play_back == ST_DEBRIEF ? &replay_last : &loaded;
}

/* the replay has ended, or was cut short: then finish it unseen when
   'finish', so that the debriefing again shows the sortie as it ended */
static void end_playback(int finish) {
    const Replay *r = playing_replay();
    if (finish) {
        InputState rin;
        int vw;
        audio_muted = 1;
        while (replay_play_tick(&rin, &vw)) {
            game.sim_view_w = vw;
            game_tick(&rin);
        }
        audio_muted = 0;
    }
    if (replay_play_done() == r->ticks) {
        u32 c = replay_checksum();
        verdict = c == r->crc ? "ok" : "diverged";
        if (c != r->crc)
            fprintf(stderr, "stuka: replay diverged: checksum %08lx, recorded %08lx\n", (unsigned long)c,
                    (unsigned long)r->crc);
    }
    replay_play_end();
    restore_settings();
    game.banner = NULL;
    audio_silence();
    if (play_back == ST_DEBRIEF) {
        state = ST_DEBRIEF;
    } else if (play_back == ST_TITLE) {
        game_end();
        menu_title_enter();
        state = ST_TITLE;
    }
}

/* the demo flights shown when the title screen is left alone */
static int start_demo(void) {
    int tries;
    for (tries = 0; tries < MAX_DEMOS; tries++) {
        char path[64];
        sprintf(path, DATA_DIR "demos/demo%d.rep", demo_next + 1);
        demo_next = (demo_next + 1) % MAX_DEMOS;
        if (replay_load(&loaded, path))
            return start_playback(&loaded, ST_TITLE, "DEMO");
        demo_next = 0;                 /* the demos are numbered from 1 up */
    }
    return 0;
}

/* one tick of a replay; returns 1 when it has ended */
static int playback_tick(const InputState *real) {
    InputState rin;
    int vw;
    /* any key ends a demo; a replay ends on confirm, escape or V */
    u32 stop = play_back == ST_TITLE ? ~0u : (ACT_CONFIRM | ACT_MENU | ACT_REPLAY);
    if (real->pressed & stop) {
        end_playback(play_back == ST_DEBRIEF);
        return 1;
    }
    if (!replay_play_tick(&rin, &vw)) {
        end_playback(0);
        return 1;
    }
    game.sim_view_w = vw;
    game_tick(&rin);
    return 0;
}

static void to_title(void) {
    if (in_mission())
        game_end();
    menu_title_enter();
    state = ST_TITLE;
}

/* back to the list the mission was chosen from */
static void to_list(void) {
    if (in_mission())
        game_end();
    if (from_campaign) {
        screen_campaign_enter();
        state = ST_CAMPAIGN;
    } else {
        menu_select_enter();
        state = ST_SELECT;
    }
}

static void to_brief(const char *id, const char *plane) {
    sortie_air_x = -1;                 /* chosen in the menus: on the runway */
    sortie_wave[0] = 0;
    if (start_mission(id, plane))
        state = ST_BRIEF;
    else
        to_list();
}

/* the outcome of a finished sortie goes into the save data once */
static void record_sortie(void) {
    if (recorded || game.result == RESULT_NONE)
        return;
    save_result(game.mission_id, game.result);
    recorded = 1;
    save_store();
}

static void after_debrief(void) {
    save_store();
    if (from_campaign && !was_complete && campaign_complete()) {
        game_end();
        screen_end_enter();
        state = ST_END;
    } else {
        to_list();
    }
}

static void retry(void) {
    char id[16];
    record_sortie();
    strncpy(id, game.mission_id, sizeof(id) - 1);
    id[sizeof(id) - 1] = 0;
    game_end();
    /* the briefing again; the aircraft dialog after it offers the
       mission's own aircraft first, whatever was flown last */
    to_brief(id, NULL);
}

/* the music that goes with the screen */
static void update_music(void) {
    int won = game.result == RESULT_WON || game.result == RESULT_PARTIAL;
    switch (state) {
    case ST_PLAY:
        audio_music(MUS_NONE);          /* the engine is the music */
        break;
    case ST_BRIEF:
    case ST_AIRCRAFT:
    case ST_CHAPTER:
        audio_music(MUS_BRIEF);
        break;
    case ST_DEBRIEF:
    case ST_NAME:
        /* the aircraft is lost with its pilot: the soldiers' lament */
        audio_music(player.state == PS_DEAD ? MUS_KIA : won ? MUS_WON : MUS_LOST);
        break;
    case ST_END:
        audio_music(MUS_WON);
        break;
    default:
        audio_music(MUS_MENU);
        break;
    }
}

/* one simulation tick of whatever screen is showing; returns 1 to quit */
static int state_tick(const InputState *in) {
    /* F1 help: everything behind it waits, a flight or replay included
       (no tick is simulated or recorded while it is open) */
    if (in->pressed & ACT_HELP) {
        help_open ^= 1;
        if (help_open && state == ST_PLAY)
            audio_silence();
        return 0;
    }
    if (help_open) {
        if (in->pressed & (ACT_MENU | ACT_CONFIRM))
            help_open = 0;
        return 0;
    }
    switch (state) {
    case ST_TITLE:
        title_idle = (in->pressed || in->held) ? 0 : title_idle + 1;
        if (title_idle > DEMO_IDLE) {
            title_idle = 0;
            if (start_demo())
                break;
        }
        switch (menu_title_tick(in)) {
        case MENU_CAMPAIGN:
            from_campaign = 1;
            to_list();
            break;
        case MENU_FREE:
            from_campaign = 0;
            to_list();
            break;
        case MENU_SCORES:
            screen_scores_enter(NULL);
            state = ST_SCORES;
            break;
        case MENU_OPTIONS:
            screen_options_enter();
            state = ST_OPTIONS;
            break;
        case MENU_QUIT:
            return 1;
        }
        break;
    case ST_CAMPAIGN:
        switch (screen_campaign_tick(in)) {
        case MENU_NEXT: {
            int i = screen_campaign_selected(), c = campaign.chapter_of[i];
            if (i == campaign.ch[c].first && !campaign_done(i)) {
                /* a new chapter opens with its introduction */
                chosen = i;
                screen_chapter_enter(c);
                state = ST_CHAPTER;
            } else {
                to_brief(campaign.ids[i], NULL);
            }
            break;
        }
        case MENU_BACK:
            to_title();
            break;
        }
        break;
    case ST_CHAPTER:
        switch (screen_chapter_tick(in)) {
        case MENU_NEXT:
            to_brief(campaign.ids[chosen], NULL);
            break;
        case MENU_BACK:
            to_list();
            break;
        }
        break;
    case ST_SELECT:
        switch (menu_select_tick(in)) {
        case MENU_NEXT:
            to_brief(menu_selected_mission(), NULL);
            break;
        case MENU_BACK:
            to_title();
            break;
        }
        break;
    case ST_BRIEF:
        switch (menu_brief_tick(in)) {
        case MENU_NEXT:
            menu_aircraft_enter();
            state = ST_AIRCRAFT;
            break;
        case MENU_BACK:
            to_list();
            break;
        }
        break;
    case ST_AIRCRAFT:
        switch (menu_aircraft_tick(in)) {
        case MENU_NEXT: {
            const char *plane = menu_plane_choice();
            if (strcmp(plane, game.plane_id)) {
                /* another aircraft: the mission starts again with it */
                char id[16];
                strncpy(id, game.mission_id, sizeof(id) - 1);
                id[sizeof(id) - 1] = 0;
                game_end();
                if (!start_mission(id, plane)) {
                    to_list();
                    break;
                }
            }
            state = ST_PLAY;
            record_begin();
            break;
        }
        case MENU_BACK:
            state = ST_BRIEF;
            break;
        }
        break;
    case ST_PLAY:
        if (replay_playing()) {
            int back = play_back;
            if (playback_tick(in) && back < 0)
                return 1;                       /* --replay: done */
            break;
        }
        game.sim_view_w = VIEW_W / gfx_zoom();   /* the zoom is only the picture */
        replay_record_tick(in->held, in->pressed, game.sim_view_w);
        game_tick(in);
        if (game.result != RESULT_NONE && game.result_timer > 30 && (in->pressed & (ACT_CONFIRM | ACT_MENU))) {
            record_end();
            record_sortie();
            state = ST_DEBRIEF;
        } else if ((in->pressed & ACT_MENU) && !game.menu_used) {
            record_end();
            to_list();
        } else if ((in->pressed & ACT_RESTART) && (player.state == PS_DEAD || game.result != RESULT_NONE)) {
            record_end();
            retry();
        }
        break;
    case ST_DEBRIEF:
        if ((in->pressed & ACT_REPLAY) && replay_last.ticks && !replay_last.truncated &&
            start_playback(&replay_last, ST_DEBRIEF, "REPLAY"))
            break;
        switch (menu_debrief_tick(in)) {
        case MENU_NEXT: {
            int score = player.score + game.bonus;
            int rank = save_score_rank(game.mission_id, score);
            if (rank >= 0) {
                screen_name_enter(game.mission_id, score, rank);
                state = ST_NAME;
            } else {
                after_debrief();
            }
            break;
        }
        case MENU_RETRY:
            retry();
            break;
        }
        break;
    case ST_NAME:
        if (screen_name_tick(in) == MENU_NEXT)
            after_debrief();
        break;
    case ST_END:
        if (screen_end_tick(in) == MENU_NEXT)
            to_title();
        break;
    case ST_SCORES:
        if (screen_scores_tick(in) == MENU_BACK)
            to_title();
        break;
    case ST_OPTIONS:
        switch (screen_options_tick(in)) {
        case MENU_CONTROLS:
            screen_controls_enter();
            state = ST_CONTROLS;
            break;
        case MENU_BACK:
            save_store();
            to_title();
            break;
        }
        break;
    case ST_CONTROLS:
        if (screen_controls_tick(in) == MENU_BACK) {
            save_store();
            screen_options_enter();
            state = ST_OPTIONS;
        }
        break;
    }
    return 0;
}

/* In flight at full resolution the frame has the window's size; menus
   are always drawn at 320x200. */
static void display_layout(void) {
    int w, h, old_w = VIEW_W, old_h = VIEW_H, old_zoom = gfx_zoom();
    int full = state == ST_PLAY && !help_open && save.settings.display == DISPLAY_FULL;
    /* the retro view zooms out high in the sky (only in flight) */
    int zoom = state == ST_PLAY && !help_open && !full ? game_view_zoom() : 1;
    plat_window_size(&w, &h);
    if (gfx_layout(full, w, h, save.settings.ui_scale, zoom) && state == ST_PLAY) {
        if (gfx_zoom() != old_zoom)
            game_view_resized(old_w, old_h);
        else
            game_snap_camera();
    }
}

static void state_draw(void) {
    display_layout();
    if (help_open) {
        screen_help_draw();
        palette_update(menu_tick_count(), 0, 0, 0);
        return;
    }
    switch (state) {
    case ST_TITLE:
        menu_title_draw();
        break;
    case ST_SELECT:
        menu_select_draw();
        break;
    case ST_CAMPAIGN:
        screen_campaign_draw();
        break;
    case ST_CHAPTER:
        screen_chapter_draw();
        break;
    case ST_BRIEF:
        menu_brief_draw();
        break;
    case ST_AIRCRAFT:
        menu_aircraft_draw();
        break;
    case ST_PLAY:
        game_draw();
        break;
    case ST_DEBRIEF:
        menu_debrief_draw();
        break;
    case ST_NAME:
        screen_name_draw();
        break;
    case ST_END:
        screen_end_draw();
        break;
    case ST_SCORES:
        screen_scores_draw();
        break;
    case ST_OPTIONS:
        screen_options_draw();
        break;
    case ST_CONTROLS:
        screen_controls_draw();
        break;
    }
    palette_update(state == ST_PLAY ? game.tick : menu_tick_count(),
                   state == ST_PLAY ? player.fl.blackout : 0, state == ST_PLAY ? fx_flash_level : 0,
                   state == ST_PLAY ? fx_hurt : 0);
}

/* ---------------------------------------------------------------- main */

int main(int argc, char **argv) {
    int scale = 3, i, max_ticks = -1, tick = 0, trace = 0, air_x = -1, air_alt = 0;
    const char *wave = NULL;
    const char *start_plane = NULL, *start_mission_id = NULL;
    int brief = 0, title = 0;
    const char *save_file = NULL;
    int no_save = 0, cli_full = 0, cli_ui = -1, cli_all = 0;
    const char *replay_file = NULL;
    InputState in;
    u32 last, acc = 0, prev_script = 0;
    int quit = 0, ticked = 1, last_w = 0, last_h = 0;

    plat_find_data();
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--version")) {
            printf("stuka %s\n", STUKA_VERSION);
            return 0;
        } else if (!strcmp(argv[i], "--scale") && i + 1 < argc)
            scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--plane") && i + 1 < argc)
            start_plane = argv[++i];
        else if (!strcmp(argv[i], "--mission") && i + 1 < argc)
            start_mission_id = argv[++i];
        else if (!strcmp(argv[i], "--brief"))
            brief = 1;
        else if (!strcmp(argv[i], "--title"))
            title = 1;
        else if (!strcmp(argv[i], "--save") && i + 1 < argc)
            save_file = argv[++i];
        else if (!strcmp(argv[i], "--no-save"))
            no_save = 1;
        else if (!strcmp(argv[i], "--window") && i + 1 < argc) {
            int w = 0, h = 0;
            if (sscanf(argv[++i], "%dx%d", &w, &h) == 2 && w >= SCREEN_W && h >= SCREEN_H)
                plat_set_window_size(w, h);
        } else if (!strcmp(argv[i], "--fullres"))
            cli_full = 1;
        else if (!strcmp(argv[i], "--all-missions"))
            cli_all = 1;
        else if (!strcmp(argv[i], "--record") && i + 1 < argc)
            record_path = argv[++i];
        else if (!strcmp(argv[i], "--replay") && i + 1 < argc)
            replay_file = argv[++i];
        else if (!strcmp(argv[i], "--ui-scale") && i + 1 < argc)
            cli_ui = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--no-defences")) {
            aa_enabled = 0;
            fighters_enabled = 0;
        } else if (!strcmp(argv[i], "--wave") && i + 1 < argc) {
            wave = argv[++i];
        } else if (!strcmp(argv[i], "--air") && i + 2 < argc) {
            air_x = atoi(argv[++i]);
            air_alt = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--trace") && i + 1 < argc)
            trace = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--ticks") && i + 1 < argc)
            max_ticks = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--script") && i + 1 < argc) {
            if (!load_script(argv[++i])) {
                fprintf(stderr, "stuka: cannot read script %s\n", argv[i]);
                return 1;
            }
            if (!start_mission_id && !title)
                start_mission_id = "range";
        } else if (!strcmp(argv[i], "--shot") && i + 1 < argc && shot_count < MAX_SHOTS) {
            char *colon = strchr(argv[++i], ':');
            if (colon) {
                shots[shot_count].tick = atoi(argv[i]);
                strncpy(shots[shot_count].path, colon + 1, sizeof(shots[0].path) - 1);
                shot_count++;
            }
        }
    }

    /* An interactive game keeps stuka.sav; scripted and timed runs (tests)
       only touch a save file named with --save. */
    if (!save_file && !no_save && !script_len && max_ticks < 0 && !replay_file)
        save_file = "stuka.sav";
    save_set_path(no_save ? NULL : save_file);
    if (save_file && !no_save)
        plat_file_restore(save_file);
    save_load();
    if (cli_full)
        save.settings.display = DISPLAY_FULL;
    if (cli_all)
        save.settings.all_missions = 1;
    if (cli_ui >= 0)
        save.settings.ui_scale = CLAMP(cli_ui, 0, MAX_UI_SCALE);

    if (!plat_init("Stuka", scale)) {
        fprintf(stderr, "stuka: cannot open a window\n");
        return 1;
    }
    if (!game_load_assets()) {
        fprintf(stderr, "stuka: cannot load data (run from the project directory)\n");
        plat_shutdown();
        return 1;
    }
    campaign_load();
    save_apply_settings();

    menu_init();
    if (start_plane && !start_mission_id)
        start_mission_id = "range";
    if (replay_file) {
        if (!replay_load(&loaded, replay_file) || !start_playback(&loaded, -1, "REPLAY")) {
            fprintf(stderr, "stuka: cannot play %s\n", replay_file);
            return 1;
        }
    } else if (start_mission_id) {
        if (!start_mission(start_mission_id, start_plane))
            return 1;
        sortie_air_x = air_x;
        sortie_air_alt = air_alt;
        if (wave) {
            strncpy(sortie_wave, wave, sizeof(sortie_wave) - 1);
            sortie_wave[sizeof(sortie_wave) - 1] = 0;
        }
        apply_sortie_start(sortie_air_x, sortie_air_alt, sortie_wave);
        state = brief ? ST_BRIEF : ST_PLAY;
        if (state == ST_PLAY)
            record_begin();
    } else {
        menu_title_enter();
        state = ST_TITLE;
    }

    memset(&in, 0, sizeof(in));
    last = plat_time_ms();
    while (!quit && !plat_should_quit()) {
        u32 now = plat_time_ms();
        acc += now - last;
        last = now;
        if (acc > 250)
            acc = 250;

        plat_poll_input(&in);
        display_layout();

        /* fixed 30 Hz simulation: 33 or 34 ms per tick */
        while (acc * TICK_HZ >= TICK_MS_NUM) {
            acc -= TICK_MS_NUM / TICK_HZ;
            if (script_len) {
                u32 h = script_held(tick);
                in.held = h;
                in.pressed = h & ~prev_script;
                prev_script = h;
            }
            if (in.pressed & ACT_DISPLAY) {
                save.settings.display ^= 1;
                if (state == ST_PLAY)
                    game_message(save.settings.display == DISPLAY_FULL ? "FULL RESOLUTION" : "RETRO 320X200", 45);
                display_layout();
            }
            if (state_tick(&in))
                quit = 1;
            update_music();
            ticked = 1;
            in.pressed = 0;
            tick++;
            if (trace > 0 && state == ST_PLAY && tick % trace == 0) {
                const Flight *f = &player.fl;
                char g[12];
                flight_g_text(g, f->g_load);
                printf("t=%4d x=%5d alt=%4d spd=%4d kmh=%3d ang=%3d dive=%3d g=%s bo=%3d thr=%3d gnd=%d st=%d br=%d ap=%d hp=%d/%d sc=%d fi=%d\n",
                       tick, FX_INT(f->x), flight_altitude(f), f->speed, f->speed / KMH_DIV,
                       f->angle >> 8, flight_dive_angle(f), g,
                       f->blackout, f->throttle, f->on_ground, f->stalled, f->brakes,
                       player.autopull_active, player.hp_airframe, player.hp_engine, player.score, fighters_alive());
            }
            for (i = 0; i < shot_count; i++)
                if (shots[i].tick == tick) {
                    state_draw();
                    plat_save_png(g_fb, g_fb_w, g_fb_h, (const u8 (*)[3])current_pal, shots[i].path);
                }
            if (max_ticks >= 0 && tick >= max_ticks)
                quit = 1;
            if (acc > 250)
                break;
        }

        /* the simulation runs at 30 Hz, the window at 60: a frame without
           a tick would be drawn the same, so only the texture is shown again */
        {
            int ww, wh;
            plat_window_size(&ww, &wh);
            if (ww != last_w || wh != last_h || (in.pressed & ACT_SCREENSHOT))
                ticked = 1;
            last_w = ww;
            last_h = wh;
        }
        if (!ticked) {
            /* the last frame again, at its own size: g_fb may be the
               bigger world target of the zoomed-out view by now */
            plat_present(NULL, gfx_frame_w(), gfx_frame_h());
            plat_audio_update();
            continue;
        }
        ticked = 0;
        state_draw();
        if (in.pressed & ACT_SCREENSHOT) {
            plat_save_png(g_fb, g_fb_w, g_fb_h, (const u8 (*)[3])current_pal, "stuka_screenshot.png");
            in.pressed &= ~ACT_SCREENSHOT;
        }
        plat_set_palette((const u8 (*)[3])current_pal);
        plat_present(g_fb, g_fb_w, g_fb_h);
        plat_audio_update();
    }

    if (replay_playing()) {
        if (replay_play_done() == playing_replay()->ticks)
            end_playback(0);
        else
            restore_settings();
    }
    record_end();
    if (in_mission())
        game_end();
    save.settings.fullscreen = plat_is_fullscreen();
    save_store();
    menu_free();
    game_free_assets();
    plat_shutdown();
    if (script_len || max_ticks >= 0 || replay_file) {
        printf("ticks=%d state=%d x=%d y=%d speed=%d score=%d alive=%d air=%d eng=%d hits=%d result=%d bonus=%d fighters=%d shot_down=%d escorts=%d escort_kills=%d mission=%s frame=%dx%d help=%d music=%d zoom=%d plane=%s dialog=%d replay=%s\n", tick,
               state, FX_INT(player.fl.x), FX_INT(player.fl.y), player.fl.speed,
               player.score, player.state != PS_DEAD, player.hp_airframe, player.hp_engine,
               player.hits_taken, game.result, game.bonus, fighters_alive(), game.fighters_killed,
               escorts_alive(), game.escort_kills, game.mission_id ? game.mission_id : "-", g_fb_w, g_fb_h, help_open, audio_music_track(), gfx_zoom(),
               game.plane_id ? game.plane_id : "-", game.plane_dialog, verdict);
    }
    return 0;
}
