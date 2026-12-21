/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

#include <stdio.h>
#include <string.h>
#include "player.h"
#include "fixmath.h"
#include "weapons.h"
#include "effects.h"
#include "world.h"
#include "game.h"
#include "audio.h"
#include "palette.h"
#include "gfx.h"
#include "config.h"
#include "rng.h"
#include "gunner.h"
#include "save.h"
#include "keys.h"

#define BRAKE_HINT_SPEED 600      /* about 100 km/h */

Player player;

#define AUTOPULL_MIN_DIVE 45
#define DEFAULT_PULLOUT_ALT 95       /* px = 570 m */
#define CRUTCH_TICKS 6               /* trapeze swing, 1 px per tick */

/* ---------------------------------------------------------------- sprites */

int player_load_sprites(const PlaneDef *def) {
    Sprite *s = sprite_get(def->sprite);
    int ud, br, ld;
    if (!s)
        return 0;
    player_free_sprites();
    for (ud = 0; ud < 2; ud++) {
        for (br = 0; br < 2; br++) {
            for (ld = 0; ld < 4; ld++) {
                u8 hide = 0;
                Image8 *v;
                if (!br)
                    hide |= TAG_BRAKE;
                if (!(ld & 2))
                    hide |= TAG_BOMB;
                if (!(ld & 1))
                    hide |= TAG_WINGBOMB;
                v = sprite_variant(s, hide);
                rot_build(&player.rot[ud][br][ld], v, s->px, s->py, ud, 256);
                image8_free(v);
            }
        }
    }
    {
        Image8 *v = sprite_variant(s, TAG_BRAKE | TAG_BOMB | TAG_WINGBOMB);
        rot_build(&player.roll, v, s->px, s->py, 0, 90);
        image8_free(v);
    }
    player.have_sprites = 1;
    return 1;
}

void player_free_sprites(void) {
    int ud, br, ld;
    if (!player.have_sprites)
        return;
    for (ud = 0; ud < 2; ud++)
        for (br = 0; br < 2; br++)
            for (ld = 0; ld < 4; ld++)
                rot_free(&player.rot[ud][br][ld]);
    rot_free(&player.roll);
    player.have_sprites = 0;
}

/* ---------------------------------------------------------------- setup */

static void update_mass(void) {
    Flight *f = &player.fl;
    s32 m = 0;
    if (player.centre_bomb >= 0)
        m += bomb_types[player.centre_bomb].mass;
    if (player.wing_bombs > 0)
        m += bomb_types[player.wing_bomb].mass * player.wing_bombs;
    m += player.gun_type == GUN_BK37 ? 30 : player.gun_ammo / 100;   /* BK 3.7 pods are heavy */
    if (player.gun2_type >= 0)
        m += player.gun2_ammo / 100;
    f->extra_mass = m;
}

void player_rearm(void) {
    const PlaneDef *d = player.fl.def;
    player.hp_airframe = d->hp_airframe;
    player.hp_engine = d->hp_engine;
    player.gun_type = MAX(0, gun_type_find(d->gun_type));
    player.gun_ammo = d->gun_count * d->gun_ammo;
    player.gun2_type = d->gun2_type[0] ? gun_type_find(d->gun2_type) : -1;
    player.gun2_ammo = player.gun2_type >= 0 ? d->gun2_count * d->gun2_ammo : 0;
    player.centre_bomb = d->centre_bomb[0] ? bomb_type_find(d->centre_bomb) : -1;
    player.wing_bomb = d->wing_bomb[0] ? bomb_type_find(d->wing_bomb) : -1;
    player.wing_bombs = player.wing_bomb >= 0 ? d->wing_count : 0;
    player.fl.fuel = d->fuel;
    player.fl.power_q8 = 256;
    player.fl.turn_q8 = 256;
    player.fuel_leak = 0;
    player.fire = 0;
    player.fire_out = 0;
    player.controls_hit = 0;
    player.hp_gunner = 100;
    gunner_reset();
    update_mass();
}

