/*
 * Stuka64 - Stuka for the PAL Commodore 64.
 * Copyright (C) 2026  Stuka authors
 * Licensed under the GNU GPL version 3 or later; see COPYING.
 */

/* hw_host.h -- host-only extras */

#ifndef STUKA64_HW_HOST_H
#define STUKA64_HW_HOST_H

int host_input_open(const char *path);      /* NULL: no input */
int host_pokes(const char *path, long tick);        /* "!" lines of a recording */
extern const char *host_mission_path;
void host_load(int plane);                  /* the files of a mission; -1: its own aircraft */
void host_font(void);
unsigned short host_back(void);             /* the screen being drawn */
extern int host_last_sfx;
unsigned long host_checksum(void);          /* over simstate.h */
unsigned long picture_checksum(void);       /* the pixels of both screens */
void host_dump(void);                       /* the same as a line of hex */

/* between the C references of the assembly */
int ov_alloc_host(int owner);                /* a character, or -1; owner: picture + 1, or 0 */
int ov_before_host(void);                    /* number of the picture on the screen */
void pic_broken_host(int p);
void pic_renumber_host(void);
void ov_use_host(u8 c);
int ov_dot_host(void);                  /* ov_dot(); 0: nothing drawn */
void ov_own_host(u8 c, u8 owner);
u8 ov_owner_host(u8 c);
void man_broken_host(int man, u8 c);
void men_stale_host(void);
void ov_puff_host(u8 left);                     /* a puff of smoke at g_x, g_y */
u8 veh_test_host(s16 x, s16 y);              /* 128 + vehicle, or 0 */

#endif
