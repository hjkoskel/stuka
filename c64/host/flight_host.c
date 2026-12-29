/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/*
 * flight_host.c -- the reference of game/flight.s. See src/flight.c, whose
 * rules these are. A tick here is 6/5 of the PC's, so changes per tick are
 * 6/5 of the PC's.
 */

#include "../game/flight64.h"
#include "../game/ground.h"
#include "../game/math64.h"

u16 fl_friction;

PlaneData fd;
s16 fl_x, fl_y;
u8 fl_xf, fl_yf;
u16 fl_ang;
u16 fl_spd8, fl_speed;
s16 fl_vx, fl_vy;
u16 fl_throttle, fl_fuel, fl_extra, fl_power, fl_turn;
s16 fl_g;
u16 fl_blackout;
u8 fl_ud, fl_brakes, fl_ground, fl_stalled, fl_roll;

/* kept between ticks: they change only with the load, damage, throttle */
u16 fl_mass, fl_thrust_k;
static u16 turn_k;
static u8 fuel_acc;

#define ANG_LEFT 0x8000u

void flight_load(void) {
    fl_mass = fd.mass + fl_fuel / 1000 + fl_extra;
    m_a = fd.thrust_k;
    m_b = fl_throttle;
    m_a = mul16_8();
    m_b = fl_power;
    fl_thrust_k = fl_fuel ? mul16_8() : 0;
    m_a = fd.mass + 150;
    m_b = fl_mass + 150;
    m_a = div_frac();
    m_b = fd.turn;
    turn_k = mul16_8();
    m_a = turn_k;
    m_b = fl_turn;
    turn_k = mul16_8();
}

static void init(s16 x, s16 y) {
    fl_x = x;
    fl_y = y;
    fl_xf = fl_yf = 0;
    fl_spd8 = fl_speed = 0;
    fl_vx = fl_vy = 0;
    fl_throttle = 0;
    fl_fuel = fd.fuel;
    fl_extra = 0;
    fl_power = 256;
    fl_turn = 256;
    fl_g = 256;
    fl_blackout = 0;
    fl_ud = fl_brakes = fl_ground = fl_stalled = fl_roll = 0;
    fuel_acc = 0;
}

static void ground_attitude(u16 att) {
    fl_ang = fl_ud ? ANG_LEFT - att : att;
}

void flight_on_ground(s16 x, u8 facing_left) {
    init(x, ground_y(x) - GEAR_H);
    fl_ud = facing_left;
    fl_ground = 1;
    ground_attitude(fd.ground_att);
    flight_load();
}

/* not on the C64 yet */
void flight_in_air(s16 x, s16 y, u16 ang, u16 speed) {
    init(x, y);
    fl_ang = ang;
    fl_ud = (u16)(ang + 0x4000) >= 0x8000u;
    fl_speed = speed;
    fl_spd8 = speed << 3;
    fl_throttle = 256;
    flight_load();
}

void flight_flip(void) {
    if (fl_ground) {
        if (fl_speed < 60) {
            fl_ud ^= 1;
            ground_attitude(fd.ground_att);
            fl_spd8 = fl_speed = 0;
        }
    } else if (!fl_roll) {
        fl_ud ^= 1;
        fl_roll = 7;
    }
}

u8 flight_heading(void) {
    return (u8)((u16)(fl_ang + 1024) >> 8) >> 3;
}

s16 flight_alt(void) {
    return ground_y(fl_x) - fl_y;
}

s8 flight_dive(void) {
    s16 e = (s16)fl_ang;            /* fold the left half over */
    if (e > 0x4000 || e < -0x4000)
        e = (s16)(ANG_LEFT - (u16)e);
    e = (e >> 5) * 45;
    return (s8)((128 - e) >> 8);
}

/* thrust - drag - friction, divided by the mass, toward zero */
static s16 acceleration(void) {
    u16 t = 0, d;
    if (fl_speed < fd.vprop && fl_thrust_k) {
        m_a = fl_thrust_k;
        m_b = fd.vprop - fl_speed;          /* fades with speed */
        t = mul16_8();
    }
    m_a = m_b = fl_speed >> 1;
    m_a = mul16_8();                        /* v * v / 1024 */
    m_b = fd.cd4;
    if (fl_brakes)
        m_b += fd.cd_brake4;
    d = mul16_8() + fl_friction;
    m_b = fl_mass;
    if (t >= d) {
        m_a = t - d;
        return div_small();
    }
    m_a = d - t;
    return -(s16)div_small();
}