static void reset_common(void) {
    player.state = PS_FLYING;
    player.dead_timer = 0;
    player.autopull = 1;
    player.autopull_active = 0;
    player.pullout_alt = DEFAULT_PULLOUT_ALT;
    player.siren = 0;
    player.warn = 0;
    player.rearm_timer = 0;
    player.release_timer = 0;
    player.crutch_bomb = -1;
    player.score = 0;
    player.hits_taken = 0;
    player.bombs_dropped = 0;
    player.last_release_dive = 0;
    player.last_release_alt = 0;
    player_rearm();
}

void player_spawn_ground(const PlaneDef *def, int x, int facing_left) {
    flight_init_ground(&player.fl, def, x, facing_left);
    reset_common();
}

void player_spawn_air(const PlaneDef *def, int x, int y, s32 angle, s32 speed) {
    flight_init_air(&player.fl, def, x, y, angle, speed);
    reset_common();
}

/* ---------------------------------------------------------------- damage */

void player_destroy(int water) {
    Flight *f = &player.fl;
    if (player.state == PS_DEAD)
        return;
    player.state = PS_DEAD;
    player.dead_timer = 0;
    player.autopull_active = 0;
    player.siren = 0;
    if (water) {
        fx_splash(f->x, f->y, 16);
        audio_play(SND_SPLASH, FX_INT(f->x), FX_INT(f->y));
    } else {
        fx_explosion(f->x, f->y, 18);
        fx_debris(f->x, f->y, 30, 700, PAL_LW + 1);
        fx_debris(f->x, f->y, 10, 500, PAL_LW + 2);
        if (FX_INT(f->y) >= world_surface_y(FX_INT(f->x)) - 12)
            fx_fire(f->x, TO_FX(world_surface_y(FX_INT(f->x))), 10, 400);
        audio_play(SND_CRASH, FX_INT(f->x), FX_INT(f->y));
    }
}

void player_damage(int amount, int engine_part) {
    Flight *f = &player.fl;
    const PlaneDef *d = f->def;
    if (player.state == PS_DEAD || amount <= 0)
        return;
    if (engine_part) {
        player.hp_engine = MAX(0, player.hp_engine - amount);
        f->power_q8 = player.hp_engine > 0 ? 96 + 160 * player.hp_engine / d->hp_engine : 0;
    } else {
        player.hp_airframe -= amount;
        f->turn_q8 = player.controls_hit ? 192 : 256;
        if (player.hp_airframe < d->hp_airframe * 2 / 5)
            f->turn_q8 = f->turn_q8 * 3 / 4;
        if (player.hp_airframe <= 0) {
            player.hp_airframe = 0;
            game_message("AIRFRAME FAILURE", 90);
            player_destroy(0);
        }
    }
}

void player_hit(int amount) {
    int r = rng_range(100);
    if (player.state == PS_DEAD || amount <= 0)
        return;
    if (save.settings.difficulty == DIFF_EASY)
        amount = MAX(1, amount * 2 / 3);
    player.hits_taken++;
    fx_hurt = MIN(160, fx_hurt + 40 + amount * 6);      /* cosmetic only */
    fx_shake = MAX(fx_shake, MIN(4, 1 + amount / 6));
    if (r < 50) {
        player_damage(amount, 0);
    } else if (r < 65) {
        player_damage(amount, 1);
        if (player.hp_engine == 0)
            game_message("ENGINE DEAD - GLIDE HOME", 90);
    } else if (r < 82) {
        /* fuel tank: a leak, and sometimes a fire */
        if (!player.fuel_leak)
            game_message("FUEL TANK HIT", 60);
        player.fuel_leak = MIN(12, player.fuel_leak + 1 + amount / 4);
        if (!player.fire && rng_range(100) < 10 + amount) {
            player.fire = 1;
            player.fire_out = 0;
            game_message("ON FIRE! DIVE TO PUT IT OUT", 90);
        }
        player_damage(amount / 2, 0);
    } else if (r < 92) {
        if (!player.controls_hit) {
            player.controls_hit = 1;
            game_message("CONTROLS DAMAGED", 60);
        }
        player_damage(amount / 2, 0);     /* also recomputes the turn rate */
    } else {
        if (player.hp_gunner > 0) {
            player.hp_gunner = MAX(0, player.hp_gunner - amount * 3);
            game_message(player.hp_gunner > 0 ? "GUNNER WOUNDED" : "GUNNER KILLED", 60);
        } else {
            player_damage(amount, 0);
        }
    }
}

