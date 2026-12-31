/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Stephan Kirchhoff */
#include "model.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
Track *T; int nT; Group *G; int nG; Artist *A; int nA;
int *albums, nAlbums, *shows, nShows, *books, nBooks, *lists, nLists, *songs, nSongs;
int *Q, nQ, qi, repeatMode; bool shuffleOn, playing; int volume = 46, eqPreset, speedIx = 1; double posNow;
const char *EQ[] = { "Flat", "Bass", "Warm", "Vocal", "Bright", "Late night" }; const int nEQ = 6;
const float SPEED[] = { .8f, 1, 1.25f, 1.5f, 1.75f, 2 };
static int capT, capG;
static char *dup(const char *s) { char *r = malloc(strlen(s) + 1); return strcpy(r, s); }

void lib_reset(void) {
  for (int i = 0; i < nT; i++) { free(T[i].title); free(T[i].artist); free(T[i].album); }
  for (int i = 0; i < nG; i++) { free(G[i].name); free(G[i].sub); free(G[i].tr); }
  for (int i = 0; i < nA; i++) free(A[i].name);
  nT = nG = nA = nQ = qi = 0; nAlbums = nShows = nBooks = nLists = nSongs = 0; playing = false; posNow = 0;
}
int lib_add(const char *title, const char *artist, const char *album, int kind, int dur, int no, int year, int pos) {
  if (nT == capT) T = realloc(T, sizeof *T * (capT = capT ? capT * 2 : 256));
  T[nT] = (Track){ dup(title), dup(artist), dup(album), kind, dur, no, year, -1, pos, false, false };
  return nT++;
}
static Group *newg(const char *name, const char *sub, int kind) {
  if (nG == capG) G = realloc(G, sizeof *G * (capG = capG ? capG * 2 : 64));
  G[nG] = (Group){ dup(name), dup(sub), kind, 0, 0, NULL }; return &G[nG++];
}
static void gadd(Group *g, int t) { if (!(g->n & (g->n - 1)) || !g->n) g->tr = realloc(g->tr, sizeof(int) * (g->n ? g->n * 2 : 1)); g->tr[g->n++] = t; }
/* playlists arrive before lib_done, so they are held back until the albums exist */
static struct { char *name; int *tr, n; } P[128]; static int nP;
void lib_list(const char *name) { if (nP < 128) { P[nP].name = dup(name); P[nP].tr = NULL; P[nP++].n = 0; } }
void lib_list_add(int t) { if (nP) { int n = P[nP - 1].n; if (!(n & (n - 1))) P[nP - 1].tr = realloc(P[nP - 1].tr, sizeof(int) * (n ? n * 2 : 1)); P[nP - 1].tr[P[nP - 1].n++] = t; } }

static int cmpT(const void *a, const void *b) {
  const Track *x = &T[*(int *)a], *y = &T[*(int *)b]; int c;
  if ((c = x->kind - y->kind)) return c;
  if ((c = strcasecmp(x->artist, y->artist))) return c;
  if ((c = strcasecmp(x->album, y->album))) return c;
  if ((c = x->no - y->no)) return c;
  return strcasecmp(x->title, y->title);
}
static int cmpS(const void *a, const void *b) { return strcasecmp(T[*(int *)a].title, T[*(int *)b].title); }
void lib_done(void) {
  int *o = malloc(sizeof(int) * (nT + 1)); for (int i = 0; i < nT; i++) o[i] = i;
  qsort(o, nT, sizeof(int), cmpT);
  int ng = 0;
  for (int i = 0; i < nT; i++) {
    Track *t = &T[o[i]]; Group *g = nG ? &G[nG - 1] : NULL;
    if (!g || g->kind != t->kind || strcasecmp(g->name, t->album) || strcasecmp(g->sub, t->artist)) { g = newg(t->album, t->artist, t->kind); g->year = t->year; ng++; }
    t->g = nG - 1; gadd(g, o[i]);
  }
  free(o);
  albums = realloc(albums, sizeof(int) * (ng + 1)); shows = realloc(shows, sizeof(int) * (ng + 1)); books = realloc(books, sizeof(int) * (ng + 1));
  A = realloc(A, sizeof *A * (ng + 1)); songs = realloc(songs, sizeof(int) * (nT + 1));
  for (int i = 0; i < nG; i++) {
    if (G[i].kind == K_PODCAST) shows[nShows++] = i;
    else if (G[i].kind == K_BOOK) books[nBooks++] = i;
    else { if (!nA || strcasecmp(A[nA - 1].name, G[i].sub)) A[nA++] = (Artist){ dup(G[i].sub), nAlbums, 0 }; A[nA - 1].n++; albums[nAlbums++] = i; }
  }
  for (int i = 0; i < nT; i++) if (T[i].kind == K_MUSIC) songs[nSongs++] = i;
  qsort(songs, nSongs, sizeof(int), cmpS);
  lists = realloc(lists, sizeof(int) * (nP + 1));
  for (int i = 0; i < nP; i++) {
    if (P[i].n) { Group *g = newg(P[i].name, "", K_LIST); for (int k = 0; k < P[i].n; k++) gadd(g, P[i].tr[k]); lists[nLists++] = nG - 1; }
    free(P[i].name); free(P[i].tr);
  }
  nP = 0;
}