s16 flight_accel(s16 delta) {
    s16 d = delta + acceleration(), t = d * 19;     /* d * 9.6 = 9 + 19/32, */
    return d * 9 + ((t + 16) >> 5);                 /* rounded evenly */
}

void flight_move(void) {
    u16 t = (u16)fl_xf + (u8)fl_vx;
    fl_xf = (u8)t;
    fl_x += (fl_vx >> 8) + (u8)(t >> 8);
    t = (u16)fl_yf + (u8)fl_vy;
    fl_yf = (u8)t;
    fl_y += (fl_vy >> 8) + (u8)(t >> 8);
}

void flight_forces(s16 delta) {
    s16 t;
    u16 p;
    m_ang = fl_ang;
    m_a = 60 * 256;
    t = m_sin();
    delta = flight_accel(delta - (t >> 8));
    if (delta < 0 && (u16)-delta > fl_spd8) {
        fl_spd8 = (u16)-delta - fl_spd8;    /* a tail slide */
        fl_ang += 0x8000u;
        fl_ud ^= 1;
    } else {
        fl_spd8 += delta;
    }
    fl_speed = fl_spd8 >> 3;
    m_a = fl_speed;                         /* speed / 4 * 6/5 */
    m_b = 77;
    m_a = mul16_8();
    m_ang = fl_ang;
    fl_vx = m_cos();
    fl_vy = -m_sin();
    p = fd.vstall + 350;
    if (fl_speed < p) {                     /* too little lift: it sinks */
        m_a = p - fl_speed;
        m_b = 38;
        fl_vy += mul16_8();
    }
    flight_move();
}

static void burn_fuel(void) {
    u8 n = 1 + (u8)(fl_throttle >> 6);
    if (!fl_fuel)
        return;
    fuel_acc += n;                          /* 6/5 of the PC's */
    if (fuel_acc >= 5) {
        fuel_acc -= 5;
        ++n;
    }
    if (fl_fuel <= n) {
        fl_fuel = 0;
        flight_load();
    } else {
        fl_fuel -= n;
    }
}

static u8 ground_step(s8 pitch, u8 wheel_brake) {
    u16 vrot = fd.vstall + 120, friction = fl_mass << 1;
    s16 a;
    s8 slope;

    if (wheel_brake)
        friction += fl_mass << 4;
    fl_friction = friction;
    a = flight_accel(0);
    if (a < 0 && (u16)-a >= fl_spd8)
        fl_spd8 = 0;
    else
        fl_spd8 += a;
    fl_speed = fl_spd8 >> 3;
    burn_fuel();

    if (pitch > 0 && fl_speed >= vrot) {
        fl_ground = 0;
        ground_attitude(DEG(7));
        fl_y -= 2;
        return FL_TOOKOFF;
    }
    if (fl_speed < vrot) {                  /* the tail comes up with speed */
        m_a = vrot - fl_speed;
        m_b = fd.att_k;
        ground_attitude(mul16_8());
    } else {
        ground_attitude(0);
    }

    m_a = fl_speed;                         /* speed / 4 * 6/5 */
    m_b = 77;
    fl_vx = mul16_8();
    if (fl_ud)
        fl_vx = -fl_vx;
    fl_vy = 0;
    flight_move();
    if (fl_x < 8) {
        fl_x = 8;
        fl_spd8 = fl_speed = 0;
    } else if ((u16)fl_x > (u16)(world_w - 8)) {
        fl_x = world_w - 8;
        fl_spd8 = fl_speed = 0;
    }
    fl_y = ground_y(fl_x) - GEAR_H;
    fl_yf = 0;

    if (ground_type(fl_x) == SURF_WATER)
        return FL_CRASH | FL_WATER;
    if (fl_speed > 500) {
        slope = ground_slope(fl_x);
        if (slope > 4 || slope < -4)
            return FL_CRASH;
    }
    if (fl_speed) {
        flight_contacts();
        if (c_nose)
            return FL_CRASH;
    }
    return 0;
}

static u8 landing_ok(void) {
    s16 p;
    s8 slope;
    if (ground_type(fl_x) == SURF_WATER || fl_speed > 2700 || fl_vy > 614)
        return 0;
    slope = ground_slope(fl_x);
    if (slope > 3 || slope < -3)
        return 0;
    p = fl_ud ? (s16)(ANG_LEFT - fl_ang) : (s16)fl_ang;
    return p > -(s16)DEG(8) && p < (s16)DEG(18);
}