/* fire and leaks, every tick */
static void damage_tick(void) {
    Flight *f = &player.fl;
    const PlaneDef *d = f->def;
    if (player.fuel_leak && f->fuel > 0) {
        f->fuel = MAX(0, f->fuel - player.fuel_leak);
        if ((game.tick & 3) == 0) {
            s32 x, y;
            flight_local_to_world(f, -2, 3, &x, &y);
            fx_debris(x, y, 1, 40, PAL_CLOUD + 3);
        }
    }
    if (!player.fire)
        return;
    /* the fire eats the airframe and the engine; a fast dive blows it out */
    if ((game.tick % 6) == 0)
        player_damage(1, 0);
    if ((game.tick % 24) == 0)
        player_damage(1, 1);
    if (player.state == PS_DEAD)
        return;
    if (f->speed > d->vne * 4 / 5) {
        if (++player.fire_out >= 45) {
            player.fire = 0;
            game_message("FIRE OUT", 60);
            return;
        }
    } else if (player.fire_out > 0) {
        player.fire_out--;
    }
    {
        s32 x, y;
        flight_local_to_world(f, 2 + fx_rand(8), 2, &x, &y);
        if (game.tick & 1)
            fx_smoke(x, y, 2, 1);
        else
            fx_flash(x, y);
    }
}

/* ---------------------------------------------------------------- weapons */

#define BK_SPEED 18      /* px per tick */
#define BK_PEN   6
#define BK_LIFE  16      /* about 300 px, 1.8 km: the shells burn out */

void player_cannon_shot(s32 *x, s32 *y, s32 *vx, s32 *vy) {
    const Flight *f = &player.fl;
    s32 c = fx_cos(f->angle), s = fx_sin(f->angle);
    flight_local_to_world(f, 12, player.gun_side ? 5 : 6, x, y);
    *vx = f->vx + ((c * BK_SPEED) >> 6);
    *vy = f->vy - ((s * BK_SPEED) >> 6);
}

int player_cannon_life(void) {
    return BK_LIFE;
}

/* The guns. MG 17, MG 151 and BK 3.7 keep the numbers they had before
   the fighters came, so old replays still play the same. */
const GunType player_gun_types[N_GUN_TYPES] = {
    /* two MG 17 in the nose, alternating; one tracer for five rounds */
    { "MG17",  "MG",   "MG",  9, 1, 2, 5, 14, 20, 19, 0, 2, 2 },
    /* BK 3.7: fired by its own code below */
    { "BK37",  "3.7",  "37",  140, BK_PEN, 14, 1, 0, BK_LIFE, 12, 5, 6, 1 },
    /* MG 151/20: slower and harder hitting than the MG 17. Its shells
       pierce 4 close in, falling to 3 (like the BK 3.7's): a T-34's
       engine deck at any range, its rear and a KV-1's deck only from
       close in, never a front plate. Pilots such as Rudel killed tanks
       with them by diving on the engine deck. */
    { "MG151", "20MM", "20M", 22, 4, 4, 2, 14, 20, 14, 1, 3, 1 },
    /* MG 131: 13 mm over the engine, between the MG 17 and the cannon */
    { "MG131", "13MM", "13M", 13, 2, 3, 2, 15, 22, 18, 0, 2, 2 },
    /* MG FF: the early 20 mm with its 60-round drum, low muzzle speed */
    { "MGFF",  "20MM", "FF",  18, 2, 5, 1, 11, 16, 14, 1, 3, 1 },
    /* MK 108: 30 mm mine shells, devastating, short-ranged, slow */
    { "MK108", "30MM", "30M", 55, 3, 6, 1, 10, 13, 16, 2, 3, 1 }
};

