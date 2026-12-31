/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Stephan Kirchhoff */
/* The Disc's screen in a browser. JavaScript supplies files, sound and pointer. */
#include "../core/ui.h"
#include "../core/model.h"
#include <emscripten.h>
#include <stdlib.h>
static uint32_t *fb, *rgba; static int px, py, dn; static bool dirty;
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *m) {
  (void)m; for (int y = a->y1; y <= a->y2; y++) for (int x = a->x1; x <= a->x2; x++) { uint32_t p = fb[y * S + x]; rgba[y * S + x] = 0xff000000u | (p & 255) << 16 | (p & 0xff00) | (p >> 16 & 255); }
  dirty = true; lv_display_flush_ready(d);
}
static void rd(lv_indev_t *i, lv_indev_data_t *d) { (void)i; d->point.x = px; d->point.y = py; d->state = dn ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; }
static uint32_t now(void) { return (uint32_t)emscripten_get_now(); }
EM_JS(void, load_, (int t, double p, int play), { P.load(t, p, play) }) EM_JS(void, plat_play_, (int on), { P.play(on) }) EM_JS(void, plat_seek, (double s), { P.seek(s) })
EM_JS(void, plat_volume, (int v), { P.volume(v) }) EM_JS(void, plat_eq, (int v), { P.eq(v) }) EM_JS(void, plat_speed, (float v), { P.speed(v) }) EM_JS(void, plat_cover, (int t, int s, int k), { P.cover(t, s, k) })
EM_JS(void, save_, (int t, double p, int d), { P.save(t, p, d) }) EM_JS(void, like_, (int t, int on), { P.like(t, on) }) EM_JS(float, plat_level, (void), { return P.level() })
EM_JS(void, focus_, (int on), { P.focus(on) })
void plat_focus(bool on) { focus_(on); }
EM_JS(int, clk, (void), { const d = new Date(); return d.getHours() * 60 + d.getMinutes() })
void plat_load(int t, double p, bool on) { load_(t, p, on); }
void plat_play(bool on) { plat_play_(on); } void plat_save(int t, double p, bool d) { save_(t, p, d); } void plat_like(int t, bool on) { like_(t, on); } EM_JS(int, bat_, (void), { return P.battery() })
int plat_battery(bool *c) { int v = bat_(); *c = v > 999; return v % 1000; }
void plat_clock(int *h, int *m) { int c = clk(); *h = c / 60; *m = c % 60; }
#define X EMSCRIPTEN_KEEPALIVE
X void boot(void) {
  lv_init(); lv_tick_set_cb(now); fb = calloc(S * S, 4); rgba = calloc(S * S, 4); srand((unsigned)(emscripten_get_now() * 1000));
  lv_display_t *d = lv_display_create(S, S); lv_display_set_buffers(d, fb, NULL, S * S * 4, LV_DISPLAY_RENDER_MODE_DIRECT); lv_display_set_flush_cb(d, flush);
  lv_indev_t *i = lv_indev_create(); lv_indev_set_type(i, LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(i, rd); lv_timer_set_period(lv_indev_get_read_timer(i), 12); lv_indev_set_scroll_throw(i, 6); ui_init();
}
X uint32_t *tick(void) { dirty = false; lv_timer_handler(); return dirty ? rgba : NULL; }
X void pointer(int x, int y, int d) { px = x; py = y; dn = d; }
X void set_pos(double p, int dur) { posNow = p; if (dur && cur() >= 0) T[cur()].dur = dur; }
X void queue(int track, double p) { int g = T[track].g, i = 0; while (G[g].tr[i] != track) i++; q_play(G[g].tr, G[g].n, i); playing = false; plat_play(false); if (p) q_seek(p); }
X void w_reset(void) { lib_reset(); } X int w_add(const char *a, const char *b, const char *c, int k, int d, int n, int y, int p, int done, int liked) { int i = lib_add(a, b, c, k, d, n, y, p); T[i].done = done; T[i].liked = liked; return i; }
X void w_list(const char *n) { lib_list(n); } X void w_list_add(int t) { lib_list_add(t); } X void w_done(void) { lib_done(); } X void w_open(int p) { ui_library_changed(p); }
X uint32_t *w_buf(int k) { return ui_cover_buf(k); } X void w_ready(int k) { ui_cover_ready(k); } X void w_ended(void) { ui_track_ended(); } X void w_back(void) { ui_back(); } X void w_wheel(int d) { ui_wheel(d); }
X void w_power(void) { ui_key_power(); } X void w_play(void) { ui_key_play(); } X void w_vol(int d) { ui_key_volume(d); } X int w_on(void) { return ui_screen_on(); } X int w_first(int n) { return nAlbums ? G[albums[n % nAlbums]].tr[0] : -1; } X int w_playing(void) { return playing; }
X void w_focus(int on) { ui_set_focus(on); }
