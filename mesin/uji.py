#!/usr/bin/env python3
"""Uji kesetaraan: mesin JSON harus menggambar persis seperti ui.c.

    python mesin/uji.py [jumlah proyek acak, bawaan 6]

Butuh web/siapkan.py (atau siapkan.sh) sudah pernah dijalankan.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

AKAR = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(AKAR / "web"))
from server import EMCC, NODE, SIM, env_emcc, pustaka  # noqa: E402

MESIN = AKAR / "mesin"


def uji(tugas):
    v, mode, benih, kerja = tugas
    nama = "LVGL %s %s%s" % (v, mode, " #%d" % benih if mode == "acak" else "")
    d = Path(kerja) / re.sub(r"\W+", "-", nama)
    d.mkdir()
    subprocess.run([NODE, str(SIM / "gen.js"), mode, v, str(d)], check=True, stdout=subprocess.DEVNULL,
                   env=dict(os.environ, BENIH=str(benih)))
    p = json.loads((d / "proyek.json").read_text(encoding="utf-8"))
    layar = re.findall(r"void (ui_\w+)_screen_init\(void\);", (d / "ui.h").read_text(encoding="utf-8"))
    gambar = re.findall(r"LV_(?:IMAGE|IMG)_DECLARE\((\w+)\)", (d / "ui.h").read_text(encoding="utf-8"))
    lib = d / "ui_gambar.c"
    if lib.exists():
        ada = set(re.findall(r"_dsc_t (\w+) =", lib.read_text(encoding="utf-8")))
        gambar = [g for g in gambar if g not in ada]
        paket = (d / "gambar.bin").read_bytes()
    else:
        paket = b"BTRG" + bytes(28)
    (d / "gambar.c").write_text('#include "gambar_pengganti.h"\n' + "".join("GAMBAR(%s)\n" % g for g in gambar))
    (d / "daftar.h").write_text(
        "static const uint8_t PAKET[] __attribute__((aligned(4))) = {%s};\n#define LEBAR %d\n#define TINGGI %d\n#define N_LAYAR %d\n#define LAYAR_C {%s}\n#define JSON %s\n"
        % (",".join(map(str, paket)), p["w"], p["h"], len(layar), ",".join("&" + s for s in layar), json.dumps(json.dumps(p))))
    r = subprocess.run(
        [str(EMCC), "-O1", "-DLV_CONF_INCLUDE_SIMPLE", "-I" + str(SIM / ("conf" + v)), "-I" + str(SIM / "lib" / ("lvgl" + v)),
         "-I" + str(SIM), "-I" + str(MESIN), "-I" + str(AKAR / "aset"), "-I" + str(d), "-sUSE_SDL=2", "-sALLOW_MEMORY_GROWTH=1", "-sENVIRONMENT=node",
         "-sSTACK_SIZE=1MB", "-sEXIT_RUNTIME=1", "-sASSERTIONS=1", "--profiling-funcs",
         str(MESIN / "uji.c"), str(MESIN / "mesin.c"), str(MESIN / "cJSON.c"), str(MESIN / "logika.c"), *map(str, sorted((MESIN / "lua").glob("*.c"))), str(AKAR / "aset" / "ui_hubungan.c"), str(AKAR / "aset" / "ui_efek.c"), str(AKAR / "aset" / "ui_widget.c"), str(MESIN / "uji_ui.c"), str(MESIN / "uji_ui_widget.c"), str(d / "gambar.c"), *([str(lib)] if lib.exists() else []),
         str(pustaka(v)), "-o", str(d / "uji.js")],
        env=env_emcc(), cwd=str(d), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode == 0:
        r = subprocess.run([NODE, str(d / "uji.js")], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    return nama, r.returncode == 0, r.stdout.decode("utf-8", "replace")[-3000:]


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 6
    kerja = tempfile.mkdtemp(prefix="uji-mesin-")
    tugas = [(v, m, b, kerja) for v in "89" for m, b in
             [("contoh", 0), ("semua", 0)] + [("acak", i + 1) for i in range(n)]]
    gagal = 0
    try:
        with ThreadPoolExecutor(min(6, os.cpu_count() or 2)) as k:
            for nama, ok, pesan in k.map(uji, tugas):
                print("%s  %s\n%s" % ("LULUS" if ok else "GAGAL", nama, pesan.rstrip()), flush=True)
                gagal += not ok
    finally:
        shutil.rmtree(kerja, ignore_errors=True)
    print("SEMUA LULUS" if not gagal else "%d GAGAL" % gagal)
    return 1 if gagal else 0


if __name__ == "__main__":
    sys.exit(main())
