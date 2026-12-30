#!/usr/bin/env bash
# Uji kode keluaran designer di simulator SDL, untuk LVGL 8 dan 9.
#
#   ./sim/uji.sh            tanpa layar (SDL_VIDEODRIVER=dummy)
#   ./sim/uji.sh 9          hanya satu versi
#
# Langkah: unduh LVGL dan header SDL2 bila belum ada, bangkitkan ui.c dari
# index.html, kompilasi (peringatan di ui.c = galat), lalu
#   contoh: skenario klik lewat event mouse SDL + pemeriksaan hasilnya
#   semua : buka setiap layar (termasuk semua jenis widget) dan foto
# Tangkapan layar ditaruh di sim/hasil/.
set -euo pipefail
cd "$(dirname "$0")"

VERSI=("${@:-8 9}")
VERSI=(${VERSI[*]})
declare -A CABANG=([8]=release/v8.3 [9]=release/v9.2)

for v in "${VERSI[@]}"; do
  if [ ! -f "lib/lvgl$v/lvgl.h" ]; then
    echo "== mengunduh LVGL $v (${CABANG[$v]})"
    git clone --depth 1 -b "${CABANG[$v]}" https://github.com/lvgl/lvgl.git "lib/lvgl$v"
  fi
done

if [ ! -f lib/sdl2/usr/include/SDL2/SDL.h ]; then
  # Header SDL2 tanpa sudo: ekstrak paket libsdl2-dev ke lib/sdl2.
  # Pustakanya (libsdl2-2.0-0) harus sudah terpasang di sistem.
  echo "== mengambil header SDL2 (libsdl2-dev)"
  tmp=$(mktemp -d)
  (cd "$tmp" && apt-get download libsdl2-dev)
  dpkg -x "$tmp"/libsdl2-dev_*.deb lib/sdl2
  rm -rf "$tmp"
fi

export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-dummy}"
mkdir -p hasil
gagal=0

# Validasi proyek JSON (dipakai server web): isian yang disalin mentah ke
# kode C harus ditolak, bukan diteruskan ke compiler.
echo "=== validasi proyek untuk server web"
tmpv=$(mktemp -d)
node -e "
const fs=require('fs');let js=fs.readFileSync('../index.html','utf8').split('<script>').pop().split('</script>')[0].trim().replace(/^\{/,'').replace(/\}\s*\$/,'').split('/* ---------- pointer interaction')[0].replace('const \$=i=>document.getElementById(i);','const \$=\$override;');
fs.writeFileSync('$tmpv/p.json',new Function('document','\$override',js+';sample();proj.ver=\"9\";return gen()[\"proyek.json\"]')({},()=>({value:'10'})))"
if node gen.js json - "$tmpv/ok" < "$tmpv/p.json" >/dev/null; then echo "  LULUS  proyek contoh diterima"; else echo "  GAGAL  proyek contoh ditolak"; gagal=1; fi
while IFS='|' read -r ket ubah; do
  node -e "const p=require('$tmpv/p.json');$ubah;process.stdout.write(JSON.stringify(p))" > "$tmpv/j.json"
  if node gen.js json - "$tmpv/x" < "$tmpv/j.json" >/dev/null 2>&1; then echo "  GAGAL  $ket diterima"; gagal=1; else echo "  LULUS  $ket ditolak"; fi
done <<'EOF'
#include lewat warna latar|p.screens[0].bg='#000000);\n#include \"/etc/passwd\"\n//'
#include lewat font|p.screens[0].kids[0].s.font='12, 0);\n#include </etc/passwd>\n//'
kode lewat posisi x|p.screens[0].kids[0].x='1); system(0); (0'
kode lewat animasi|p.screens[0].kids[1].e.anim='FADE);\n#include x\n//'
kode lewat perataan|p.screens[0].kids[2].s.al='left);\n#include x\n//'
kode lewat warna LED|p.screens[0].kids[0].kids[1].p.color='#fff);x(//'
jenis widget asing|p.screens[0].kids[0].type='__proto__'
layar terlalu besar|p.w=99999
EOF
rm -rf "$tmpv"

for v in "${VERSI[@]}"; do
  for mode in contoh semua; do
    echo
    echo "=== LVGL $v, proyek $mode"
    make -s -j"$(nproc)" V="$v" MODE="$mode"
    out="hasil/v$v-$mode"
    rm -rf "$out" && mkdir -p "$out"
    arg=--foto; [ "$mode" = contoh ] && arg=--uji
    if ! "build/v$v/$mode/sim" "$arg" "$out"; then gagal=1; fi
  done
done

# PPM -> PNG agar mudah dibuka (lewati bila Pillow tidak ada).
python3 - <<'PY' || true
import glob, os
from PIL import Image
for p in glob.glob('hasil/*/*.ppm'):
    Image.open(p).save(p[:-4] + '.png')
    os.remove(p)
PY

echo
if [ "$gagal" = 0 ]; then echo "SEMUA LULUS. Tangkapan layar: sim/hasil/"; else echo "ADA YANG GAGAL"; fi
exit "$gagal"