int gun_type_find(const char *name) {
    int i;
    for (i = 0; i < N_GUN_TYPES; i++)
        if (!strcmp(name, player_gun_types[i].name))
            return i;
    return -1;
}

/* one round from a group of guns; returns the cooldown */
static int fire_group(int type, int *ammo, int *side) {
    const GunType *g = &player_gun_types[type];
    Flight *f = &player.fl;
    s32 mx, my, c = fx_cos(f->angle), s = fx_sin(f->angle);

    if (*ammo <= 0)
        return 0;
    if (type == GUN_BK37) {
        /* BK 3.7: heavy single shots with recoil */
        s32 vx, vy;
        player_cannon_shot(&mx, &my, &vx, &vy);
        *side ^= 1;
        fire_bullet(mx, my, vx, vy, OWNER_PLAYER, g->damage, g->pen, g->life);
        fx_flash(mx, my);
        fx_smoke(mx, my, 2, 0);
        *ammo -= 1;
        f->speed -= 110;
        f->angle = ang_norm(f->angle + (f->upside_down ? ANG(1) : -ANG(1)));
        fx_shake = MAX(fx_shake, 2);             /* the recoil of a 3.7 cm gun */
        audio_play(SND_CANNON, FX_INT(f->x), FX_INT(f->y));
        update_mass();
        return g->cooldown;
    }
    flight_local_to_world(f, g->mx, *side ? g->my0 : g->my1, &mx, &my);
    *side ^= 1;
    fire_bullet(mx, my, f->vx + ((c * g->speed) >> 6), f->vy - ((s * g->speed) >> 6), OWNER_PLAYER,
                g->damage, g->pen, g->life);
    fx_flash(mx, my);
    *ammo -= g->use;
    if (type == GUN_MK108) {
        fx_shake = MAX(fx_shake, 1);
        audio_play(SND_CANNON, FX_INT(f->x), FX_INT(f->y));
    } else if (g->sound_every == 1 || *side) {
        audio_play(SND_MG, FX_INT(f->x), FX_INT(f->y));
    }
    return g->cooldown;
}

static void fire_guns(void) {
    int cd = fire_group(player.gun_type, &player.gun_ammo, &player.gun_side);
    if (cd)
        player.gun_cooldown = cd;
}

static void fire_guns2(void) {
    int cd = fire_group(player.gun2_type, &player.gun2_ammo, &player.gun2_side);
    if (cd)
        player.gun2_cooldown = cd;
}

/* Is the bomb crutch able to swing the bomb clear of the propeller?
   It fails when the aircraft is past vertical (belly facing up). */
static int crutch_clear(const Flight *f) {
    s32 down = fx_cos(f->angle);       /* belly direction, screen y component */
    if (f->upside_down)
        down = -down;
    return down > -1400;               /* about 5 degrees past vertical */
}

