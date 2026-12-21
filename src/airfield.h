/*
 * Stuka - a side-view dive bomber game.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* airfield.h -- scenery at the airfields: a control tower, a hangar and
   a flag beyond the ends of every runway. The home field is German
   (concrete tower and hangar, the swastika flag), any other is Soviet
   (wooden watchtower, canvas hangar, the hammer and sickle). They stand
   back from the strip: drawn behind the ground units, they do not take
   part in the simulation (no collisions, no damage, no random numbers). */

#ifndef STUKA_AIRFIELD_H
#define STUKA_AIRFIELD_H

#define AF_GERMAN 0
#define AF_SOVIET 1

/* after world_build(): place the scenery for the runways in the world
   (home_x0..home_x1 is the German field; 0, 0 = none) */
void airfield_build(int home_x0, int home_x1);
void airfield_draw(int cam_x, int cam_y, int tick);

/* for tests: what was placed */
int  airfield_count(void);
void airfield_item(int i, const char **sprite, int *x, int *side);

#endif
