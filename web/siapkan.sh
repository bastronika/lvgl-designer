#!/usr/bin/env bash
# Siapkan simulator web: Emscripten + pustaka LVGL 8 dan 9 versi WebAssembly.
# Aman dijalankan ulang; yang sudah ada dilewati.
#
# Emscripten dipatok ke 3.1.74 dari tag emsdk yang sama: emsdk terbaru butuh
# Python 3.10 (memakai `match`), sedangkan Ubuntu 20.04 membawa 3.8.
set -euo pipefail
cd "$(dirname "$0")/.."
EMSDK="${EMSDK:-$HOME/emsdk}"
VERSI_EM=3.1.74

if [ ! -x "$EMSDK/upstream/emscripten/emcc" ]; then
  echo "== memasang Emscripten $VERSI_EM ke $EMSDK"
  [ -d "$EMSDK" ] || git clone --depth 1 --branch "$VERSI_EM" https://github.com/emscripten-core/emsdk.git "$EMSDK"
  (cd "$EMSDK" && ./emsdk install "$VERSI_EM" && ./emsdk activate "$VERSI_EM")
fi

# Sumber LVGL dan header SDL2 (dipakai bersama simulator native).
for v in 8 9; do
  [ -f "sim/lib/lvgl$v/lvgl.h" ] || git clone --depth 1 -b "release/v$([ $v = 8 ] && echo 8.3 || echo 9.2)" \
      https://github.com/lvgl/lvgl.git "sim/lib/lvgl$v"
done

# shellcheck disable=SC1091
source "$EMSDK/emsdk_env.sh" >/dev/null 2>&1
for v in 8 9; do
  echo "== LVGL $v -> WebAssembly"
  make -s -C sim -j"$(nproc)" V="$v" EMSDK="$EMSDK" wasm
done
python3 web/siapkan.py mesin
echo "Siap. Jalankan: python3 web/server.py   (atau layanan systemd lvgl-designer)"