static void release_bombs(void) {
    Flight *f = &player.fl;
    s32 bx, by, push_x, push_y;
    int dive = flight_dive_angle(f);
    s32 sa = fx_sin(f->angle), ca = fx_cos(f->angle);

    /* belly direction in screen coordinates */
    push_x = (sa * 40) >> 14;
    push_y = (ca * 40) >> 14;
    if (f->upside_down) {
        push_x = -push_x;
        push_y = -push_y;
    }

    if (player.centre_bomb >= 0 && f->def->rack) {
        /* a fighter's ETC rack: the bomb just drops clear */
        flight_local_to_world(f, 1, 6, &bx, &by);
        drop_bomb(bx, by, f->vx + push_x / 2, f->vy + push_y / 2, player.centre_bomb, OWNER_PLAYER, dive);
        player.centre_bomb = -1;
        player.bombs_dropped++;
        player.last_release_dive = dive;
        player.last_release_alt = flight_altitude(f);
        player.release_timer = 1;
        audio_play(SND_RELEASE, FX_INT(f->x), FX_INT(f->y));
    } else if (player.centre_bomb >= 0) {
        flight_local_to_world(f, 1, 7, &bx, &by);
        if (!crutch_clear(f)) {
            /* the bomb swings into the propeller arc */
            game_message("BOMB HIT PROPELLER!", 90);
            fx_explosion(bx, by, 8);
            player_damage(45, 1);
            player_damage(20, 0);
            player.centre_bomb = -1;
            update_mass();
            return;
        }
        {
            int b = drop_bomb(bx, by, f->vx + push_x, f->vy + push_y, player.centre_bomb, OWNER_PLAYER, dive);
            /* the crutch swings the bomb clear of the propeller arc */
            {
                s32 sw = f->upside_down ? -TO_FX(1) : TO_FX(1);   /* 1 px per tick */
                bomb_crutch(b, (sa * sw) >> 14, (ca * sw) >> 14, CRUTCH_TICKS);
            }
            player.crutch_bomb = b;
            /* watch the bomb fall while the automatic pull-out flies the aircraft */
            if (b >= 0 && player.autopull && f->brakes && dive >= AUTOPULL_MIN_DIVE &&
                flight_altitude(f) > 110)
                game_follow_bomb(b);
        }
        player.centre_bomb = -1;
        player.bombs_dropped++;
        player.last_release_dive = dive;
        player.last_release_alt = flight_altitude(f);
        player.release_timer = 1;
        audio_play(SND_RELEASE, FX_INT(f->x), FX_INT(f->y));
        /* the automatic pull-out engages on release in a dive */
        if (player.autopull && f->brakes && dive >= AUTOPULL_MIN_DIVE)
            player.autopull_active = 1;
    } else if (player.wing_bombs > 0) {
        int n = MIN(2, player.wing_bombs), i;
        for (i = 0; i < n; i++) {
            flight_local_to_world(f, 2 + i * 5, 5, &bx, &by);
            drop_bomb(bx, by, f->vx + push_x / 2, f->vy + push_y / 2, player.wing_bomb, OWNER_PLAYER, dive);
        }
        player.wing_bombs -= n;
        player.bombs_dropped += n;
        player.last_release_dive = dive;
        player.last_release_alt = flight_altitude(f);
        audio_play(SND_RELEASE, FX_INT(f->x), FX_INT(f->y));
    } else {
        return;
    }
    update_mass();
}

/* ---------------------------------------------------------------- tick */

static int player_needs_service(void) {
    const PlaneDef *d = player.fl.def;
    return player.fl.fuel < d->fuel - 200 || player.gun_ammo < d->gun_count * d->gun_ammo ||
           (player.gun2_type >= 0 && player.gun2_ammo < d->gun2_count * d->gun2_ammo) ||
           (d->centre_bomb[0] && player.centre_bomb < 0) || player.wing_bombs < (d->wing_bomb[0] ? d->wing_count : 0) ||
           player.hp_airframe < d->hp_airframe || player.hp_engine < d->hp_engine ||
           player.fuel_leak || player.fire || player.controls_hit || player.hp_gunner < 100 ||
           gunner.ammo < d->rear_ammo;
}

