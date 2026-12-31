#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Only needed to change text sizes, letters or icons. Needs node and python3 with fonttools and brotli.
set -e; cd "$(dirname "$0")"; mkdir -p tmp; npm i --silent --no-save --no-package-lock --prefix . @fontsource/instrument-sans @phosphor-icons/web lv_font_conv; cd tmp
N=../node_modules; C=$N/.bin/lv_font_conv; O="--bpp 4 --format lvgl --no-compress --lv-include lvgl.h"
for w in 500 600; do for s in latin latin-ext; do python3 -c "from fontTools.ttLib import TTFont as T; f=T('$N/@fontsource/instrument-sans/files/instrument-sans-$s-$w-normal.woff2'); f.flavor=None; f.save('is-$s-$w.ttf')"; done; done
python3 ../icons.py > codes.txt; FILL=$(sed -n 1p codes.txt); BOLD=$(sed -n 2p codes.txt)
top() { printf '/* %s\n * SPDX-License-Identifier: %s\n * Converted to an LVGL font with lv_font_conv, see tools/fonts.sh. */\n' "$1" "$2"; cat out.c; }
for x in "18 500" "22 500" "28 600" "40 600"; do set -- $x
  $C --size $1 $O --font is-latin-$2.ttf -r 0x20-0xFF,0x131,0x152-0x153,0x2010-0x2026,0x20AC,0x2122 --font is-latin-ext-$2.ttf -r 0x100-0x130,0x132-0x151,0x154-0x17F,0x218-0x21B --lv-font-name f$1 -o out.c
  top "Instrument Sans, Copyright 2022 The Instrument Sans Project Authors." "OFL-1.1 (licenses/InstrumentSans-OFL.txt)" > ../../fonts/f$1.c; done
for s in 24 34; do $C --size $s $O --font $N/@phosphor-icons/web/src/fill/Phosphor-Fill.ttf -r $FILL --font $N/@phosphor-icons/web/src/bold/Phosphor-Bold.ttf -r "$BOLD" --lv-font-name i$s -o out.c
  top "Phosphor Icons, Copyright (c) 2020-2021 Phosphor Icons." "MIT (licenses/Phosphor-MIT.txt)" > ../../fonts/i$s.c; done
