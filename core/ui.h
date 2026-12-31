/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Stephan Kirchhoff */
#pragma once
#include "lvgl.h"
#define S 360
void ui_init(void);
void ui_library_changed(bool openPlayer);
void ui_cover_ready(int slot);          /* the platform filled ui_cover_buf(slot) */
uint32_t *ui_cover_buf(int slot);
void ui_track_ended(void);
void ui_back(void);
void ui_set_focus(bool on);             /* at start, before the library */
void ui_wheel(int dir);                 /* mouse wheel or volume style stepping, browser only */
void ui_key_power(void); void ui_key_play(void); void ui_key_volume(int d);
bool ui_screen_on(void);