void player_tick(const InputState *in) {
    Flight *f = &player.fl;
    const PlaneDef *d = f->def;
    int pitch = 0, wheel_brake = 0, events, dive, alt;

    if (player.state == PS_DEAD) {
        player.dead_timer++;
        return;
    }

    /* ---- engine and switches */
    if (in->held & ACT_THR_UP)
        f->throttle = MIN(256, f->throttle + 8);
    if (in->held & ACT_THR_DOWN)
        f->throttle = MAX(0, f->throttle - 8);
    if ((in->pressed & ACT_BRAKES) && !f->on_ground) {
        if (d->cd_brake) {
            f->brakes ^= 1;
            audio_play(SND_BRAKES, FX_INT(f->x), FX_INT(f->y));
        } else if (flight_altitude(f) > 40) {
            /* fighters: no dive brakes, and so no automatic pull-out
               (not said on the approach, where B is ready for the wheels) */
            game_message("NO DIVE BRAKES ON THIS AIRCRAFT", 45);
        }
    }
    if (in->pressed & ACT_AUTOPULL) {
        player.autopull ^= 1;
        game_message(player.autopull ? "AUTO PULL-OUT ON" : "AUTO PULL-OUT OFF", 45);
    }
    if (in->pressed & ACT_FLIP)
        flight_flip(f);

    if (in->held & ACT_PULL)
        pitch = 1;
    if (in->held & ACT_PUSH) {
        pitch = -1;
        wheel_brake = 1;               /* on the ground (older habit, kept) */
    }
    /* on the ground the dive-brake key works the wheel brakes: no risk of
       pushing the nose into the runway on the last bounce */
    if ((in->held & ACT_BRAKES) && f->on_ground)
        wheel_brake = 1;
    if (f->blackout >= 224)
        pitch = 0;                    /* the pilot has blacked out */

    /* ---- automatic pull-out (Abfangvorrichtung) */
    dive = flight_dive_angle(f);
    alt = flight_altitude(f);
    if (player.autopull && !player.autopull_active && !f->on_ground && f->brakes &&
        dive >= AUTOPULL_MIN_DIVE && alt < player.pullout_alt)
        player.autopull_active = 1;
    if (player.autopull_active) {
        if ((in->held & ACT_PUSH) && f->blackout < 224) {
            player.autopull_active = 0;          /* pilot overrides */
        } else {
            pitch = 1;
            if (dive <= -8) {
                player.autopull_active = 0;
                f->brakes = 0;
                f->throttle = 256;
            }
        }
    }

    events = flight_step(f, pitch, wheel_brake);

    if (events & FL_CRASH) {
        game_message((events & FL_WATER) ? "DITCHED IN THE RIVER" : "CRASHED", 120);
        player_destroy(events & FL_WATER);
        return;
    }
    if (events & FL_LANDED) {
        /* the dive-brake key doubles as the wheel brakes: say so */
        char msg[48];
        sprintf(msg, "LANDED - HOLD %s TO BRAKE", player_brake_key());
        game_message(msg, 75);
        audio_play(SND_HIT, FX_INT(f->x), FX_INT(f->y));
        player.autopull_active = 0;
    }
    if (events & FL_TOOKOFF)
        game_message("AIRBORNE", 30);

    /* ---- overspeed: the airframe starts to come apart */
    if (f->speed > d->vne) {
        int over = f->speed - d->vne;
        if (game.tick & 1)
            player_damage(1 + over / 200, 0);
        fx_shake = MAX(fx_shake, 2);
        if (player.state == PS_DEAD)
            return;
    }

    damage_tick();
    if (player.state == PS_DEAD)
        return;

    /* ---- weapons */
    if (player.release_timer > 0 && ++player.release_timer > 75)
        player.release_timer = 0;
    if (player.gun_cooldown > 0)
        player.gun_cooldown--;
    if (player.gun2_cooldown > 0)
        player.gun2_cooldown--;
    if (!f->on_ground && (in->held & ACT_FIRE) && player.gun_cooldown == 0)
        fire_guns();
    if (!f->on_ground && (in->held & ACT_FIRE) && player.gun2_type >= 0 && player.gun2_cooldown == 0)
        fire_guns2();
    if (!f->on_ground && (in->pressed & ACT_BOMB))
        release_bombs();

    /* ---- siren: wails as speed rises in a dive */
    {
        int target = 0;
        if (d->siren && !f->on_ground && dive > 25 && f->speed > 2200)
            target = MIN(256, (f->speed - 2200) / 6);
        player.siren += (target - player.siren) / 6;
    }

    /* ---- engine smoke when damaged */
    if (player.hp_engine < d->hp_engine / 2 && ++player.smoke_timer >= (player.hp_engine > 0 ? 4 : 2)) {
        s32 ex, ey;
        player.smoke_timer = 0;
        flight_local_to_world(f, 12, 0, &ex, &ey);
        fx_smoke(ex, ey, 2, player.hp_engine < d->hp_engine / 4);
    }

    /* ---- rearm and refuel at the home airfield */
    if (f->on_ground && f->speed == 0 && FX_INT(f->x) >= game.home_x0 && FX_INT(f->x) <= game.home_x1 &&
        player_needs_service()) {
        if (++player.rearm_timer == 60) {
            player_rearm();
            game_message("REARMED AND REFUELLED", 60);
        }
    } else {
        player.rearm_timer = 0;
    }

    /* ---- warnings */
    player.warn = 0;
    if (!f->on_ground) {
        s32 vy = f->vy;
        if (vy > 64 && dive > 15 && (alt * 256) / vy < 50)
            player.warn |= WARN_PULLUP;
        if (f->speed > d->vne * 19 / 20)
            player.warn |= WARN_OVERSPEED;
        if (f->stalled || f->speed < d->vstall + 120)
            player.warn |= WARN_STALL;
        if (player.centre_bomb >= 0 && !d->rack && !crutch_clear(f))
            player.warn |= WARN_PROP;
        if (events & FL_EDGE)
            game_message("RETURNING TO THE COMBAT AREA", 60);
    }
    if (f->fuel < d->fuel / 7)
        player.warn |= WARN_FUEL;
    if (player.fire)
        player.warn |= WARN_FIRE;
    if (player.fuel_leak)
        player.warn |= WARN_LEAK;
    player.wheel_braking = f->on_ground && wheel_brake && f->speed > 0;

    /* rolling fast with the throttle back (a landing, not a take-off run)
       and no brakes: remind the pilot */
    if (f->on_ground && f->speed > BRAKE_HINT_SPEED && f->throttle < 128 && !wheel_brake)
        player.warn |= WARN_BRAKE;
}

