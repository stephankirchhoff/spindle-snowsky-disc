/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Stephan Kirchhoff */
/* Spindle. Everything on the 360 x 360 round screen. */
#include "ui.h"
#include "model.h"
#include "icons.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

LV_FONT_DECLARE(f18) LV_FONT_DECLARE(f22) LV_FONT_DECLARE(f28) LV_FONT_DECLARE(f40) LV_FONT_DECLARE(i24) LV_FONT_DECLARE(i34)
#define HEX lv_color_hex
static bool focus;   /* focus mode: white on black, words and movement only */
#define BG    (focus ? 0x000000u : 0x111214u)
#define CARD  (focus ? 0x000000u : 0x1e2024u)
#define INK   (focus ? 0xffffffu : 0xf4f4f6u)
#define DIM   (focus ? 0xbdbdbdu : 0xa4a6aeu)
#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))

static uint32_t coverAccent = 0x8a97ff;
#define accent (focus ? 0xffffffu : coverAccent)
static bool motion = true, screenOn = true, bt = false, wifi = true;
static int bright = 80, sleepMin = 0; static uint32_t sleepAt;
static lv_obj_t *pages, *ring, *mini, *shade, *toastBox, *toastIco, *toastTxt, *black, *edgeL, *edgeT, *rimLetter, *miniTxt;
static uint32_t ringHold, toastHold;
static lv_obj_t *shVol, *shBri, *shBt, *shWifi, *shSleep, *shFocus, *shGear, *shVi, *shBi;
static void np_open(void); static void np_track(void); static void refresh_all(void); static void shade_open(bool); static void set_focus(bool);

/* ---------- small helpers ---------- */
static lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h) {
  lv_obj_t *o = lv_obj_create(p); lv_obj_remove_style_all(o); lv_obj_set_pos(o, x, y); lv_obj_set_size(o, w, h);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE); lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE); return o;
}
static void fill(lv_obj_t *o, uint32_t c, int opa, int rad) { lv_obj_set_style_bg_color(o, HEX(c), 0); lv_obj_set_style_bg_opa(o, opa, 0); lv_obj_set_style_radius(o, rad, 0); }
static lv_obj_t *text(lv_obj_t *p, const lv_font_t *f, uint32_t c, const char *s) {
  lv_obj_t *l = lv_label_create(p); lv_obj_set_style_text_font(l, f, 0); lv_obj_set_style_text_color(l, HEX(c), 0); lv_label_set_text(l, s); return l;
}
static lv_obj_t *textC(lv_obj_t *p, const lv_font_t *f, uint32_t c, int y, int w, const char *s) {
  lv_obj_t *l = text(p, f, c, s); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); lv_obj_set_size(l, w, lv_font_get_line_height(f));
  lv_obj_set_pos(l, (S - w) / 2, y); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); return l;
}
static lv_obj_t *iconbtn(lv_obj_t *p, int cx, int cy, int d, const lv_font_t *f, const char *ic, lv_event_cb_t cb, void *ud) {
  lv_obj_t *b = box(p, cx - d / 2, cy - d / 2, d, d); fill(b, 0xffffff, 0, d); lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(b, 50, LV_STATE_PRESSED); lv_obj_t *l = text(b, f, INK, ic); lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud); return b;
}
static void setIcon(lv_obj_t *b, const char *ic, uint32_t c) { lv_obj_t *l = lv_obj_get_child(b, 0); if (strcmp(lv_label_get_text(l), ic)) lv_label_set_text(l, ic); lv_obj_set_style_text_color(l, HEX(c), 0); }
static void put(lv_obj_t *l, const char *s) { if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s); }
static void anim(void *var, lv_anim_exec_xcb_t cb, int a, int b, int ms, lv_anim_completed_cb_t done) {
  lv_anim_t n; lv_anim_init(&n); lv_anim_set_var(&n, var); lv_anim_set_exec_cb(&n, cb); lv_anim_set_values(&n, a, b); lv_anim_set_duration(&n, ms);
  lv_anim_set_path_cb(&n, lv_anim_path_ease_out); if (done) lv_anim_set_completed_cb(&n, done); lv_anim_start(&n);
}
static void xcb(void *o, int32_t v) { lv_obj_set_x(o, v); }
static void ycb(void *o, int32_t v) { lv_obj_set_y(o, v); }
static char *clockfmt(char *b, int s) { if (s < 0) s = 0; if (s >= 3600) sprintf(b, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); else sprintf(b, "%d:%02d", s / 60, s % 60); return b; }
static char *longfmt(char *b, int s) { int m = (s + 30) / 60; if (m >= 60) sprintf(b, "%d h %d min", m / 60, m % 60); else sprintf(b, "%d min", m); return b; }

/* ---------- covers: three sizes, oldest one makes room ---------- */
enum { C_FULL, C_MID, C_THUMB }; static const int CPX[] = { 360, 208, 56 }; static const int CN[] = { 3, 12, 40 };
#define NC 55
static struct { int g, size, state; uint32_t used; uint32_t *px; lv_image_dsc_t dsc; } C[NC]; static uint32_t tickC;
static void covers_init(void) {
  int k = 0;
  for (int s = 0; s < 3; s++) for (int i = 0; i < CN[s]; i++, k++) {
    int w = CPX[s]; C[k].g = -1; C[k].size = s; C[k].px = malloc(w * w * 4);
    C[k].dsc.header.magic = LV_IMAGE_HEADER_MAGIC; C[k].dsc.header.cf = LV_COLOR_FORMAT_XRGB8888; C[k].dsc.header.w = C[k].dsc.header.h = w; C[k].dsc.header.stride = w * 4;
    C[k].dsc.data_size = w * w * 4; C[k].dsc.data = (uint8_t *)C[k].px;
  }
}
uint32_t *ui_cover_buf(int slot) { return C[slot].px; }
static int cov(int g, int size) {   /* slot when ready, else -1 and the cover is on its way */
  if (g < 0) return -1; int old = -1;
  if (G[g].kind == K_LIST) g = T[G[g].tr[0]].g;
  for (int k = 0; k < NC; k++) if (C[k].size == size) {
    if (C[k].g == g) { C[k].used = ++tickC; return C[k].state == 2 ? k : -1; }
    if (C[k].state != 1 && (old < 0 || C[k].used < C[old].used)) old = k;
  }
  if (old < 0) return -1;
  C[old].g = g; C[old].state = 1; C[old].used = ++tickC; plat_cover(G[g].tr[0], CPX[size], old); return -1;
}
/* A cover box asks for its picture only when it is really drawn. */
static void cv_draw(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_target(e); lv_layer_t *ly = lv_event_get_layer(e); int v = (int)(intptr_t)lv_obj_get_user_data(o) - 1;
  if (v < 0) return; int g = v >> 2, size = v & 3, rad = lv_obj_get_style_radius(o, 0); lv_area_t a; lv_obj_get_coords(o, &a);
  int k = cov(g, size);
  if (k < 0) { lv_draw_rect_dsc_t r; lv_draw_rect_dsc_init(&r); r.bg_color = HEX(0x2a2c32); r.radius = rad; lv_draw_rect(ly, &r, &a); return; }
  lv_draw_image_dsc_t d; lv_draw_image_dsc_init(&d); d.src = &C[k].dsc; d.clip_radius = rad; lv_draw_image(ly, &d, &a);
}
static lv_obj_t *cover(lv_obj_t *p, int x, int y, int size, int rad) { lv_obj_t *o = box(p, x, y, CPX[size], CPX[size]); lv_obj_set_style_radius(o, rad, 0); lv_obj_add_event_cb(o, cv_draw, LV_EVENT_DRAW_MAIN, NULL); return o; }
static void setcover(lv_obj_t *o, int g, int size) { void *v = (void *)(intptr_t)((g << 2 | size) + 1); if (g < 0) v = NULL; if (lv_obj_get_user_data(o) != v) { lv_obj_set_user_data(o, v); lv_obj_invalidate(o); } }

