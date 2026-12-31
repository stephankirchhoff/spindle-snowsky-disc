#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the browser version into build/. Needs git and emscripten. Fetches LVGL on the first run.
set -e; cd "$(dirname "$0")"
command -v emcc >/dev/null || { echo "Emscripten is missing. On Fedora or Nobara: sudo dnf install emscripten"; exit 1; }
[ -f lvgl/lvgl.h ] || git clone --depth 1 -b v9.6.0 https://github.com/lvgl/lvgl lvgl
mkdir -p build/o
F=(-O3 -msimd128 -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE "-DLV_BUILD_CONF_PATH=\"$PWD/core/lv_conf.h\"" -Icore -Ilvgl -Ilvgl/include -w)
one() { local o="build/o/$(echo "$1" | tr / _).o"; shift; [ -f "$o" ] || emcc "${@:2}" -c "$1" -o "$o"; }
if [ ! -f build/lvgl.a ]; then
  echo "Building LVGL, this takes a few minutes the first time"
  export -f one; find lvgl/src -name '*.c' -print0 | xargs -0 -P"$(nproc)" -I{} bash -c 'one "$1" "$@"' _ {} "${F[@]}"
  emar rcs build/lvgl.a build/o/*.o
fi
emcc "${F[@]}" core/model.c core/ui.c fonts/*.c web/main.c build/lvgl.a -o build/disc.js -s ALLOW_MEMORY_GROWTH=1 -s INITIAL_MEMORY=33554432 -s MODULARIZE=1 -s EXPORT_NAME=DiscModule -s SINGLE_FILE=1 -s ENVIRONMENT=web -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap","HEAPU8"]'
cp web/index.html web/host.js build/; mkdir -p build/licenses; cp LICENSE build/; cp licenses/* build/licenses/
echo "Done. Start it with: python3 -m http.server -d build 8000   then open http://localhost:8000"