const char *player_key(u32 act) {
    int k;
    for (k = 0; k < N_BINDABLE; k++)
        if (bindable[k].act == act)
            return key_name(save.settings.keys[k]);
    return "?";
}

const char *player_brake_key(void) {
    return player_key(ACT_BRAKES);
}

/* ---------------------------------------------------------------- draw */

void player_draw(int cam_x, int cam_y) {
    Flight *f = &player.fl;
    int sx, sy, ld;
    if (player.state == PS_DEAD || !player.have_sprites)
        return;
    sx = FX_INT(f->x) - cam_x;
    sy = FX_INT(f->y) - cam_y;
    if (f->roll_timer > 2) {
        rot_draw(&player.roll, f->angle, sx, sy);
        return;
    }
    ld = (player.centre_bomb >= 0 ? 2 : 0) | (player.wing_bombs > 0 ? 1 : 0);
    if (f->def->cd_brake) {
        rot_draw(&player.rot[f->upside_down][f->brakes][ld], f->angle, sx, sy);
    } else {
        /* no dive brakes: that layer of the sprite is the retractable
           undercarriage, down on the ground and just after take-off */
        int gear = f->on_ground || flight_altitude(f) < 20;
        rot_draw(&player.rot[f->upside_down][gear][ld], f->angle, sx, sy);
    }

    /* the bomb crutch, swung down with the bomb still in its fork */
    if (player.crutch_bomb >= 0) {
        const Projectile *b = &proj[player.crutch_bomb];
        if (b->type == PROJ_BOMB && b->crutch > 0) {
            s32 ax, ay, cx, cy;
            flight_local_to_world(f, -2, 5, &ax, &ay);
            flight_local_to_world(f, 4, 5, &cx, &cy);
            gfx_line(FX_INT(ax) - cam_x, FX_INT(ay) - cam_y, FX_INT(b->x) - cam_x, FX_INT(b->y) - cam_y, PAL_LW + 8);
            gfx_line(FX_INT(cx) - cam_x, FX_INT(cy) - cam_y, FX_INT(b->x) - cam_x, FX_INT(b->y) - cam_y, PAL_LW + 8);
        } else {
            player.crutch_bomb = -1;
        }
    }
}
