#!/usr/bin/env python3
"""Siapkan simulator web di Windows: Emscripten, pustaka LVGL 8 dan 9 wasm, dan
simulator siap pakai (mesin/).

Padanan web/siapkan.sh tanpa make/bash. Aman dijalankan ulang; yang sudah
ada dilewati. Butuh git dan node.
"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from server import ASET_DIR, EMCC, EMSDK, MESIN, SIM, WINDOWS, env_emcc, pustaka  # noqa: E402

sys.path.insert(0, str(MESIN))
from gabung import bantu, gabung  # noqa: E402

VERSI_EM = "3.1.74"
CABANG = {"8": "release/v8.3", "9": "release/v9.2"}


def jalankan(*perintah, **kw):
    subprocess.run([str(p) for p in perintah], check=True, **kw)


def pasang_emscripten():
    if EMCC.exists():
        return
    print("== memasang Emscripten %s ke %s" % (VERSI_EM, EMSDK), flush=True)
    if not EMSDK.exists():
        jalankan("git", "clone", "--depth", "1", "--branch", VERSI_EM,
                 "https://github.com/emscripten-core/emsdk.git", EMSDK)
    alat = EMSDK / ("emsdk.bat" if WINDOWS else "emsdk")
    jalankan(alat, "install", VERSI_EM, cwd=str(EMSDK))
    jalankan(alat, "activate", VERSI_EM, cwd=str(EMSDK))


def bangun_lvgl(v):
    lvgl = SIM / "lib" / ("lvgl" + v)
    if not (lvgl / "lvgl.h").exists():
        jalankan("git", "clone", "--depth", "1", "-b", CABANG[v], "https://github.com/lvgl/lvgl.git", lvgl)
    conf = SIM / ("conf" + v)
    keluar = pustaka(v).parent
    env = env_emcc()
    flag = ["-O2", "-DLV_CONF_INCLUDE_SIMPLE", "-I" + str(conf), "-I" + str(lvgl), "-I" + str(SIM),
            "-sUSE_SDL=2", "-w"]
    acuan = (conf / "lv_conf.h").stat().st_mtime

    kerja = [(c, keluar / "lvgl" / c.relative_to(lvgl).with_suffix(".o")) for c in sorted((lvgl / "src").rglob("*.c"))]
    kerja += [(SIM / n, keluar / (n[:-2] + ".o")) for n in ("port_sdl_v8.c", "port_sdl_v9.c")]
    perlu = [(c, o) for c, o in kerja
             if not o.exists() or o.stat().st_mtime < max(acuan, c.stat().st_mtime)]
    if not perlu and pustaka(v).exists():
        print("== LVGL %s sudah siap" % v, flush=True)
        return
    print("== LVGL %s -> WebAssembly (%d berkas)" % (v, len(perlu)), flush=True)

    def kompilasi(co):
        c, o = co
        o.parent.mkdir(parents=True, exist_ok=True)
        r = subprocess.run([str(EMCC)] + flag + ["-c", str(c), "-o", str(o)], env=env,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if r.returncode:
            raise SystemExit("gagal: %s\n%s" % (c, r.stdout.decode("utf-8", "replace")))

    if perlu:
        kompilasi(perlu[0])  # sendirian dulu: menyiapkan cache Emscripten (SDL2, pustaka sistem)
        with ThreadPoolExecutor(os.cpu_count() or 4) as kolam:
            list(kolam.map(kompilasi, perlu[1:]))

    # Lewat berkas daftar: ratusan nama melampaui batas panjang perintah Windows.
    daftar = keluar / "objek.rsp"
    daftar.write_text("\n".join('"%s"' % o.as_posix() for _, o in kerja), encoding="utf-8")
    if pustaka(v).exists():
        pustaka(v).unlink()
    jalankan(EMCC.with_name(EMCC.name.replace("emcc", "emar")), "rcs", pustaka(v), "@" + str(daftar), env=env)


def bangun_mesin(v):
    keluar = MESIN / "build" / ("web-v" + v)
    keluar.mkdir(parents=True, exist_ok=True)
    print("== simulator siap pakai LVGL %s" % v, flush=True)
    jalankan(EMCC, "-O2", "-DLV_CONF_INCLUDE_SIMPLE", "-I" + str(SIM / ("conf" + v)),
             "-I" + str(SIM / "lib" / ("lvgl" + v)), "-I" + str(SIM), "-I" + str(MESIN), "-I" + str(ASET_DIR),
             "-sUSE_SDL=2", "-sALLOW_MEMORY_GROWTH=1", "-sENVIRONMENT=web", "-sSTACK_SIZE=256KB",
             "-sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8", "-sEXPORTED_FUNCTIONS=_main,_malloc,_free", "--shell-file", MESIN / "web.html",
             MESIN / "web.c", MESIN / "mesin.c", MESIN / "cJSON.c", MESIN / "logika.c", *sorted((MESIN / "lua").glob("*.c")), ASET_DIR / "ui_hubungan.c", ASET_DIR / "ui_efek.c", ASET_DIR / "ui_widget.c", pustaka(v), "-o", keluar / "index.html",
             env=env_emcc())


def bangun_periksa():
    keluar = MESIN / "build" / "periksa"
    keluar.mkdir(parents=True, exist_ok=True)
    print("== pemeriksa logika", flush=True)
    (MESIN / "build" / "ui_lua.c").write_text(gabung(), encoding="utf-8", newline="\n")
    jalankan(EMCC, "-O2", "-DLV_CONF_INCLUDE_SIMPLE", "-I" + str(SIM / "conf9"), "-I" + str(SIM / "lib" / "lvgl9"), "-I" + str(MESIN), "-I" + str(ASET_DIR),
             "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1", "-sSTACK_SIZE=256KB", "-sMODULARIZE=1", "-sEXPORT_NAME=PeriksaLua", "-sEXPORTED_RUNTIME_METHODS=ccall",
             MESIN / "periksa.c", MESIN / "logika.c", ASET_DIR / "ui_hubungan.c", ASET_DIR / "ui_widget.c", *sorted((MESIN / "lua").glob("*.c")), "-sUSE_SDL=2", pustaka("9"),
             "-o", keluar / "periksa.js", env=env_emcc())


if __name__ == "__main__":
    # web/siapkan.sh memanggil dengan "mesin": bagian lain sudah dikerjakannya sendiri.
    if sys.argv[1:] != ["mesin"]:
        pasang_emscripten()
        for versi in CABANG:
            bangun_lvgl(versi)
    bantu()
    with ThreadPoolExecutor(3) as kolam:
        for hasil in [kolam.submit(bangun_mesin, versi) for versi in CABANG] + [kolam.submit(bangun_periksa)]:
            hasil.result()
    print("Siap.")