/* ---------- pages ---------- */
typedef struct Page { lv_obj_t *o; void (*wheel)(struct Page *, int); void (*refresh)(struct Page *); void (*ready)(struct Page *); void *d; bool player; } Page;
static Page st[14]; static int sp = -1;
static void chrome(void) {   /* the mini cover and edge strips step aside for the player */
  bool pl = sp >= 0 && st[sp].player; int t = cur();
  if (pl || t < 0) lv_obj_add_flag(mini, LV_OBJ_FLAG_HIDDEN); else { lv_obj_remove_flag(mini, LV_OBJ_FLAG_HIDDEN); put(miniTxt, T[t].title); if (!focus) setcover(lv_obj_get_child(mini, 0), T[t].g, C_THUMB); }
  lv_obj_set_pos(mini, focus ? 95 : 151, focus ? 302 : 298); lv_obj_set_size(mini, focus ? 170 : 58, focus ? 48 : 58); lv_obj_set_style_bg_color(mini, HEX(BG), 0);
  if (focus) { lv_obj_add_flag(lv_obj_get_child(mini, 0), LV_OBJ_FLAG_HIDDEN); lv_obj_remove_flag(miniTxt, LV_OBJ_FLAG_HIDDEN); } else { lv_obj_remove_flag(lv_obj_get_child(mini, 0), LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(miniTxt, LV_OBJ_FLAG_HIDDEN); }
  if (pl) { lv_obj_add_flag(edgeL, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(edgeT, LV_OBJ_FLAG_HIDDEN); } else { lv_obj_remove_flag(edgeL, LV_OBJ_FLAG_HIDDEN); lv_obj_remove_flag(edgeT, LV_OBJ_FLAG_HIDDEN); }
  if (t < 0) lv_obj_add_flag(ring, LV_OBJ_FLAG_HIDDEN); else lv_obj_remove_flag(ring, LV_OBJ_FLAG_HIDDEN);
}
static void pushed(lv_anim_t *a) { for (int i = 0; i < sp; i++) lv_obj_add_flag(st[i].o, LV_OBJ_FLAG_HIDDEN); (void)a; }
static Page *push(bool still) {
  if (sp >= 0) lv_anim_delete(st[sp].o, xcb), lv_obj_set_x(st[sp].o, 0);
  Page *p = &st[++sp]; memset(p, 0, sizeof *p); p->o = box(pages, 0, 0, S, S); fill(p->o, BG, 255, 0); lv_obj_add_flag(p->o, LV_OBJ_FLAG_CLICKABLE);
  if (still || !sp) pushed(NULL); else { lv_obj_set_x(p->o, S); anim(p->o, xcb, S, 0, 240, pushed); }
  return p;
}
static void gone(lv_anim_t *a) { lv_obj_delete_async(a->var); }
static void freed(lv_event_t *e) { free(lv_event_get_user_data(e)); }
void ui_back(void) {
  if (!screenOn) return;
  if (!lv_obj_has_flag(shade, LV_OBJ_FLAG_HIDDEN)) { shade_open(false); return; }
  if (sp < 1) return;
  lv_obj_t *o = st[sp--].o; lv_anim_delete(o, xcb); lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE); lv_obj_remove_flag(st[sp].o, LV_OBJ_FLAG_HIDDEN);
  if (st[sp].refresh) st[sp].refresh(&st[sp]); anim(o, xcb, lv_obj_get_x(o), S, 200, gone); chrome();
}

/* ---------- clock and battery ---------- */
#define LOW 15
typedef struct { lv_obj_t *o, *time, *bolt, *body, *fill, *tip, *pct; bool chip; } Stat;
static Stat stats[3]; static int batP = -1; static bool batC;
static void stat_gone(lv_event_t *e) { ((Stat *)lv_event_get_user_data(e))->o = NULL; }
static void stat_show(Stat *s) {
  if (!s->o) return; char b[16]; int h, m; uint32_t c = focus ? 0xffffff : batC ? 0x6fd08c : batP <= LOW ? 0xff7a6b : INK;
  if (s->time) { plat_clock(&h, &m); sprintf(b, "%02d:%02d", h, m); put(s->time, b); }
  sprintf(b, focus && batC ? "Charging %d%%" : focus && s->chip ? "Battery %d%%" : "%d%%", batP); put(s->pct, b); lv_obj_set_style_text_color(s->pct, HEX(s->chip || focus ? INK : DIM), 0);
  if (focus) { lv_obj_add_flag(s->body, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(s->bolt, LV_OBJ_FLAG_HIDDEN); } else { lv_obj_remove_flag(s->body, LV_OBJ_FLAG_HIDDEN); if (batC) lv_obj_remove_flag(s->bolt, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s->bolt, LV_OBJ_FLAG_HIDDEN); }
  uint32_t edge = !focus && batP <= LOW && !batC ? c : DIM; lv_obj_set_style_border_color(lv_obj_get_child(s->body, 0), HEX(edge), 0); lv_obj_set_style_bg_color(s->tip, HEX(edge), 0);
  lv_obj_set_width(s->fill, LV_MAX(3, batP * 20 / 100)); lv_obj_set_style_bg_color(s->fill, HEX(c), 0); lv_obj_set_style_text_color(s->bolt, HEX(c), 0);
  if (s->chip) { if (batP <= LOW && !batC && !toastHold) lv_obj_remove_flag(s->o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s->o, LV_OBJ_FLAG_HIDDEN); }   /* the player only speaks up when it matters */
}
static void stat_new(int slot, lv_obj_t *p, int y, const lv_font_t *f) {   /* f: clock size, NULL for the player's low battery note */
  Stat *s = &stats[slot]; s->chip = !f; s->o = box(p, 60, y, 240, f ? lv_font_get_line_height(f) : 28); lv_obj_set_flex_flow(s->o, LV_FLEX_FLOW_ROW); lv_obj_set_flex_align(s->o, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); lv_obj_set_style_pad_column(s->o, 7, 0);
  s->time = f ? text(s->o, f, INK, "") : NULL; if (f) lv_obj_set_style_pad_right(s->time, 5, 0);
  if (s->chip) { lv_obj_set_size(s->o, LV_SIZE_CONTENT, 28); lv_obj_set_style_pad_hor(s->o, 11, 0); lv_obj_align(s->o, LV_ALIGN_TOP_MID, 0, y); fill(s->o, 0x000000, focus ? 0 : 150, 14); }
  s->bolt = text(s->o, &i24, INK, IF_LIGHTNING); lv_obj_set_style_transform_scale(s->bolt, 190, 0); lv_obj_set_style_transform_pivot_x(s->bolt, 12, 0); lv_obj_set_style_transform_pivot_y(s->bolt, 12, 0); lv_obj_set_style_margin_hor(s->bolt, -4, 0);
  s->body = box(s->o, 0, 0, 30, 15); lv_obj_t *k = box(s->body, 0, 0, 26, 15); lv_obj_set_style_radius(k, 5, 0); lv_obj_set_style_border_width(k, 2, 0); lv_obj_set_style_border_color(k, HEX(DIM), 0); lv_obj_set_style_border_opa(k, 255, 0);
  s->fill = box(s->body, 3, 3, 20, 9); lv_obj_set_style_radius(s->fill, 2, 0); lv_obj_set_style_bg_opa(s->fill, 255, 0); s->tip = box(s->body, 27, 5, 2, 5); fill(s->tip, DIM, 255, 1);
  s->pct = text(s->o, &f18, DIM, ""); lv_obj_add_event_cb(s->o, stat_gone, LV_EVENT_DELETE, s); stat_show(s);
}

/* ---------- toast and ring ---------- */
static void toast(const char *ic, const char *s) {
  lv_label_set_text(toastIco, ic); lv_label_set_text(toastTxt, s); if (focus) lv_obj_add_flag(toastIco, LV_OBJ_FLAG_HIDDEN); else lv_obj_remove_flag(toastIco, LV_OBJ_FLAG_HIDDEN); lv_obj_set_style_bg_opa(toastBox, focus ? 255 : 215, 0); lv_obj_remove_flag(toastBox, LV_OBJ_FLAG_HIDDEN); lv_obj_update_layout(toastBox);
  lv_obj_set_x(toastBox, (S - lv_obj_get_width(toastBox)) / 2); toastHold = lv_tick_get() + 1300; stat_show(&stats[2]);
}
static void battery(void) {   /* notes at 15, 10 and 5 percent, and when the cable goes in */
  static int told = 100; static bool ready; bool c = false; int p = plat_battery(&c); char b[32]; if (!ready || p != batP || c != batC) {
    if (c && !batC && ready) { sprintf(b, "Charging, %d%%", p); toast(IF_LIGHTNING, b); }
    if (c || p > LOW) told = 100; else { int step = p <= 5 ? 5 : p <= 10 ? 10 : LOW; if (step < told) { told = step; sprintf(b, "Battery low, %d%%", p); toast(IB_BATTERY_LOW, b); } }
    batP = p; batC = c; ready = true; for (int i = 0; i < 3; i++) stat_show(&stats[i]);
  }
}
static void ring_show(void) {
  bool v = lv_tick_get() < ringHold; int t = cur(); int d = t >= 0 ? T[t].dur : 0;
  int val = v ? volume * 10 : d ? CLAMP((int)(posNow * 1000 / d), 0, 1000) : 0;
  lv_arc_set_value(ring, val); lv_obj_set_style_arc_color(ring, HEX(v || (sp >= 0 && st[sp].player) ? 0xffffff : accent), LV_PART_INDICATOR);
}

/* ---------- curved list: seven rows, reused while scrolling ---------- */
#define ROWS 7
#define RH 74
typedef struct { lv_obj_t *o, *cv, *ico, *a, *b; int i, w, x, op; bool pic; } Row;
typedef struct VL VL;
struct VL { lv_obj_t *o, *head; Row r[ROWS]; int n, top, arg; void (*bind)(VL *, Row *, int); void (*click)(VL *, int); const char *(*letter)(VL *, int); };
static void vl_place(VL *v) {
  int sy = lv_obj_get_scroll_y(v->o), f = (sy - v->top) / RH; if (sy < v->top) f = 0;
  for (int k = 0; k < ROWS; k++) {
    int i = f + k; Row *r = &v->r[i % ROWS];
    if (i >= v->n) { if (r->i != -1) { r->i = -1; lv_obj_add_flag(r->o, LV_OBJ_FLAG_HIDDEN); } continue; }
    if (r->i != i) { if (r->i < 0) lv_obj_remove_flag(r->o, LV_OBJ_FLAG_HIDDEN); r->i = i; lv_obj_set_y(r->o, v->top + i * RH); r->w = 0; v->bind(v, r, i); }
    int yc = v->top + i * RH + RH / 2 - sy - S / 2, ay = LV_MIN(LV_ABS(yc) + 14, 168);
    if (focus) {
      int q = LV_MAX(150, 2 * (int)sqrtf(172 * 172 - LV_MIN(ay + 6, 160) * LV_MIN(ay + 6, 160)) - 14) & ~7;
      if (q != r->w) { r->w = q; lv_obj_set_width(r->a, q); lv_obj_set_width(r->b, q); lv_obj_set_x(r->a, (S - q) / 2); lv_obj_set_x(r->b, (S - q) / 2); }
      int o = CLAMP(255 - (LV_ABS(yc) - 60) * 180 / 90, 80, 255) & ~7; if (o != r->op) { r->op = o; lv_obj_set_style_text_opa(r->a, o, 0); lv_obj_set_style_text_opa(r->b, o * 7 / 8, 0); } continue;
    }
    int in = CLAMP(S / 2 - (int)sqrtf(170 * 170 - ay * ay), 10, 120), x = in + 8; if (r->x != x) { r->x = x; lv_obj_set_x(r->cv, x); lv_obj_set_x(r->ico, x); lv_obj_set_x(r->a, x + 70); lv_obj_set_x(r->b, x + 70); }
    int w = LV_MAX(60, S - 2 * in - 82); if (LV_ABS(w - r->w) > 5) { r->w = w; lv_obj_set_width(r->a, w); lv_obj_set_width(r->b, w); }
    int op = LV_ABS(yc) < 90 ? 255 : LV_ABS(yc) > 150 ? 110 : 255 - (LV_ABS(yc) - 90) * 145 / 60; op &= ~15; op |= 15;
    if (op != r->op) { r->op = op; lv_obj_set_style_text_opa(r->a, op, 0); lv_obj_set_style_text_opa(r->b, op, 0); }
  }
}
static void vl_scroll(lv_event_t *e) { vl_place(lv_event_get_user_data(e)); }
static void vl_click(lv_event_t *e) { VL *v = lv_event_get_user_data(e); lv_obj_t *o = lv_event_get_current_target(e); for (int k = 0; k < ROWS; k++) if (v->r[k].o == o && v->r[k].i >= 0) { v->click(v, v->r[k].i); return; } }
static void vl_wheel(Page *p, int d) { VL *v = p->d; lv_obj_scroll_by_bounded(v->o, 0, -d * 110, LV_ANIM_ON); }
static void vl_rebind(VL *v) { for (int k = 0; k < ROWS; k++) if (v->r[k].i >= 0) v->bind(v, &v->r[k], v->r[k].i); lv_obj_invalidate(v->o); }
static void vl_refresh(Page *p) { vl_rebind(p->d); }
static void rim(lv_event_t *e) {   /* drag along the right rim to jump through long lists */
  VL *v = lv_event_get_user_data(e); lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) { lv_obj_add_flag(rimLetter, LV_OBJ_FLAG_HIDDEN); return; }
  lv_point_t p; lv_indev_get_point(lv_indev_active(), &p); int i = CLAMP((p.y - 75) * v->n / 210, 0, v->n - 1);
  lv_obj_scroll_to_y(v->o, v->top + i * RH - S / 2 + RH / 2, LV_ANIM_OFF); lv_label_set_text(lv_obj_get_child(rimLetter, 0), v->letter(v, i)); lv_obj_remove_flag(rimLetter, LV_OBJ_FLAG_HIDDEN);
}
static VL *vlist(const char *title, int n, int top, void (*bind)(VL *, Row *, int), void (*click)(VL *, int), int arg) {
  Page *p = push(false); VL *v = calloc(1, sizeof *v); p->d = v; p->wheel = vl_wheel; p->refresh = vl_refresh;
  v->n = n; v->top = top; v->bind = bind; v->click = click; v->arg = arg;
  v->o = box(p->o, 0, 0, S, S); lv_obj_add_flag(v->o, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(v->o, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_scroll_dir(v->o, LV_DIR_VER); lv_obj_set_scrollbar_mode(v->o, LV_SCROLLBAR_MODE_OFF);
  lv_obj_add_event_cb(v->o, freed, LV_EVENT_DELETE, v);
  v->head = box(v->o, 0, 0, S, top); if (title) textC(v->head, &f28, INK, 36, 230, title);
  box(v->o, 0, top + n * RH + 100, 1, 1);
  for (int k = 0; k < ROWS; k++) {
    Row *r = &v->r[k]; r->i = -2; r->o = box(v->o, 0, 0, S, RH); lv_obj_add_flag(r->o, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_style_bg_color(r->o, HEX(0xffffff), 0); lv_obj_set_style_bg_opa(r->o, 18, LV_STATE_PRESSED);
    r->cv = cover(r->o, 0, 9, C_THUMB, 10); r->ico = box(r->o, 0, 9, 56, 56); fill(r->ico, CARD, 255, 28); lv_obj_center(text(r->ico, &i24, INK, ""));
    r->a = text(r->o, &f22, INK, ""); r->b = text(r->o, &f18, DIM, ""); lv_label_set_long_mode(r->a, LV_LABEL_LONG_DOT); lv_label_set_long_mode(r->b, LV_LABEL_LONG_DOT);
    lv_obj_set_height(r->a, lv_font_get_line_height(&f22)); lv_obj_set_height(r->b, lv_font_get_line_height(&f18)); lv_obj_set_y(r->a, 11); lv_obj_set_y(r->b, 39);
    if (focus) { lv_obj_set_style_text_font(r->a, &f28, 0); lv_obj_set_height(r->a, lv_font_get_line_height(&f28)); lv_obj_set_style_text_align(r->a, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_style_text_align(r->b, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_y(r->b, 43); }
    lv_obj_add_event_cb(r->o, vl_click, LV_EVENT_CLICKED, v);
  }
  for (int k = 0; k < ROWS; k++) { v->r[k].i = -2; }
  lv_obj_t *sh = box(p->o, 0, 266, S, 94); lv_obj_set_style_bg_color(sh, HEX(BG), 0); lv_obj_set_style_bg_opa(sh, 255, 0); lv_obj_set_style_bg_grad_color(sh, HEX(BG), 0); lv_obj_set_style_bg_grad_dir(sh, LV_GRAD_DIR_VER, 0); lv_obj_set_style_bg_main_opa(sh, 0, 0); lv_obj_set_style_bg_grad_opa(sh, 255, 0); lv_obj_set_style_bg_grad_stop(sh, 120, 0);   /* rows fade out before the small cover */
  lv_obj_add_event_cb(v->o, vl_scroll, LV_EVENT_SCROLL, v); vl_place(v); return v;
}
static void vl_rim(VL *v, const char *(*letter)(VL *, int)) {
  if (v->n < 25) return; v->letter = letter; lv_obj_t *z = box(st[sp].o, 322, 70, 38, 220); lv_obj_add_flag(z, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(z, rim, LV_EVENT_PRESSED, v); lv_obj_add_event_cb(z, rim, LV_EVENT_PRESSING, v); lv_obj_add_event_cb(z, rim, LV_EVENT_RELEASED, v); lv_obj_add_event_cb(z, rim, LV_EVENT_PRESS_LOST, v);
  for (int i = -2; i <= 2; i++) { lv_obj_t *d = box(z, 24 - i * i, 108 + i * 13, 4, 4); fill(d, DIM, 160, 2); }
}
/* g >= 0 shows a cover, otherwise the icon */
static void row(Row *r, int g, const char *ic, uint32_t tone, const char *a, const char *b, bool on) {
  if (focus) { lv_obj_add_flag(r->cv, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(r->ico, LV_OBJ_FLAG_HIDDEN); put(r->a, a); put(r->b, !on ? b : strcmp(ic, IB_CHECK) ? "Playing" : "Selected"); lv_obj_set_y(r->a, b[0] || on ? 8 : 20); return; }
  if (g >= 0) { lv_obj_remove_flag(r->cv, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(r->ico, LV_OBJ_FLAG_HIDDEN); setcover(r->cv, g, C_THUMB); }
  else { lv_obj_add_flag(r->cv, LV_OBJ_FLAG_HIDDEN); lv_obj_remove_flag(r->ico, LV_OBJ_FLAG_HIDDEN); lv_obj_t *l = lv_obj_get_child(r->ico, 0); lv_obj_set_style_text_font(l, (unsigned char)ic[0] >= 0xE0 ? &i24 : &f22, 0); lv_label_set_text(l, ic); lv_obj_set_style_text_color(l, HEX(on ? accent : tone), 0); }
  put(r->a, a); put(r->b, b); lv_obj_set_y(r->a, b[0] ? 11 : 24); lv_obj_set_style_text_color(r->a, HEX(on ? accent : INK), 0);
}
static const char *first(const char *s) {   /* first letter, umlauts and accents included */
  static char b[5]; int n = (*s & 0x80) == 0 ? 1 : (*s & 0xE0) == 0xC0 ? 2 : 3; memcpy(b, s, n); b[n] = 0; if (n == 1 && *b >= 'a' && *b <= 'z') *b -= 32; if (n == 1 && *b >= '0' && *b <= '9') *b = '#', b[1] = 0; return b;
}

/* ---------- group page: album, show, book, playlist ---------- */
static void grp_bind(VL *v, Row *r, int i) {
  Group *g = &G[v->arg]; int id = g->tr[i]; Track *t = &T[id]; char a[8], b[64], x[24]; bool on = cur() == id;
  if (g->kind == K_LIST) { row(r, t->g, "", INK, t->title, t->artist, on); return; }
  if (g->kind == K_MUSIC) { sprintf(a, "%d", i + 1); row(r, -1, on ? IB_SPEAKER_HIGH : a, DIM, t->title, clockfmt(b, t->dur), on); return; }
  int p = on ? (int)posNow : t->pos;
  if (t->done && !on) strcpy(b, "Played"); else if (p > 15) sprintf(b, "%s left", longfmt(x, t->dur - p)); else longfmt(b, t->dur);
  if (t->done && !on) row(r, -1, IB_CHECK, DIM, t->title, b, on);
  else if (g->kind == K_BOOK) { sprintf(a, "%d", i + 1); row(r, -1, on ? IB_SPEAKER_HIGH : a, p > 15 ? accent : DIM, t->title, b, on); }
  else row(r, -1, on ? IB_SPEAKER_HIGH : IB_MICROPHONE, p > 15 ? accent : DIM, t->title, b, on);
}
static void grp_click(VL *v, int i) { Group *g = &G[v->arg]; if (cur() != g->tr[i]) q_play(g->tr, g->n, i); else if (!playing) q_toggle(); np_open(); }
static int resume_ix(Group *g) { for (int i = 0; i < g->n; i++) if (T[g->tr[i]].pos > 15) return i; for (int i = 0; i < g->n; i++) if (!T[g->tr[i]].done) return i; return 0; }
static void grp_play(lv_event_t *e) { VL *v = lv_event_get_user_data(e); Group *g = &G[v->arg]; q_play(g->tr, g->n, g->kind == K_BOOK || g->kind == K_PODCAST ? resume_ix(g) : 0); np_open(); }
static void grp_shuf(lv_event_t *e) { VL *v = lv_event_get_user_data(e); q_shuffle_play(G[v->arg].tr, G[v->arg].n); np_open(); }
static void grp_ready(Page *p) { lv_obj_invalidate(p->o); }
static void open_group(int gi) {
  Group *g = &G[gi]; VL *v = vlist(NULL, g->n, 254, grp_bind, grp_click, gi); char b[96], x[24]; int d = 0; for (int i = 0; i < g->n; i++) d += T[g->tr[i]].dur; (void)grp_ready;
  if (!focus) {
  lv_obj_t *w = box(v->head, 0, 0, S, 134); lv_obj_t *c = cover(w, 0, -90, C_FULL, 0); setcover(c, gi, C_FULL);
  lv_obj_t *sh = box(v->head, 0, 0, S, 134); fill(sh, BG, 255, 0); lv_obj_set_style_bg_grad_color(sh, HEX(BG), 0); lv_obj_set_style_bg_grad_dir(sh, LV_GRAD_DIR_VER, 0); lv_obj_set_style_bg_main_opa(sh, 30, 0); lv_obj_set_style_bg_grad_opa(sh, 255, 0);
  }
  textC(v->head, &f28, INK, focus ? 88 : 116, 280, g->name);
  if (g->kind == K_MUSIC) { if (g->year) sprintf(b, "%.60s, %d", g->sub, g->year); else sprintf(b, "%.80s", g->sub); } else if (g->kind == K_LIST) sprintf(b, "%d songs, %s", g->n, longfmt(x, d)); else if (g->kind == K_PODCAST) sprintf(b, "%d episodes", g->n); else sprintf(b, "%.70s", g->sub);
  textC(v->head, &f18, DIM, focus ? 126 : 150, 290, b);
  bool lf = g->kind == K_BOOK || g->kind == K_PODCAST; int pw = lf ? 190 : 150;
  lv_obj_t *pl = box(v->head, lf ? 85 : 62, 184, pw, 54); fill(pl, INK, 255, 27); lv_obj_add_flag(pl, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_style_bg_opa(pl, 200, LV_STATE_PRESSED); lv_obj_add_event_cb(pl, grp_play, LV_EVENT_CLICKED, v);
  bool started = false; if (lf) for (int i = 0; i < g->n; i++) started |= T[g->tr[i]].pos > 15 || T[g->tr[i]].done;
  lv_obj_t *l = text(pl, &i24, BG, IF_PLAY); lv_obj_align(l, LV_ALIGN_LEFT_MID, lf ? 34 : 32, 0); l = text(pl, &f22, BG, started ? "Continue" : "Play"); lv_obj_align(l, LV_ALIGN_LEFT_MID, lf ? 66 : 64, 0);
  if (focus) { lv_obj_add_flag(lv_obj_get_child(pl, 0), LV_OBJ_FLAG_HIDDEN); lv_obj_center(l); if (!lf) { lv_obj_set_width(pl, 112); lv_obj_t *s = iconbtn(v->head, 245, 211, 54, &f22, "Shuffle", grp_shuf, v); lv_obj_set_size(s, 122, 54); lv_obj_set_x(s, 184); lv_obj_set_style_border_width(s, 2, 0); lv_obj_set_style_border_color(s, HEX(0x5a5a5a), 0); } }
  else if (!lf) { lv_obj_t *s = iconbtn(v->head, 262, 211, 54, &i24, IB_SHUFFLE, grp_shuf, v); lv_obj_set_style_bg_color(s, HEX(CARD), 0); lv_obj_set_style_bg_opa(s, 255, 0); }
  chrome();
}

/* ---------- albums: flip through the covers ---------- */
typedef struct { lv_obj_t *img, *a, *b; uint32_t *px; lv_image_dsc_t dsc; int *ids, n; float p, v, goal; bool drag, moved, dirty; int ly, sx, sy0; uint32_t lt; int shown; lv_timer_t *tm; } Dig;
#define DH 242
static Dig *digNow;
static void blit(uint32_t *d, int cx, int bot, int size, int shade_, int alpha, const uint32_t *s) {
  int x0 = cx - size / 2, y0 = bot - size, step = (208 << 16) / size; const int R = 14;
  for (int y = 0; y < size; y++) {
    int yy = y0 + y; if (yy < 0) continue; if (yy >= DH) break;
    int in = 0, e = LV_MIN(y, size - 1 - y); if (e < R) in = R - (int)sqrtf(R * R - (R - e - .5f) * (R - e - .5f));
    int fy = y * step, v0 = fy >> 16, wy = fy >> 8 & 255, v1 = LV_MIN(v0 + 1, 207); const uint32_t *r0 = s ? s + v0 * 208 : NULL, *r1 = s ? s + v1 * 208 : NULL;
    uint32_t *o = d + yy * S + x0;
    for (int x = in; x < size - in; x++) {
      if (x0 + x < 0 || x0 + x >= S) continue; int r, g, b;
      if (s) {
        int fx = x * step, u0 = fx >> 16, wx = fx >> 8 & 255, u1 = LV_MIN(u0 + 1, 207); uint32_t a = r0[u0], c = r0[u1], m = r1[u0], n = r1[u1];
#define L(k) (((int)(a >> k & 255) * (256 - wx) + (int)(c >> k & 255) * wx) * (256 - wy) + ((int)(m >> k & 255) * (256 - wx) + (int)(n >> k & 255) * wx) * wy) >> 16
        r = L(16); g = L(8); b = L(0);
      } else r = 42, g = 44, b = 50;
      r = r * shade_ >> 8; g = g * shade_ >> 8; b = b * shade_ >> 8;
      if (alpha < 256) { uint32_t q = o[x]; r = (r * alpha + (int)(q >> 16 & 255) * (256 - alpha)) >> 8; g = (g * alpha + (int)(q >> 8 & 255) * (256 - alpha)) >> 8; b = (b * alpha + (int)(q & 255) * (256 - alpha)) >> 8; }
      o[x] = 0xff000000u | r << 16 | g << 8 | b;
    }
  }
}
static void dig_draw(Dig *d) {
  for (int i = 0; i < S * DH; i++) d->px[i] = 0xff000000u | BG;
  int base = (int)floorf(d->p);
  for (int k = 3; k >= -1; k--) {
    int i = base + k + 1; if (i < 0 || i >= d->n) continue; float z = i - d->p; if (z > 2.99f || z <= -1) continue;
    int c = cov(d->ids[i], C_MID); const uint32_t *s = c < 0 ? NULL : C[c].px;
    if (z >= 0) { float sc = 1 - z * .13f; int size = (int)(196 * sc); blit(d->px, 180, 236 - (int)(z * 46 - z * z * 4), size, (int)(256 * (1 - z * .3f)), z > 2 ? (int)(256 * (3 - z)) : 256, s); }
    else blit(d->px, 180, 236 + (int)(-z * 230), 196 + (int)(-z * 30), 256, (int)(256 * LV_MIN(1.f, (1 + z) * 1.6f)), s);
  }
  int n = CLAMP((int)lroundf(d->p), 0, d->n - 1); if (n != d->shown && d->n) { d->shown = n; Group *g = &G[d->ids[n]]; lv_label_set_text(d->a, g->name); lv_label_set_text(d->b, g->sub); }
  if (d->n) for (int k = 4; k < 6; k++) if (n + k < d->n) cov(d->ids[n + k], C_MID);   /* ask ahead */
  lv_obj_invalidate(d->img);
}
static void dig_tick(lv_timer_t *t) {
  Dig *d = lv_timer_get_user_data(t); if (lv_obj_has_flag(lv_obj_get_parent(d->img), LV_OBJ_FLAG_HIDDEN)) return;
  if (!d->drag && d->p != d->goal) { d->p += (d->goal - d->p) * .22f; if (fabsf(d->p - d->goal) < .004f) d->p = d->goal; d->dirty = true; }
  if (d->dirty) { d->dirty = false; dig_draw(d); }
}
static void dig_ev(lv_event_t *e) {
  Dig *d = lv_event_get_user_data(e); lv_event_code_t c = lv_event_get_code(e); lv_point_t p; lv_indev_get_point(lv_indev_active(), &p);
  if (c == LV_EVENT_PRESSED) { d->drag = true; d->moved = false; d->ly = d->sy0 = p.y; d->sx = p.x; d->v = 0; d->lt = lv_tick_get(); }
  else if (c == LV_EVENT_PRESSING) {
    if (!d->moved && LV_ABS(p.y - d->sy0) < 8) return; d->moved = true; uint32_t n = lv_tick_get(); int dt = LV_MAX(1, (int)(n - d->lt)); float dv = (p.y - d->ly) / 105.f;
    d->p = CLAMP(d->p + dv, -.35f, d->n - .65f); if (dv != 0 || dt > 60) d->v = d->v * .5f + dv / dt * .5f; d->ly = p.y; d->lt = n; d->dirty = true;
  } else {
    d->drag = false; if (!d->moved && c == LV_EVENT_RELEASED) { if (d->n && p.y > 40) open_group(d->ids[CLAMP((int)lroundf(d->p), 0, d->n - 1)]); return; }
    float g = roundf(d->p + d->v * 240); if (g == roundf(d->p) && fabsf(d->v) > .0012f) g += d->v > 0 ? 1 : -1; d->goal = CLAMP(g, 0, d->n - 1);
  }
}
static void dig_wheel(Page *p, int dir) { Dig *d = p->d; d->goal = CLAMP(roundf(d->goal) + dir, 0, d->n - 1); }
static void dig_ready(Page *p) { ((Dig *)p->d)->dirty = true; }
static void dig_free(lv_event_t *e) { Dig *d = lv_event_get_user_data(e); lv_timer_delete(d->tm); free(d->px); free(d->ids); free(d); }
static void open_dig(void) {
  Page *p = push(false); Dig *d = calloc(1, sizeof *d); p->d = d; p->wheel = dig_wheel; p->ready = dig_ready; d->shown = -1; d->n = nAlbums; d->ids = malloc(sizeof(int) * (nAlbums + 1)); memcpy(d->ids, albums, sizeof(int) * nAlbums);
  int t = cur(); if (t >= 0) for (int i = 0; i < d->n; i++) if (d->ids[i] == T[t].g) d->p = d->goal = i;
  d->px = malloc(S * DH * 4); d->dsc.header = (lv_image_header_t){ .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_XRGB8888, .w = S, .h = DH, .stride = S * 4 }; d->dsc.data = (uint8_t *)d->px; d->dsc.data_size = S * DH * 4;
  d->img = lv_image_create(p->o); lv_image_set_src(d->img, &d->dsc); lv_obj_set_pos(d->img, 0, 0);
  d->a = textC(p->o, &f22, INK, 243, 270, ""); d->b = textC(p->o, &f18, DIM, 270, 240, "");
  dig_draw(d); d->tm = lv_timer_create(dig_tick, 16, d);
  lv_obj_add_event_cb(p->o, dig_ev, LV_EVENT_PRESSED, d); lv_obj_add_event_cb(p->o, dig_ev, LV_EVENT_PRESSING, d); lv_obj_add_event_cb(p->o, dig_ev, LV_EVENT_RELEASED, d); lv_obj_add_event_cb(p->o, dig_ev, LV_EVENT_PRESS_LOST, d); lv_obj_add_event_cb(p->o, dig_free, LV_EVENT_DELETE, d); chrome();
}

/* ---------- library lists ---------- */
static void songs_bind(VL *v, Row *r, int i) { Track *t = &T[songs[i]]; (void)v; row(r, t->g, "", INK, t->title, t->artist, cur() == songs[i]); }
static void songs_click(VL *v, int i) { (void)v; q_play(songs, nSongs, i); np_open(); }
static const char *songs_l(VL *v, int i) { (void)v; return first(T[songs[i]].title); }
static void aalb_bind(VL *v, Row *r, int i) { Group *g = &G[albums[A[v->arg].first + i]]; char b[40]; if (g->year) sprintf(b, "%d, %d songs", g->year, g->n); else sprintf(b, "%d songs", g->n); int t = cur(); row(r, albums[A[v->arg].first + i], "", INK, g->name, b, t >= 0 && T[t].g == albums[A[v->arg].first + i]); }
static void aalb_click(VL *v, int i) { open_group(albums[A[v->arg].first + i]); }
static void art_bind(VL *v, Row *r, int i) { char b[32]; (void)v; sprintf(b, A[i].n == 1 ? "%d album" : "%d albums", A[i].n); int t = cur(); row(r, albums[A[i].first], "", INK, A[i].name, b, t >= 0 && T[t].kind == K_MUSIC && !strcasecmp(T[t].artist, A[i].name)); }
static void art_click(VL *v, int i) { (void)v; if (A[i].n == 1) open_group(albums[A[i].first]); else { vlist(A[i].name, A[i].n, 84, aalb_bind, aalb_click, i); chrome(); } }
static const char *art_l(VL *v, int i) { (void)v; return first(A[i].name); }
static void many_bind(VL *v, Row *r, int i) {   /* shows, books, playlists */
  int gi = (v->arg == K_PODCAST ? shows : v->arg == K_BOOK ? books : lists)[i]; Group *g = &G[gi]; char b[96], x[24]; int left = 0, open = 0;
  for (int k = 0; k < g->n; k++) { Track *t = &T[g->tr[k]]; if (!t->done) open++, left += t->dur - t->pos; }
  if (g->kind == K_LIST) sprintf(b, "%d songs", g->n); else if (g->kind == K_PODCAST) sprintf(b, open ? "%d unplayed" : "All played", open); else sprintf(b, "%s left", longfmt(x, left));
  int t = cur(); row(r, gi, "", INK, g->name, b, g->kind != K_LIST && t >= 0 && T[t].g == gi);
}
static void many_click(VL *v, int i) { open_group((v->arg == K_PODCAST ? shows : v->arg == K_BOOK ? books : lists)[i]); }
static void qalb_bind(VL *v, Row *r, int i) { (void)v; Group *g = &G[albums[i]]; int t = cur(); row(r, albums[i], "", INK, g->name, g->sub, t >= 0 && T[t].g == albums[i]); }
static void qalb_click(VL *v, int i) { (void)v; open_group(albums[i]); }
static const char *qalb_l(VL *v, int i) { (void)v; return first(G[albums[i]].sub); }
static void music_bind(VL *v, Row *r, int i) {
  char b[40]; (void)v; static const char *N[] = { "Albums", "Artists", "Songs", "Shuffle all" }, *I[] = { IB_VINYL_RECORD, IB_USER, IB_MUSIC_NOTES, IB_SHUFFLE };
  if (i == 0) sprintf(b, "%d", nAlbums); else if (i == 3) strcpy(b, "Surprise me"); else sprintf(b, "%d", i == 1 ? nA : nSongs); row(r, -1, I[i], accent, N[i], b, false);
}
static void music_click(VL *v, int i) {
  (void)v; if (i == 0 && focus) { VL *l = vlist("Albums", nAlbums, 84, qalb_bind, qalb_click, 0); vl_rim(l, qalb_l); chrome(); } else if (i == 0) open_dig(); else if (i == 1) { VL *l = vlist("Artists", nA, 84, art_bind, art_click, 0); vl_rim(l, art_l); chrome(); }
  else if (i == 2) { VL *l = vlist("Songs", nSongs, 84, songs_bind, songs_click, 0); vl_rim(l, songs_l); chrome(); } else { q_shuffle_play(songs, nSongs); np_open(); }
}

/* ---------- settings ---------- */
static const int SLEEP[] = { 0, 15, 30, 45, 60 };
static void sleep_next(void) {
  int i = 0; while (i < 4 && SLEEP[i] != sleepMin) i++; sleepMin = SLEEP[(i + 1) % 5]; sleepAt = lv_tick_get() + sleepMin * 60000u;
  char b[32]; if (sleepMin) sprintf(b, "%d min", sleepMin); else strcpy(b, "Off"); if (focus) { char q[40]; sprintf(q, "Sleep: %s", b); toast(IB_MOON, q); } else toast(IB_MOON, b);
}
static void eq_bind(VL *v, Row *r, int i) { (void)v; row(r, -1, i == eqPreset ? IB_CHECK : IB_EQUALIZER, DIM, EQ[i], "", i == eqPreset); }
static void eq_click(VL *v, int i) { eqPreset = i; plat_eq(i); vl_rebind(v); }
static void about_bind(VL *v, Row *r, int i) {
  char b[48]; (void)v; if (i == 0) row(r, -1, IB_DISC, DIM, "Spindle", "Prototype 0.5", false);
  else { sprintf(b, "%d songs, %d albums", nSongs, nAlbums); if (i == 1) row(r, -1, IB_MUSIC_NOTES, DIM, "On the card", b, false); else row(r, -1, IB_INFO, DIM, "Drawn with", "LVGL 9.6", false); }
}
static void about_click(VL *v, int i) { (void)v; (void)i; }
static void set_bind(VL *v, Row *r, int i) {
  char b[32]; (void)v;
  if (i == 0) row(r, -1, IB_EQUALIZER, accent, "Equalizer", EQ[eqPreset], false);
  else if (i == 1) row(r, -1, IB_TEXT_AA, focus ? accent : DIM, "Focus mode", focus ? "On, words only" : "Off", false);
  else if (i == 2) row(r, -1, IB_WAVES, motion ? accent : DIM, focus ? "Movement" : "Moving colours", motion ? "On" : "Off", false);
  else if (i == 3) { if (sleepMin) sprintf(b, "%d min", sleepMin); else strcpy(b, "Off"); row(r, -1, IB_MOON, sleepMin ? accent : DIM, "Sleep timer", b, false); }
  else row(r, -1, IB_INFO, DIM, "About", "", false);
}
static void set_click(VL *v, int i) {
  if (i == 0) { vlist("Equalizer", nEQ, 84, eq_bind, eq_click, 0); chrome(); } else if (i == 1) set_focus(!focus); else if (i == 2) { motion = !motion; vl_rebind(v); } else if (i == 3) { sleep_next(); vl_rebind(v); } else { vlist("About", 3, 84, about_bind, about_click, 0); chrome(); }
}
static void open_settings(void) { vlist("Settings", 5, 84, set_bind, set_click, 0); chrome(); }

/* ---------- home ---------- */
static void home_bind(VL *v, Row *r, int i) {
  char b[48]; (void)v; static const char *N[] = { "Music", "Podcasts", "Audiobooks", "Playlists", "Settings" }, *I[] = { IB_VINYL_RECORD, IB_MICROPHONE, IB_BOOK_OPEN_TEXT, IB_PLAYLIST, IB_GEAR_SIX };
  const uint32_t TONE[] = { 0x8a97ff, 0xf08fb8, 0xf0b46a, 0x6fd0c4, DIM };
  int n[] = { nAlbums, nShows, nBooks, nLists }; static const char *one[] = { "album", "show", "book", "playlist" };
  if (i < 4) sprintf(b, "%d %s%s", n[i], one[i], n[i] == 1 ? "" : "s"); else sprintf(b, "%s", EQ[eqPreset]); row(r, -1, I[i], TONE[i], N[i], b, false);
}
static void home_click(VL *v, int i) {
  (void)v;
  if (i == 0) { vlist("Music", 4, 84, music_bind, music_click, 0); chrome(); } else if (i == 4) open_settings();
  else { int n[] = { 0, nShows, nBooks, nLists }, k[] = { 0, K_PODCAST, K_BOOK, K_LIST }; static const char *N[] = { "", "Podcasts", "Audiobooks", "Playlists" };
    if (!n[i]) { static const char *E[] = { "", "No podcasts yet", "No audiobooks yet", "No playlists yet" }; toast(IB_INFO, E[i]); return; } vlist(N[i], n[i], 84, many_bind, many_click, k[i]); chrome(); }
}

/* ---------- up next ---------- */
static lv_obj_t *uShuf, *uRep, *uHeart;
static void word(lv_obj_t *b, const char *s, bool on) {   /* focus button: filled when on, outlined when off */
  lv_obj_t *l = lv_obj_get_child(b, 0); lv_obj_set_style_text_font(l, &f18, 0); setIcon(b, s, on ? 0x000000 : 0xffffff); lv_obj_set_style_bg_color(b, HEX(on ? 0xffffff : 0x000000), 0); lv_obj_set_style_bg_opa(b, 255, 0);
  lv_obj_set_style_border_width(b, 2, 0); lv_obj_set_style_border_color(b, HEX(on ? 0xffffff : 0x5a5a5a), 0);
}
static void up_icons(void) {
  int t = cur(); if (t < 0) return; bool lf = T[t].kind != K_MUSIC; static char b[12];
  if (focus) {
    if (lf) sprintf(b, "%gx", SPEED[speedIx]); word(uShuf, lf ? b : "Shuffle", lf ? speedIx != 1 : shuffleOn); word(uRep, lf ? "Sleep" : repeatMode == 2 ? "One" : "Repeat", lf ? sleepMin > 0 : repeatMode > 0); word(uHeart, T[t].liked ? "Liked" : "Like", T[t].liked); return;
  }
  if (lf) { sprintf(b, "%gx", SPEED[speedIx]); lv_obj_set_style_text_font(lv_obj_get_child(uShuf, 0), &f22, 0); setIcon(uShuf, b, INK); setIcon(uRep, IB_MOON, sleepMin ? accent : INK); }
  else { setIcon(uShuf, IB_SHUFFLE, shuffleOn ? accent : INK); setIcon(uRep, IB_REPEAT, repeatMode ? accent : INK); }
  setIcon(uHeart, T[t].liked ? IF_HEART : IB_HEART, T[t].liked ? accent : INK);
}
static void up_bind(VL *v, Row *r, int i) { Track *t = &T[Q[(v->arg + i) % nQ]]; char b[24]; row(r, t->g, "", INK, t->title, t->kind == K_MUSIC ? t->artist : longfmt(b, t->dur), false); }
static void up_click(VL *v, int i) { int k = v->arg + i; ui_back(); q_jump(k); }
static void up_replace(void);
static void up_btn(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e), t = cur(); if (t < 0) return; bool lf = T[t].kind != K_MUSIC; char b[24];
  if (k == 0 && lf) { speedIx = (speedIx + 1) % 6; plat_speed(SPEED[speedIx]); sprintf(b, "%gx speed", SPEED[speedIx]); toast(IB_GAUGE, b); }
  else if (k == 0) { q_shuffle(); toast(IB_SHUFFLE, shuffleOn ? "Shuffle on" : "Shuffle off"); up_replace(); return; }
  else if (k == 1 && lf) sleep_next(); else if (k == 1) { repeatMode = (repeatMode + 1) % 3; toast(IB_REPEAT, repeatMode == 0 ? "Repeat off" : repeatMode == 1 ? "Repeat all" : "Repeat song"); }
  else { T[t].liked = !T[t].liked; plat_like(t, T[t].liked); } up_icons();
}
static void up_head(VL *v) {
  uShuf = iconbtn(v->head, 100, 112, 60, &i24, IB_SHUFFLE, up_btn, (void *)0); uRep = iconbtn(v->head, 180, 112, 60, &i24, IB_REPEAT, up_btn, (void *)1); uHeart = iconbtn(v->head, 260, 112, 60, &i24, IB_HEART, up_btn, (void *)2);
  lv_obj_t *a[] = { uShuf, uRep, uHeart }; for (int i = 0; i < 3; i++) { lv_obj_set_style_bg_color(a[i], HEX(CARD), 0); lv_obj_set_style_bg_opa(a[i], 255, 0); }
  if (focus) for (int i = 0; i < 3; i++) { lv_obj_set_size(a[i], 88, 48); lv_obj_set_pos(a[i], 40 + i * 96, 86); }
  if (!v->n) textC(v->head, &f18, DIM, 190, 240, "Nothing after this one"); up_icons();
}
static void open_up(void) { int n = nQ - qi - 1; VL *v = vlist("Up next", LV_MAX(n, 0), n > 0 ? 156 : 240, up_bind, up_click, qi + 1); up_head(v); chrome(); }
static void up_replace(void) { lv_obj_t *o = st[sp--].o; open_up(); lv_anim_delete(st[sp].o, xcb); lv_obj_set_x(st[sp].o, 0); pushed(NULL); lv_obj_delete_async(o); }

/* ---------- now playing ---------- */
static struct {
  lv_obj_t *img, *t, *a, *play, *prev, *next, *time, *scrub, *ctl, *heart; uint32_t *px, *from; lv_image_dsc_t dsc; bool open; int fade, over, goal, g; int c[2][3], want[2][3];
  float ph, lev; lv_obj_t *words, *wave; uint32_t *wpx; lv_image_dsc_t wd; float amp; bool full; int gs, sx, sy, r0; double la, sp0; uint32_t tap;
} N;
static uint8_t *vig, mask[S];
static void palette(const uint32_t *px, int out[2][3]) {   /* the two leading colours of a cover, deep enough for white text */
  static float w[4096]; static int s[4096][3], n[4096]; memset(w, 0, sizeof w); memset(s, 0, sizeof s); memset(n, 0, sizeof n);
  for (int y = 0; y < S; y += 4) for (int x = 0; x < S; x += 4) { uint32_t p = px[y * S + x]; int r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255, k = (r >> 4) << 8 | (g >> 4) << 4 | b >> 4; int mx = LV_MAX3(r, g, b), mn = LV_MIN3(r, g, b); w[k] += 1 + 5.f * (mx - mn) / 255; s[k][0] += r; s[k][1] += g; s[k][2] += b; n[k]++; }
  int a = 0; for (int i = 1; i < 4096; i++) if (w[i] > w[a]) a = i; float best = -1; int b = a;
  for (int i = 0; i < 4096; i++) if (n[i]) { float d = 0; for (int k = 0; k < 3; k++) { float q = (float)s[i][k] / n[i] - (float)s[a][k] / n[a]; d += q * q; } float v = w[i] * LV_MIN(sqrtf(d), 160); if (v > best) best = v, b = i; }
  int id[2] = { a, b };
  for (int q = 0; q < 2; q++) { float c[3], l; for (int k = 0; k < 3; k++) c[k] = (float)s[id[q]][k] / n[id[q]]; l = .3f * c[0] + .59f * c[1] + .11f * c[2]; float cap = q ? 74 : 50, m = l > cap ? cap / l : 1; if (m < 1 && c[0] >= c[1] && c[1] > c[2]) c[1] *= powf(m, .38f);   /* yellow turns to rust, not to olive */
    for (int k = 0; k < 3; k++) out[q][k] = (int)LV_MAX(c[k] * m, 14); }
  for (int k = 0; k < 3; k++) out[1][k] = (out[1][k] * 7 + out[0][k] * 3) / 10;
  float c[3], l; int u = .3f * s[a][0] / n[a] + .59f * s[a][1] / n[a] > .3f * s[b][0] / n[b] + .59f * s[b][1] / n[b] ? a : b; for (int k = 0; k < 3; k++) c[k] = (float)s[u][k] / n[u];
  for (int i = 0; i < 40; i++) { l = .3f * c[0] + .59f * c[1] + .11f * c[2]; if (l >= 165) break; for (int k = 0; k < 3; k++) c[k] += (255 - c[k]) * .07f; }
  coverAccent = (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | (uint32_t)c[2];
}
static void np_compose(void) {
  int k = N.g >= 0 ? cov(N.g, C_FULL) : -1; const uint32_t *cv = k < 0 ? NULL : C[k].px; static int F[26][26][3]; float t = N.ph; int gain = 256 + (int)(N.lev * 34);
  for (int y = 0; y <= 25; y++) for (int x = 0; x <= 25; x++) {
    float u = x / 24.f, v = y / 24.f; float a = .5f + .5f * sinf(u * 2.6f + t * .7f + 1.3f * sinf(v * 2.1f - t * .45f)) * cosf(v * 2.3f - t * .5f + u * .8f);
    int m = (int)(a * 256); for (int q = 0; q < 3; q++) F[y][x][q] = LV_MIN(255, ((N.c[0][q] * (256 - m) + N.c[1][q] * m) >> 8) * gain >> 8) << 8;
  }
  for (int y = 0; y < S; y++) {
    int gy = y / 15, wy = (y % 15) * 273 >> 4, m = cv ? mask[y] * N.over >> 8 : 255; uint32_t *o = N.px + y * S; const uint32_t *s = cv ? cv + y * S : NULL; const uint8_t *vg = vig + y * S; if (cv && !m && !N.full && N.fade <= 0) {}
    int L[26][3]; if (m) for (int x = 0; x <= 24; x++) for (int q = 0; q < 3; q++) L[x][q] = (F[gy][x][q] * (256 - wy) + F[gy + 1][x][q] * wy) >> 8;
    for (int x = 0; x < S; x++) {
      int r = 0, g = 0, b = 0;
      if (m) { int gx = x / 15, wx = (x % 15) * 273 >> 4, d = (x * 7 + y * 13 & 15) << 4; r = ((L[gx][0] * (256 - wx) + L[gx + 1][0] * wx) >> 8) + d >> 8; g = ((L[gx][1] * (256 - wx) + L[gx + 1][1] * wx) >> 8) + d >> 8; b = ((L[gx][2] * (256 - wx) + L[gx + 1][2] * wx) >> 8) + d >> 8; }
      if (s && m < 255) { uint32_t p = s[x]; int e = 256 - m - (m >> 7), f = 256 - e; r = (r * f + (int)(p >> 16 & 255) * e) >> 8; g = (g * f + (int)(p >> 8 & 255) * e) >> 8; b = (b * f + (int)(p & 255) * e) >> 8; }
      int z = vg[x]; if (z < 255) { r = r * z >> 8; g = g * z >> 8; b = b * z >> 8; }
      if (N.fade > 0) { uint32_t p = N.from[y * S + x]; int f = N.fade; r = (r * (256 - f) + (int)(p >> 16 & 255) * f) >> 8; g = (g * (256 - f) + (int)(p >> 8 & 255) * f) >> 8; b = (b * (256 - f) + (int)(p & 255) * f) >> 8; }
      o[x] = 0xff000000u | LV_MIN(r, 255) << 16 | LV_MIN(g, 255) << 8 | LV_MIN(b, 255);
    }
  }
  if (N.open) lv_obj_invalidate(N.img);
}
/* ---------- focus player: the title arrives word by word over one breathing line ---------- */
#define WW 320
#define WH 76
static void topa(void *o, int32_t v) { lv_obj_set_style_text_opa(o, v, 0); }
static void tdy(void *o, int32_t v) { lv_obj_set_style_translate_y(o, v, 0); }
static void rise(lv_obj_t *l, int delay, int opa) {
  if (!motion) { lv_obj_set_style_text_opa(l, opa, 0); return; }
  lv_obj_set_style_text_opa(l, 0, 0); lv_anim_t n; lv_anim_init(&n); lv_anim_set_var(&n, l); lv_anim_set_delay(&n, delay); lv_anim_set_duration(&n, 520); lv_anim_set_path_cb(&n, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&n, topa); lv_anim_set_values(&n, 0, opa); lv_anim_start(&n); lv_anim_set_exec_cb(&n, tdy); lv_anim_set_values(&n, 18, 0); lv_anim_start(&n);
}
static void q_words(Track *k) {
  static const lv_font_t *F[] = { &f40, &f28, &f22 }; static const int LINES[] = { 2, 3, 4 }; char w[128]; int f = 0;
  for (; f < 2; f++) {   /* the largest size that fits without splitting a word */
    int x = 0, lines = 1, sp_ = lv_font_get_glyph_width(F[f], ' ', 0); bool ok = true;
    for (const char *p = k->title; *p;) { int n = strcspn(p, " "); if (n > 127) n = 127; memcpy(w, p, n); w[n] = 0; p += n; while (*p == ' ') p++; lv_point_t z; lv_text_get_size(&z, w, F[f], 0, 0, LV_COORD_MAX, 0); if (z.x > 276) ok = false; if (x && x + sp_ + z.x > 280) lines++, x = z.x; else x += (x ? sp_ : 0) + z.x; }
    if (ok && lines <= LINES[f]) break;
  }
  lv_obj_clean(N.words); lv_obj_set_style_pad_column(N.words, lv_font_get_glyph_width(F[f], ' ', 0), 0); int i = 0;
  for (const char *p = k->title; *p && i < 24; i++) { int n = strcspn(p, " "); if (n > 127) n = 127; memcpy(w, p, n); w[n] = 0; p += n; while (*p == ' ') p++; lv_obj_t *l = text(N.words, F[f], 0xffffff, w); lv_point_t z; lv_text_get_size(&z, w, F[f], 0, 0, LV_COORD_MAX, 0); if (z.x > 280) { lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); lv_obj_set_size(l, 280, lv_font_get_line_height(F[f])); } rise(l, i * 90, 255); }
  put(N.a, k->kind == K_MUSIC ? k->artist : k->album); rise(N.a, i * 90 + 60, 170);
}
static void q_wave(void) {
  int t = cur(); float l = playing && t >= 0 ? plat_level() : 0; bool go = playing && motion; N.lev += (l - N.lev) * .05f; float want = go ? 7 + N.lev * 26 : 0; if (N.amp == 0 && want == 0) return;
  N.amp += (want - N.amp) * .06f; if (!go && N.amp < .15f) N.amp = 0; N.ph += .035f + N.lev * .03f; float y0 = 0; memset(N.wpx, 0, WW * WH * 4);
  for (int x = -1; x < WW; x++) {
    float u = x / (float)(WW - 1), e = sinf(CLAMP(u, 0, 1) * 3.14159f), y = WH / 2.f + N.amp * e * (.62f * sinf(u * 9.5f + N.ph * 1.6f) + .38f * sinf(u * 17 - N.ph * 1.1f)); if (x < 0) { y0 = y; continue; }
    float k = 1 / sqrtf(1 + (y - y0) * (y - y0)), edge = LV_MIN(1.f, e * 3.2f); y0 = y; int a = LV_MAX(0, (int)y - 6), b = LV_MIN(WH - 1, (int)y + 7);
    for (int j = a; j <= b; j++) { int c = (int)(255 * edge * CLAMP(1.9f - fabsf(j - y) * k, 0, 1)); N.wpx[j * WW + x] = 0xff000000u | c << 16 | c << 8 | c; }
  }
  lv_obj_invalidate(N.wave);
}
static void q_player(lv_obj_t *p) {
  N.words = box(p, 36, 48, 288, 126); lv_obj_set_flex_flow(N.words, LV_FLEX_FLOW_ROW_WRAP); lv_obj_set_flex_align(N.words, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  N.a = textC(p, &f18, 0xffffff, 184, 280, ""); if (!N.wpx) N.wpx = calloc(WW * WH, 4);
  N.wd.header = (lv_image_header_t){ .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_XRGB8888, .w = WW, .h = WH, .stride = WW * 4 }; N.wd.data = (uint8_t *)N.wpx; N.wd.data_size = WW * WH * 4;
  N.wave = lv_image_create(p); lv_image_set_src(N.wave, &N.wd); lv_obj_set_pos(N.wave, 20, 212); N.amp = .2f; q_wave(); N.time = textC(p, &f18, 0xffffff, 300, 170, ""); lv_obj_set_style_text_opa(N.time, 170, 0);
}
static void np_labels(void) {
  int t = cur(); if (!N.open || t < 0) return; Track *k = &T[t]; char a[16], b[16], c[40]; bool lf = k->kind != K_MUSIC;
  if (focus) { if (!playing) strcpy(c, "Paused"); else if (lf) sprintf(c, "%s left", clockfmt(a, k->dur - (int)posNow)); else sprintf(c, "%s / %s", clockfmt(a, (int)posNow), clockfmt(b, k->dur)); put(N.time, c); return; }
  lv_label_set_text(lv_obj_get_child(N.play, 0), playing ? IF_PAUSE : IF_PLAY); lv_obj_align(lv_obj_get_child(N.play, 0), LV_ALIGN_CENTER, playing ? 0 : 2, 0);
  setIcon(N.prev, lf ? IB_ARROW_COUNTER_CLOCKWISE : IF_SKIP_BACK, INK); setIcon(N.next, lf ? IB_ARROW_CLOCKWISE : IF_SKIP_FORWARD, INK);
  if (lf) sprintf(c, "%s left", clockfmt(a, k->dur - (int)posNow)); else sprintf(c, "%s / %s", clockfmt(a, (int)posNow), clockfmt(b, k->dur)); put(N.time, c);
}
static void np_track(void) {
  int t = cur(); if (t < 0) return; Track *k = &T[t]; N.g = k->g; if (focus) { if (N.open) { q_words(k); np_labels(); } return; }
  int s = cov(k->g, C_FULL); if (s >= 0) palette(C[s].px, N.want);
  if (N.open) { put(N.t, k->title); put(N.a, k->kind == K_MUSIC ? k->artist : k->album); memcpy(N.from, N.px, S * S * 4); N.fade = 256; np_labels(); } else memcpy(N.c, N.want, sizeof N.c);
}
static void np_opa(void *o, int32_t v) { N.over = v; lv_obj_set_style_opa(o, LV_MIN(v, 255), 0); }
static void np_full(bool f) { N.full = f; if (f) lv_obj_add_flag(N.ctl, LV_OBJ_FLAG_HIDDEN); else lv_obj_remove_flag(N.ctl, LV_OBJ_FLAG_HIDDEN); N.goal = f ? 0 : 256; }
static void np_like(void) { int t = cur(); if (t < 0) return; T[t].liked = !T[t].liked; plat_like(t, T[t].liked); toast(T[t].liked ? IF_HEART : IB_HEART, T[t].liked ? "Added to Favourites" : "Removed"); }
static void np_btn(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e), t = cur(); if (t < 0) return; bool lf = T[t].kind != K_MUSIC;
  if (k == 1) q_toggle(); else if (lf) { q_seek(posNow + (k ? 30 : -15)); toast(k ? IB_ARROW_CLOCKWISE : IB_ARROW_COUNTER_CLOCKWISE, k ? "30 seconds on" : "15 seconds back"); } else if (k) q_next(true); else q_prev(); np_labels();
}
enum { G_NONE, G_SEEK, G_BACK, G_DOWN, G_UP, G_LEFT, G_RIGHT };
static void np_ev(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e); lv_point_t p; lv_indev_get_point(lv_indev_active(), &p); int dx = p.x - N.sx, dy = p.y - N.sy, t = cur(); if (t < 0) return;
  double an = atan2(p.y - 180, p.x - 180); char a[16];
  if (c == LV_EVENT_PRESSED) { N.sx = p.x; N.sy = p.y; N.gs = G_NONE; N.r0 = (int)hypot(p.x - 180, p.y - 180); N.la = an; N.sp0 = posNow; return; }
  if (c == LV_EVENT_PRESSING) {
    if (N.gs == G_NONE && dx * dx + dy * dy > 144) {
      double ux = (N.sx - 180) / (N.r0 + .01), uy = (N.sy - 180) / (N.r0 + .01), rad = fabs(dx * ux + dy * uy), tan_ = fabs(-dx * uy + dy * ux);
      if (N.r0 > 142 && tan_ > rad) { N.gs = G_SEEK; N.la = an; lv_obj_remove_flag(N.scrub, LV_OBJ_FLAG_HIDDEN); }   /* along the rim: turn to seek */
      else if (LV_ABS(dx) > LV_ABS(dy)) N.gs = dx > 0 ? (N.sx < 50 ? G_BACK : G_RIGHT) : G_LEFT; else N.gs = dy > 0 ? G_DOWN : G_UP;
    }
    if (N.gs == G_SEEK) { double d = an - N.la; if (d > M_PI) d -= 2 * M_PI; if (d < -M_PI) d += 2 * M_PI; N.la = an; int du = T[t].dur; N.sp0 = CLAMP(N.sp0 + d / (2 * M_PI) * (du > 1200 ? 600 : du), 0, du - 1); posNow = N.sp0; ring_show(); put(lv_obj_get_child(N.scrub, 0), clockfmt(a, (int)N.sp0)); }
    return;
  }
  if (c == LV_EVENT_PRESS_LOST && N.gs != G_SEEK) return;
  lv_obj_add_flag(N.scrub, LV_OBJ_FLAG_HIDDEN); bool far = dx * dx + dy * dy > 30 * 30;
  if (N.gs == G_SEEK) q_seek(N.sp0);
  else if (N.gs == G_NONE) { if (N.tap) { N.tap = 0; np_like(); } else N.tap = lv_tick_get(); }
  else if (!far) return; else if (N.gs == G_BACK) ui_back(); else if (N.gs == G_DOWN) shade_open(true); else if (N.gs == G_UP) open_up();
  else { bool lf = T[t].kind != K_MUSIC; if (lf) q_seek(posNow + (N.gs == G_LEFT ? 30 : -15)); else if (N.gs == G_LEFT) q_next(true); else { posNow = 0; q_prev(); } }
}
static void np_gone(lv_event_t *e) { (void)e; N.open = false; }
static void np_wheel(Page *p, int d) { (void)p; ui_key_volume(-d); }
static void np_ready(Page *p) { (void)p; }
static void np_open(void) {
  if (N.open && sp >= 0 && st[sp].player) { np_labels(); return; }
  for (int i = 0; i <= sp; i++) if (st[i].player) { while (sp > i) lv_obj_delete(st[sp--].o); lv_obj_remove_flag(st[sp].o, LV_OBJ_FLAG_HIDDEN); np_labels(); chrome(); return; }   /* never two players on the pile */
  Page *p = push(false); p->player = true; p->wheel = np_wheel; p->ready = np_ready; lv_obj_add_event_cb(p->o, np_gone, LV_EVENT_DELETE, NULL); int t = cur();
  if (focus) q_player(p->o); else {
  N.img = lv_image_create(p->o); lv_image_set_src(N.img, &N.dsc); N.full = false; N.over = N.goal = 256; N.fade = 0;
  N.ctl = box(p->o, 0, 0, S, S); N.t = textC(N.ctl, &f28, INK, 179, 296, ""); N.a = textC(N.ctl, &f18, INK, 214, 270, ""); lv_obj_set_style_text_opa(N.a, 215, 0);
  lv_label_set_long_mode(N.t, LV_LABEL_LONG_SCROLL_CIRCULAR); lv_obj_set_style_anim_duration(N.t, lv_anim_speed_clamped(28, 3000, 14000), 0);
  N.prev = iconbtn(N.ctl, 84, 282, 64, &i34, IF_SKIP_BACK, np_btn, (void *)0); N.play = iconbtn(N.ctl, 180, 282, 66, &i34, IF_PLAY, np_btn, (void *)1); N.next = iconbtn(N.ctl, 264, 282, 64, &i34, IF_SKIP_FORWARD, np_btn, (void *)2);
  lv_obj_set_style_bg_opa(N.play, 255, 0); lv_obj_set_style_text_color(lv_obj_get_child(N.play, 0), HEX(BG), 0); N.time = textC(N.ctl, &f18, INK, 318, 160, ""); lv_obj_set_style_text_opa(N.time, 215, 0);
  }
  N.full = false; N.scrub = focus ? box(p->o, 30, 44, 300, 164) : box(p->o, 90, 70, 180, 64); fill(N.scrub, 0x000000, focus ? 255 : 170, focus ? 0 : 32); lv_obj_center(text(N.scrub, &f40, INK, "")); lv_obj_add_flag(N.scrub, LV_OBJ_FLAG_HIDDEN);
  stat_new(2, p->o, 13, NULL);
  N.open = true; Track *k = &T[t]; N.g = k->g; if (focus) { q_words(k); np_labels(); } else {
  put(N.t, k->title); put(N.a, k->kind == K_MUSIC ? k->artist : k->album); int s = cov(k->g, C_FULL); if (s >= 0) { palette(C[s].px, N.want); memcpy(N.c, N.want, sizeof N.c); }
  np_labels(); np_compose(); }
  lv_obj_add_event_cb(p->o, np_ev, LV_EVENT_PRESSED, NULL); lv_obj_add_event_cb(p->o, np_ev, LV_EVENT_PRESSING, NULL); lv_obj_add_event_cb(p->o, np_ev, LV_EVENT_RELEASED, NULL); lv_obj_add_event_cb(p->o, np_ev, LV_EVENT_PRESS_LOST, NULL);
  chrome();
}
static void np_tick(lv_timer_t *tm) { lv_timer_set_period(tm, focus ? 33 : 66);   /* about 15 pictures a second, only while something changes */
  (void)tm; if (N.tap && lv_tick_get() - N.tap > 260) { N.tap = 0; if (N.open && focus) { q_toggle(); np_labels(); } else if (N.open) np_full(!N.full); }   /* focus: the whole screen is the play button */
  if (!N.open || !screenOn || sp < 0 || !st[sp].player || !lv_obj_has_flag(shade, LV_OBJ_FLAG_HIDDEN)) return;
  if (focus) { q_wave(); return; }
  bool ch = false; for (int q = 0; q < 6; q++) { int *a = &N.c[0][0] + q, w = (&N.want[0][0])[q]; if (*a != w) { int d = w - *a; *a += LV_ABS(d) < 6 ? (d > 0 ? 1 : -1) : d / 6; ch = true; } }
  if (N.fade > 0) { if (cov(N.g, C_FULL) >= 0) N.fade -= 44; ch = true; }
  if (N.over != N.goal) { N.over += N.goal > N.over ? 43 : -43; N.over = CLAMP(N.over, 0, 256); ch = true; }
  if (motion && playing && N.over) { float l = plat_level(); N.lev += (l - N.lev) * .06f; N.ph += .022f + N.lev * .03f; ch = true; }   /* slow follower: the music leans on it, it never jumps */
  if (ch) np_compose();
}

/* ---------- quick settings ---------- */
static void sh_icons(void) {
  if (focus) { lv_obj_set_style_text_color(shVi, HEX(volume > 34 ? 0 : 0xffffff), 0); lv_obj_set_style_text_color(shBi, HEX(bright > 46 ? 0 : 0xffffff), 0); return; }
  lv_obj_set_style_text_color(shVi, HEX(volume > 13 ? BG : INK), 0); lv_obj_set_style_text_color(shBi, HEX(bright > 17 ? BG : INK), 0); }
static void shade_sync(void) {
  sh_icons();
  stat_show(&stats[1]); lv_obj_set_style_text_font(stats[1].time, focus ? &f22 : &f28, 0); lv_slider_set_value(shVol, volume, LV_ANIM_OFF); lv_slider_set_value(shBri, bright, LV_ANIM_OFF);
  lv_obj_t *o[] = { shBt, shWifi, shSleep, shFocus }; bool on[] = { bt, wifi, sleepMin > 0, focus }; static const char *W[] = { "Bluetooth", "Wi-Fi", "Sleep", "Focus" }, *I[] = { IB_BLUETOOTH, IB_WIFI_HIGH, IB_MOON, IB_TEXT_AA };
  lv_obj_set_style_bg_color(shade, HEX(BG), 0); lv_obj_t *sl[] = { shVol, shBri }; lv_obj_set_y(stats[1].o, focus ? 18 : 30);
  for (int i = 0; i < 2; i++) { lv_obj_set_style_bg_color(sl[i], HEX(focus ? 0x262626 : CARD), 0); lv_obj_set_y(sl[i], (focus ? 172 : 160) + i * (focus ? 62 : 64)); }
  for (int i = 0; i < 4; i++) {
    lv_obj_t *l = lv_obj_get_child(o[i], 0);
    if (focus) { lv_obj_set_size(o[i], 122, 46); lv_obj_set_pos(o[i], 54 + i % 2 * 130, 62 + i / 2 * 52); word(o[i], W[i], on[i]); }
    else { lv_obj_set_size(o[i], 62, 62); lv_obj_set_pos(o[i], 38 + i * 74, 78); lv_obj_set_style_border_width(o[i], 0, 0); lv_obj_set_style_text_font(l, &i24, 0); setIcon(o[i], I[i], on[i] ? BG : INK); lv_obj_set_style_bg_color(o[i], HEX(on[i] ? accent : CARD), 0); }
  }
  lv_label_set_text(shVi, focus ? "Volume" : IB_SPEAKER_HIGH); lv_label_set_text(shBi, focus ? "Brightness" : IB_SUN); lv_obj_t *t2[] = { shVi, shBi }; for (int i = 0; i < 2; i++) { lv_obj_set_style_text_font(t2[i], focus ? &f18 : &i24, 0); lv_obj_set_pos(t2[i], focus ? 72 : 68, lv_obj_get_style_y(sl[i], 0) + (focus ? 16 : 14)); }
  lv_obj_t *gl = lv_obj_get_child(shGear, 0); lv_obj_set_style_text_font(gl, focus ? &f18 : &i24, 0); lv_label_set_text(gl, focus ? "Settings" : IB_GEAR_SIX); lv_obj_set_size(shGear, focus ? 110 : 60, focus ? 44 : 60); lv_obj_set_pos(shGear, focus ? 125 : 150, focus ? 296 : 286);
  sh_icons();
  lv_obj_set_style_bg_color(shVol, HEX(accent), LV_PART_INDICATOR); lv_obj_set_style_bg_color(shBri, HEX(accent), LV_PART_INDICATOR);
}
static void shade_shut(lv_anim_t *a) { (void)a; lv_obj_add_flag(shade, LV_OBJ_FLAG_HIDDEN); }
static void shade_open(bool on) { lv_anim_delete(shade, ycb); if (on) { shade_sync(); lv_obj_remove_flag(shade, LV_OBJ_FLAG_HIDDEN); anim(shade, ycb, -S, 0, 260, NULL); } else anim(shade, ycb, lv_obj_get_y(shade), -S, 200, shade_shut); }
static bool used;   /* a swipe that began on a button is not a tap */
static void sh_btn(lv_event_t *e) {
  if (used) return;
  int k = (int)(intptr_t)lv_event_get_user_data(e); if (k == 0) { bt = !bt; toast(IB_BLUETOOTH, bt ? "Bluetooth on" : "Bluetooth off"); } else if (k == 1) { wifi = !wifi; toast(IB_WIFI_HIGH, wifi ? "Wi-Fi on" : "Wi-Fi off"); } else if (k == 2) sleep_next(); else if (k == 4) { set_focus(!focus); return; }
  else { shade_open(false); open_settings(); return; } shade_sync();
}
static void sh_slide(lv_event_t *e) { lv_obj_t *s = lv_event_get_target(e); int v = lv_slider_get_value(s); if (s == shVol) set_volume(v); else { bright = v; lv_obj_set_style_bg_opa(black, (100 - LV_MAX(v, 5)) * 200 / 100, 0); } sh_icons(); }
static lv_obj_t *pill(int y, int lo, const char *ic) {
  lv_obj_t *s = lv_slider_create(shade); lv_obj_remove_style_all(s); lv_obj_set_pos(s, 50, y); lv_obj_set_size(s, 260, 54); lv_slider_set_range(s, lo, 100);
  lv_obj_set_style_bg_color(s, HEX(CARD), 0); lv_obj_set_style_bg_opa(s, 255, 0); lv_obj_set_style_radius(s, 27, 0); lv_obj_set_style_radius(s, 27, LV_PART_INDICATOR); lv_obj_set_style_bg_opa(s, 255, LV_PART_INDICATOR); lv_obj_set_style_clip_corner(s, true, 0);
  lv_obj_add_event_cb(s, sh_slide, LV_EVENT_VALUE_CHANGED, NULL); lv_obj_t *l = text(shade, &i24, 0xffffff, ic); lv_obj_set_pos(l, 68, y + 14); if (lo) shBi = l; else shVi = l; return s;
}
static void swipe_ev(lv_event_t *e) {   /* 0 left edge: back, 1 top edge: open, 2 quick settings: close */
  static lv_point_t s; int k = (int)(intptr_t)lv_event_get_user_data(e); lv_point_t p; lv_indev_get_point(lv_indev_active(), &p);
  if (lv_event_get_code(e) == LV_EVENT_PRESSED) { s = p; used = false; return; } if (used) return;
  if (k == 0 && p.x - s.x > 45) { used = true; ui_back(); } else if (k == 1 && p.y - s.y > 35) { used = true; shade_open(true); } else if (k == 2 && (s.y - p.y > 35 || p.x - s.x > 60)) { used = true; shade_open(false); }
}
static void swipe(lv_obj_t *o, int k) { lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(o, swipe_ev, LV_EVENT_PRESSED, (void *)(intptr_t)k); lv_obj_add_event_cb(o, swipe_ev, LV_EVENT_PRESSING, (void *)(intptr_t)k); }
static void mini_ev(lv_event_t *e) { (void)e; if (cur() >= 0) np_open(); }

/* ---------- keys and the clockwork ---------- */
void ui_key_power(void) { screenOn = !screenOn; lv_obj_set_style_bg_opa(black, screenOn ? (100 - LV_MAX(bright, 5)) * 200 / 100 : 255, 0); if (screenOn) lv_obj_remove_flag(black, LV_OBJ_FLAG_CLICKABLE); else lv_obj_add_flag(black, LV_OBJ_FLAG_CLICKABLE); }
bool ui_screen_on(void) { return screenOn; }
void ui_key_play(void) { q_toggle(); if (cur() >= 0 && !(sp >= 0 && st[sp].player)) toast(playing ? IF_PLAY : IF_PAUSE, !focus ? T[cur()].title : playing ? "Playing" : "Paused"); np_labels(); }
void ui_key_volume(int d) { set_volume(volume + d * 2); char b[16]; sprintf(b, focus ? "Volume %d" : "%d", volume); toast(volume ? IB_SPEAKER_HIGH : IB_SPEAKER_X, b); ringHold = lv_tick_get() + 1300; ring_show(); if (!lv_obj_has_flag(shade, LV_OBJ_FLAG_HIDDEN)) shade_sync(); }
void ui_wheel(int d) { if (!screenOn || !lv_obj_has_flag(shade, LV_OBJ_FLAG_HIDDEN)) return; if (sp >= 0 && st[sp].wheel) st[sp].wheel(&st[sp], d); }
void ui_track_ended(void) { q_next(false); }
void ui_cover_ready(int k) {
  C[k].state = 2; if (!focus && C[k].size == C_FULL && C[k].g == N.g) { palette(C[k].px, N.want); if (!N.open) memcpy(N.c, N.want, sizeof N.c); else if (!N.fade) { memcpy(N.from, N.px, S * S * 4); N.fade = 256; } refresh_all(); }
  for (int i = 0; i <= sp; i++) if (st[i].ready) st[i].ready(&st[i]); if (C[k].size != C_MID && !(N.open && sp >= 0 && st[sp].player && C[k].size == C_THUMB)) lv_obj_invalidate(lv_screen_active());
}
static void refresh_all(void) { if (sp >= 0 && st[sp].refresh) st[sp].refresh(&st[sp]); chrome(); }
static void slow(lv_timer_t *t) {
  static int beat; battery(); if (++beat % 10 == 0) for (int i = 0; i < 3; i++) stat_show(&stats[i]);
  (void)t; static int last = -2; static bool lp; int c = cur(); if (c != last) { last = c; np_track(); if (sp >= 0 && !st[sp].player) refresh_all(); else chrome(); }
  ring_show(); np_labels(); if (lp != playing) { lp = playing; if (sp >= 0 && !st[sp].player) refresh_all(); }
  if (toastHold && lv_tick_get() > toastHold) { toastHold = 0; lv_obj_add_flag(toastBox, LV_OBJ_FLAG_HIDDEN); stat_show(&stats[2]); }
  if (sleepMin && lv_tick_get() > sleepAt) { sleepMin = 0; if (playing) q_toggle(); if (screenOn) ui_key_power(); }
}
static void home(void) { VL *v = vlist(NULL, 5, 84, home_bind, home_click, 0); textC(v->head, &f28, INK, 44, 200, "Library"); stat_new(0, v->head, 15, &f18); }
static void settle(void) { lv_anim_delete(st[sp].o, xcb); lv_obj_set_x(st[sp].o, 0); pushed(NULL); }
static void bopa(void *o, int32_t v) { lv_obj_set_style_bg_opa(o, v, 0); }
/* The pages are built anew in the other look, behind a short fade from black. */
static bool focusNext;
static void look(void) { lv_obj_set_style_bg_color(lv_screen_active(), HEX(BG), 0); fill(rimLetter, CARD, 255, focus ? 0 : 24); lv_obj_set_pos(rimLetter, focus ? 40 : 130, focus ? 143 : 130); lv_obj_set_size(rimLetter, focus ? 280 : 100, focus ? 74 : 100); }
static void focus_now(void *u) {
  (void)u; bool pl = sp >= 0 && st[sp].player; lv_anim_delete_all(); while (sp >= 0) lv_obj_delete(st[sp--].o);
  focus = focusNext; plat_focus(focus); toastHold = 0; lv_obj_add_flag(toastBox, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(shade, LV_OBJ_FLAG_HIDDEN); lv_obj_set_y(shade, -S);
  look(); N.fade = 0; home();
  if (pl && cur() >= 0) { if (!focus) { N.g = -1; np_track(); } np_open(); } else { open_settings(); lv_obj_scroll_to_y(((VL *)st[sp].d)->o, 50, LV_ANIM_OFF); } settle(); chrome(); ring_show();
  if (screenOn) anim(black, bopa, 255, (100 - LV_MAX(bright, 5)) * 200 / 100, 520, NULL);
}
static void set_focus(bool on) { focusNext = on; lv_async_call(focus_now, NULL); }
void ui_set_focus(bool on) { focus = on; look(); }
void ui_library_changed(bool openPlayer) {
  lv_anim_delete_all(); while (sp >= 0) lv_obj_delete(st[sp--].o); for (int k = 0; k < NC; k++) if (C[k].state != 1) C[k].g = -1, C[k].state = 0; else C[k].g = -2;
  lv_obj_add_flag(shade, LV_OBJ_FLAG_HIDDEN); N.g = -1; home(); if (openPlayer && cur() >= 0) { np_open(); settle(); } chrome();
}
void ui_init(void) {
  covers_init(); N.g = -1; N.px = calloc(S * S, 4); N.from = calloc(S * S, 4); for (int q = 0; q < 6; q++) (&N.c[0][0])[q] = (&N.want[0][0])[q] = q < 3 ? 26 : 44;
  N.dsc.header = (lv_image_header_t){ .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_XRGB8888, .w = S, .h = S, .stride = S * 4 }; N.dsc.data = (uint8_t *)N.px; N.dsc.data_size = S * S * 4;
  vig = malloc(S * S); for (int y = 0; y < S; y++) { float m = CLAMP((y - 82) / 106.f, 0, 1); m = m * m * (3 - 2 * m); mask[y] = (uint8_t)(m * 252); for (int x = 0; x < S; x++) { float r = hypotf(x - 179.5f, y - 179.5f), z = CLAMP((r - 156) / 20, 0, 1); vig[y * S + x] = (uint8_t)(255 - 150 * z * z); } }
  lv_obj_t *s = lv_screen_active(); lv_obj_set_style_bg_color(s, HEX(BG), 0); lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE); pages = box(s, 0, 0, S, S);
  edgeL = box(s, 0, 40, 24, 270); swipe(edgeL, 0); edgeT = box(s, 90, 0, 180, 32); swipe(edgeT, 1);
  mini = box(s, 151, 298, 58, 58); fill(mini, BG, 255, 29); lv_obj_set_style_border_color(mini, HEX(BG), 0); lv_obj_add_flag(mini, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(mini, mini_ev, LV_EVENT_CLICKED, NULL); lv_obj_t *mc = cover(mini, 1, 1, C_THUMB, 28); (void)mc; miniTxt = textC(mini, &f18, 0xffffff, 12, 166, ""); lv_obj_set_x(miniTxt, 2); lv_obj_set_style_text_opa(miniTxt, 170, 0);
  ring = lv_arc_create(s); lv_obj_remove_style_all(ring); lv_obj_set_pos(ring, 0, 0); lv_obj_set_size(ring, S, S); lv_arc_set_rotation(ring, 270); lv_arc_set_bg_angles(ring, 0, 360); lv_arc_set_range(ring, 0, 1000); lv_obj_remove_flag(ring, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_pad_all(ring, 3, 0); lv_obj_set_style_arc_width(ring, 6, 0); lv_obj_set_style_arc_color(ring, HEX(0xffffff), 0); lv_obj_set_style_arc_opa(ring, 38, 0); lv_obj_set_style_arc_width(ring, 6, LV_PART_INDICATOR); lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR); lv_obj_set_style_arc_opa(ring, 255, LV_PART_INDICATOR);
  rimLetter = box(s, 130, 130, 100, 100); fill(rimLetter, CARD, 255, 24); lv_obj_center(text(rimLetter, &f40, INK, "A")); lv_obj_add_flag(rimLetter, LV_OBJ_FLAG_HIDDEN);
  shade = box(s, 0, -S, S, S); fill(shade, BG, 255, 0); swipe(shade, 2); bool c0; batP = plat_battery(&c0); stat_new(1, shade, 30, &f28);
  shBt = iconbtn(shade, 100, 108, 66, &i24, IB_BLUETOOTH, sh_btn, (void *)0); shWifi = iconbtn(shade, 180, 108, 66, &i24, IB_WIFI_HIGH, sh_btn, (void *)1); shSleep = iconbtn(shade, 260, 108, 66, &i24, IB_MOON, sh_btn, (void *)2); lv_obj_set_style_bg_opa(shBt, 255, 0); lv_obj_set_style_bg_opa(shWifi, 255, 0); lv_obj_set_style_bg_opa(shSleep, 255, 0);
  shFocus = iconbtn(shade, 300, 108, 62, &i24, IB_TEXT_AA, sh_btn, (void *)4); lv_obj_set_style_bg_opa(shFocus, 255, 0); swipe(shFocus, 2);
  shVol = pill(160, 0, IB_SPEAKER_HIGH); shBri = pill(224, 5, IB_SUN); shGear = iconbtn(shade, 180, 316, 60, &i24, IB_GEAR_SIX, sh_btn, (void *)3); lv_obj_add_flag(shade, LV_OBJ_FLAG_HIDDEN); swipe(shBt, 2); swipe(shWifi, 2); swipe(shSleep, 2); swipe(shGear, 2);
  toastBox = box(s, 0, 26, LV_SIZE_CONTENT, 48); fill(toastBox, 0x000000, 215, 24); lv_obj_set_style_pad_hor(toastBox, 18, 0); lv_obj_set_flex_flow(toastBox, LV_FLEX_FLOW_ROW); lv_obj_set_flex_align(toastBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); lv_obj_set_style_pad_column(toastBox, 9, 0);
  lv_obj_set_style_max_width(toastBox, 260, 0); toastIco = text(toastBox, &i24, INK, ""); toastTxt = text(toastBox, &f18, INK, ""); lv_label_set_long_mode(toastTxt, LV_LABEL_LONG_CLIP); lv_obj_set_height(toastTxt, lv_font_get_line_height(&f18)); lv_obj_set_style_max_width(toastTxt, 190, 0); lv_obj_add_flag(toastBox, LV_OBJ_FLAG_HIDDEN); lv_obj_remove_flag(toastBox, LV_OBJ_FLAG_CLICKABLE);
  black = box(s, 0, 0, S, S); fill(black, 0, (100 - bright) * 2, 0); lv_obj_remove_flag(black, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_style_bg_opa(black, 0, 0); bright = 100;
  lv_timer_create(np_tick, 66, NULL); lv_timer_create(slow, 200, NULL); (void)np_opa;
}
