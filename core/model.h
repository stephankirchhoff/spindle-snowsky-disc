/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Stephan Kirchhoff */
/* Library, queue and platform calls. No LVGL in here. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { K_MUSIC, K_PODCAST, K_BOOK, K_LIST };
typedef struct { char *title, *artist, *album; int kind, dur, no, year, g; int pos; bool done, liked; } Track;
typedef struct { char *name, *sub; int kind, year, n, *tr; } Group;   /* album, show, book or playlist */
typedef struct { char *name; int first, n; } Artist;                  /* range in albums[] */
extern Track *T; extern int nT;
extern Group *G; extern int nG;
extern int *albums, nAlbums, *shows, nShows, *books, nBooks, *lists, nLists, *songs, nSongs;
extern Artist *A; extern int nA;
extern int *Q, nQ, qi, repeatMode; extern bool shuffleOn, playing; extern int volume, eqPreset, speedIx;
extern double posNow;
extern const char *EQ[]; extern const int nEQ; extern const float SPEED[];

void lib_reset(void);
int  lib_add(const char *title, const char *artist, const char *album, int kind, int dur, int no, int year, int pos);
void lib_list(const char *name); void lib_list_add(int track);
void lib_done(void);
int  cur(void);                      /* playing track or -1 */
void q_play(const int *ids, int n, int start); void q_shuffle_play(const int *ids, int n);
void q_jump(int i); void q_next(bool user); void q_prev(void); void q_toggle(void); void q_seek(double s);
void q_shuffle(void); void set_volume(int v);

/* The platform supplies these: the browser now, MPD and discd on the player later. */
void plat_load(int track, double pos, bool play);
void plat_play(bool on); void plat_seek(double s); void plat_volume(int v); void plat_eq(int preset); void plat_speed(float s);
void plat_cover(int track, int size, int slot);   /* answers with ui_cover_ready(slot) */
void plat_save(int track, double pos, bool done); void plat_like(int track, bool on);
float plat_level(void);
void plat_focus(bool on);             /* remember the choice */
void plat_clock(int *h, int *m);
int plat_battery(bool *charging);        /* percent, 0 to 100 */