static u8 touch(void) {
    u8 wheel, tail, other;
    flight_contacts();
    wheel = c_wheel;
    tail = c_tail;
    other = c_other;
    if (!(wheel | tail | other))
        return 0;
    if (!other && wheel == 1 && landing_ok()) {
        fl_ground = 1;
        fl_stalled = 0;
        fl_brakes = 0;
        fl_spd8 -= fl_spd8 >> 2;
        fl_speed = fl_spd8 >> 3;
        fl_y = ground_y(fl_x) - GEAR_H;
        fl_yf = 0;
        return FL_LANDED;
    }
    if (!other && tail == 1 && !wheel && fl_vy < 154 && landing_ok()) {
        --fl_y;                             /* tail wheel first: settle */
        return 0;
    }
    return ((wheel | tail | other) & 2) ? FL_CRASH | FL_WATER : FL_CRASH;
}

u8 flight_step(s8 pitch, u8 wheel_brake) {
    u16 rate, p8;
    s16 grav, delta = 0, t;
    u8 events = 0, up;

    if (fl_roll)
        --fl_roll;

    if (fl_ground) {
        fl_g = 256;
        fl_blackout = fl_blackout > 7 ? fl_blackout - 7 : 0;
        return ground_step(pitch, wheel_brake);
    }

    /* ---- controls and the g load the pilot feels */
    m_ang = fl_ang;
    m_a = 256;
    grav = m_cos();
    if (fl_ud)
        grav = -grav;
    if (fl_stalled || fl_speed <= fd.vstall)
        pitch = 0;
    if (pitch) {
        rate = turn_k;
        m_a = fl_speed - fd.vstall;
        if (m_a < 900) {
            m_b = 73;                       /* * 256 / 900 */
            m_a = mul16_8();
            m_b = turn_k;
            rate = mul16_8();
        }
        p8 = rate_limit[(u8)(fl_speed >> 6)];       /* 7 g */
        if (rate > p8)
            rate = p8;
        m_a = fl_speed;
        m_b = rate;
        p8 = mul16_8();
        delta = -(s16)(p8 >> 9);            /* turning bleeds energy */
        m_a = p8;
        m_b = 130;                          /* speed * rate / 2009 */
        t = mul16_8() >> 2;
        fl_g = pitch > 0 ? grav + t : grav - t;
        m_a = rate;
        m_b = 218;                          /* to 65536 per circle, * 6/5 */
        rate = mul16_8();
        up = pitch > 0;
        if (up != fl_ud)
            fl_ang += rate;
        else
            fl_ang -= rate;
    } else {
        fl_g = grav;
    }

    /* ---- blackout: only positive g */
    if (fl_g > 5 * 256) {
        fl_blackout += (u16)((fl_g - 5 * 256) >> 6) + 1;
        if (fl_blackout > 256)
            fl_blackout = 256;
    } else {
        fl_blackout = fl_blackout > 6 ? fl_blackout - 6 : 0;
    }

    /* ---- stall: the nose falls to a moderate dive until speed returns */
    if (!fl_stalled && (fl_speed < fd.vstall || fl_y < 12)) {
        fl_stalled = 1;
        events = FL_STALLED;
    }
    if (fl_stalled) {
        if (flight_dive() < 35) {
            p8 = (u16)(fl_ang + 0x4000) >= 0x8000u ? DEG(180 + 35) : DEG(360 - 35);
            t = (s16)(p8 - fl_ang);
            if (t < 656 && t > -656)
                fl_ang = p8;
            else if (t > 0)
                fl_ang += 656;              /* 3 degrees per PC tick */
            else
                fl_ang -= 656;
        }
        if (fl_speed > fd.vstall + 250 && fl_y >= 12)
            fl_stalled = 0;
    }

    fl_friction = 0;
    flight_forces(delta);
    burn_fuel();

    /* ---- the edges of the world turn it back */
    if ((fl_x < 40 && fl_vx < 0) || (fl_vx > 0 && (u16)fl_x > (u16)(world_w - 40))) {
        fl_ang = ANG_LEFT - fl_ang;
        fl_ud ^= 1;
        fl_roll = 7;
        events |= FL_EDGE;
    }
    if (fl_y < 0)
        fl_y = 0;

    if (fl_y > band_y - 12)
        events |= touch();
    return events;
}