int cur(void) { return nQ ? Q[qi] : -1; }
static void keep(void) { int t = cur(); if (t >= 0 && T[t].kind != K_MUSIC) { T[t].pos = (int)posNow; if (T[t].dur && posNow > T[t].dur - 20) T[t].done = true, T[t].pos = 0; plat_save(t, T[t].pos, T[t].done); } }
static void start(bool play) {
  Track *t = &T[cur()]; posNow = t->kind == K_MUSIC ? 0 : t->pos; playing = play;
  plat_speed(t->kind == K_MUSIC ? 1 : SPEED[speedIx]); plat_load(cur(), posNow, play);
}
static void setq(const int *ids, int n) { keep(); int *q = malloc(sizeof(int) * n); memcpy(q, ids, sizeof(int) * n); free(Q); Q = q; nQ = n; }
void q_play(const int *ids, int n, int s) { if (n < 1) return; setq(ids, n); qi = s; if (shuffleOn && T[Q[s]].kind == K_MUSIC) { shuffleOn = false; q_shuffle(); } start(true); }
void q_shuffle_play(const int *ids, int n) { if (n < 1) return; setq(ids, n); qi = rand() % n; shuffleOn = false; q_shuffle(); start(true); }
void q_shuffle(void) {   /* on: mix what comes next. off: only the flag changes, the order stays as heard */
  shuffleOn = !shuffleOn; if (!shuffleOn || !nQ) return;
  int c = Q[qi]; Q[qi] = Q[0]; Q[0] = c; qi = 0;
  for (int i = nQ - 1; i > 1; i--) { int j = 1 + rand() % i; int x = Q[i]; Q[i] = Q[j]; Q[j] = x; }
}
void q_jump(int i) { if (i < 0 || i >= nQ) return; keep(); qi = i; start(true); }
void q_next(bool user) {
  if (!nQ) return;
  if (!user && T[cur()].kind != K_MUSIC) posNow = T[cur()].dur;
  if (!user && repeatMode == 2) { q_seek(0); playing = true; plat_play(true); return; }
  bool p = playing || !user; keep();
  if (qi + 1 < nQ) qi++; else if (repeatMode || user) { qi = 0; if (!repeatMode && !user) p = false; } else { playing = false; posNow = 0; plat_seek(0); plat_play(false); return; }
  start(p);
}
void q_prev(void) { if (!nQ) return; if (posNow > 4 || !qi) { q_seek(0); return; } bool p = playing; keep(); qi--; start(p); }
void q_toggle(void) { if (!nQ) return; playing = !playing; if (!playing) keep(); plat_play(playing); }
void q_seek(double s) { if (!nQ) return; int d = T[cur()].dur; if (d && s > d - 1) s = d - 1; if (s < 0) s = 0; posNow = s; plat_seek(s); }
void set_volume(int v) { volume = v < 0 ? 0 : v > 100 ? 100 : v; plat_volume(volume); }
