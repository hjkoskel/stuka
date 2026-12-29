/* feel.h -- manoeuvres run on the PC's flight model (feel_pc.c) and on
 * the C64's (feel_c64.c); tools/feelcheck.py compares the results.
 * The including file defines: HZ, void ground_init(void),
 * void start_ground(int), void start_air(int plane, int alt, int deg,
 * int speed), int step(int pitch, int wheel), and the getters below.
 * Units: seconds, px, PC speed units. */
static void out(const char *id, const char *what, double v) {
    printf("%s %s %.3f\n", id, what, v);
}

static void feel(int p) {
    const char *id = plane_id(p);
    int i, ev, x0;
    double y0, top;

    start_ground(p);
    set_throttle(256);
    x0 = get_x();
    for (i = 0; i < 60 * HZ; i++) {
        ev = step(1, 0);
        if (ev & FL_TOOKOFF)
            break;
        if (ev & FL_CRASH)
            break;
    }
    out(id, "takeoff_run", get_x() - x0);
    out(id, "takeoff_time", (double)i / HZ);

    /* level top speed: angle held level */
    start_air(p, 400, 0, 2000);
    for (i = 0; i < 60 * HZ; i++) {
        hold_level();
        step(0, 0);
    }
    out(id, "level_speed", get_speed());

    /* a vertical dive for 5 s, and over 600 px */
    start_air(p, 800, 270, 1500);
    set_brakes(1);
    set_throttle(0);
    for (i = 0; i < 5 * HZ; i++)
        step(0, 0);
    out(id, "dive_brakes_speed", get_speed());
    start_air(p, 800, 270, 1500);
    set_throttle(0);
    for (i = 0; i < 5 * HZ; i++)
        step(0, 0);
    out(id, "dive_clean_speed", get_speed());

    /* pull-out from 600 km/h */
    start_air(p, 700, 280, 3600);
    y0 = get_y();
    top = 0;
    for (i = 0; i < 20 * HZ && get_dive() > 0; i++) {
        step(1, 0);
        if (get_g() > top)
            top = get_g();
    }
    out(id, "pullout_loss", get_y() - y0);
    out(id, "pullout_g", top);
    out(id, "pullout_blackout", get_blackout());

    /* half a loop upward from level: height gained is the turn circle */
    start_air(p, 300, 0, 3600);     /* slower ones stall at the top, or just do not */
    y0 = get_y();
    for (i = 0; i < 20 * HZ && !facing_back(); i++)
        step(1, 0);
    for (; i < 20 * HZ && get_dive() < 0; i++)
        step(1, 0);
    out(id, "loop_height", y0 - get_y());

    /* a zoom climb until it stalls */
    start_air(p, 300, 30, 2400);
    set_throttle(0);
    y0 = get_y();
    for (i = 0; i < 60 * HZ; i++)
        if (step(0, 0) & FL_STALLED)
            break;
    out(id, "stall_speed", get_speed());
    out(id, "zoom_height", y0 - get_y());
    out(id, "zoom_time", (double)i / HZ);

    /* an approach with the throttle closed, and the run-out with brakes */
    start_air(p, 21, 357, 1500);
    set_throttle(0);
    x0 = get_x();
    for (i = 0; i < 60 * HZ; i++) {
        ev = step(0, 1);
        if (ev & (FL_LANDED | FL_CRASH))
            break;
    }
    out(id, "landed", ev & FL_CRASH ? -1 : ev & FL_LANDED ? 1 : 0);
    x0 = get_x();
    for (; i < 60 * HZ && get_speed() > 0; i++)
        step(0, 1);
    out(id, "brake_run", get_x() - x0);
}

int main(void) {
    int p;
    ground_init();
    for (p = 0; p < 13; p++)
        feel(p);
    return 0;
}
