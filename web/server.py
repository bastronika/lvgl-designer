#!/usr/bin/env python3
"""Server LVGL UI designer dengan simulator WebAssembly.

    GET  /                  designer (index.html)
    GET  /api/status        apakah emcc dan pustaka LVGL wasm siap
    POST /api/jalankan      body: JSON proyek -> {"url": "sim/<hash>/"} atau {"galat": ...}
    GET  /sim/<hash>/...    hasil build (index.html, index.js, index.wasm)

Server tidak pernah menerima kode C. Ia menerima JSON proyek, yang
divalidasi dan diubah jadi ui.c oleh sim/gen.js (generator yang sama dengan
designer), lalu dikompilasi dengan Emscripten dan di-link ke pustaka LVGL
yang sudah dibangun sekali oleh web/siapkan.sh. Build yang sama di-cache
berdasarkan hash kode, jadi menekan Jalankan dua kali tanpa perubahan instan.

Pengaturan lewat env: LVGL_HOST (bawaan 0.0.0.0), LVGL_PORT (8850), EMSDK (~/emsdk).
"""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Dict, Optional, Tuple

AKAR = Path(__file__).resolve().parent.parent
SIM = AKAR / "sim"
CACHE = AKAR / "web" / "cache"
EMSDK = Path(os.environ.get("EMSDK", str(Path.home() / "emsdk")))
EMCC = EMSDK / "upstream" / "emscripten" / "emcc"
HOST = os.environ.get("LVGL_HOST", "0.0.0.0")
PORT = int(os.environ.get("LVGL_PORT", "8850"))

MAKS_BODY = 1 << 20          # 1 MB JSON proyek
SIMPAN_BUILD = 40            # build lama di luar ini dihapus
POLA_HASH = re.compile(r"^[0-9a-f]{24}$")
BERKAS_SIM = {
    "index.html": "text/html; charset=utf-8",
    "index.js": "text/javascript; charset=utf-8",
    "index.wasm": "application/wasm",
}

# Satu kompilasi dalam satu waktu: Jetson dipakai juga untuk layanan lain.
kunci_build = threading.Lock()


def cari_node() -> Optional[str]:
    kandidat = [shutil.which("node"), str(Path.home() / ".local" / "bin" / "node")]
    kandidat += sorted(str(p) for p in EMSDK.glob("node/*/bin/node"))
    for k in kandidat:
        if k and os.access(k, os.X_OK):
            return k
    return None


NODE = cari_node()


def env_emcc() -> Dict[str, str]:
    env = dict(os.environ)
    env["EMSDK"] = str(EMSDK)
    env["EM_CONFIG"] = str(EMSDK / ".emscripten")
    if NODE:
        env["PATH"] = str(Path(NODE).parent) + os.pathsep + env.get("PATH", "")
    return env


def pustaka(v: str) -> Path:
    return SIM / "build" / ("wasm-v" + v) / "liblvgl.a"


def status() -> Dict[str, object]:
    return {
        "emcc": EMCC.exists(),
        "node": bool(NODE),
        "lvgl8": pustaka("8").exists(),
        "lvgl9": pustaka("9").exists(),
    }


def sidik_alat(v: str) -> bytes:
    """Bagian hash dari alat build: kalau pustaka/shell berubah, cache tidak berlaku."""
    h = hashlib.sha256()
    for p in (SIM / "web_main.c", SIM / "web_shell.html", SIM / "gambar_pengganti.h", pustaka(v)):
        st = p.stat()
        h.update(("%s:%d:%d" % (p.name, st.st_size, int(st.st_mtime))).encode())
    return h.digest()


def bersihkan_pesan(teks: str, tmp: str) -> str:
    teks = teks.replace(tmp + "/", "").replace(str(AKAR) + "/", "").replace(str(EMSDK), "emsdk")
    return teks[-4000:]


def pangkas_cache() -> None:
    build = sorted((p for p in CACHE.iterdir() if POLA_HASH.match(p.name)),
                   key=lambda p: p.stat().st_mtime, reverse=True)
    for p in build[SIMPAN_BUILD:]:
        shutil.rmtree(p, ignore_errors=True)


def bangun(proyek: bytes) -> Tuple[int, Dict[str, object]]:
    if not NODE:
        return 503, {"galat": "node tidak ditemukan di server"}
    CACHE.mkdir(parents=True, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix="tmp-", dir=str(CACHE))
    try:
        r = subprocess.run([NODE, str(SIM / "gen.js"), "json", "-", tmp], input=proyek,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
        if r.returncode != 0:
            return 400, {"galat": bersihkan_pesan(r.stderr.decode("utf-8", "replace"), tmp)}

        t = Path(tmp)
        ui_c = (t / "ui.c").read_bytes()
        ui_h = (t / "ui.h").read_bytes()
        layar = json.loads((t / "layar.json").read_text())
        v = layar["ver"]
        if not pustaka(v).exists():
            return 503, {"galat": "pustaka LVGL %s untuk WebAssembly belum dibangun; jalankan web/siapkan.sh" % v}

        sidik = hashlib.sha256(ui_c + b"\0" + ui_h + b"\0" + json.dumps(layar, sort_keys=True).encode()
                               + sidik_alat(v)).hexdigest()[:24]
        tujuan = CACHE / sidik
        hasil = {"url": "sim/%s/" % sidik, "ver": v, "w": layar["w"], "h": layar["h"]}
        if (tujuan / "index.wasm").exists():
            os.utime(str(tujuan))
            hasil["cache"] = True
            return 200, hasil

        # Setiap nama gambar di ui.h diberi gambar pengganti agar bisa di-link.
        nama_gambar = re.findall(r"LV_(?:IMAGE|IMG)_DECLARE\((\w+)\)", ui_h.decode())
        (t / "gambar.c").write_text('#include "gambar_pengganti.h"\n'
                                    + "".join("GAMBAR(%s)\n" % n for n in nama_gambar))

        perintah = [
            str(EMCC), "-O2", "-DLV_CONF_INCLUDE_SIMPLE",
            "-I" + str(SIM / ("conf" + v)), "-I" + str(SIM / "lib" / ("lvgl" + v)), "-I" + str(SIM), "-I" + tmp,
            "-DLEBAR=%d" % layar["w"], "-DTINGGI=%d" % layar["h"],
            "-sUSE_SDL=2", "-sALLOW_MEMORY_GROWTH=1", "-sENVIRONMENT=web",
            "--shell-file", str(SIM / "web_shell.html"),
            str(SIM / "web_main.c"), str(t / "ui.c"), str(t / "gambar.c"), str(pustaka(v)),
            "-o", str(t / "index.html"),
        ]
        mulai = time.time()
        with kunci_build:
            r = subprocess.run(perintah, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                               timeout=300, env=env_emcc(), cwd=tmp)
        if r.returncode != 0:
            return 422, {"galat": bersihkan_pesan(r.stderr.decode("utf-8", "replace"), tmp)}

        tujuan.mkdir()
        for f in BERKAS_SIM:
            shutil.move(str(t / f), str(tujuan / f))
        hasil["detik"] = round(time.time() - mulai, 1)
        pangkas_cache()
        return 200, hasil
    except subprocess.TimeoutExpired:
        return 504, {"galat": "kompilasi melebihi batas waktu"}
    except FileExistsError:
        return 200, hasil  # permintaan paralel dengan proyek sama sudah selesai lebih dulu
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


class Penangan(BaseHTTPRequestHandler):
    server_version = "lvgl-designer"

    def log_message(self, fmt, *args):
        sys.stderr.write("%s %s\n" % (self.address_string(), fmt % args))

    def kirim(self, kode: int, isi: bytes, jenis: str, simpan: bool = False) -> None:
        self.send_response(kode)
        self.send_header("Content-Type", jenis)
        self.send_header("Content-Length", str(len(isi)))
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Cache-Control", "public, max-age=31536000, immutable" if simpan else "no-cache")
        self.end_headers()
        self.wfile.write(isi)

    def json(self, kode: int, data: Dict[str, object]) -> None:
        self.kirim(kode, json.dumps(data, ensure_ascii=False).encode(), "application/json; charset=utf-8")

    def do_GET(self):
        jalur = self.path.split("?", 1)[0]
        if jalur in ("/", "/index.html"):
            return self.kirim(200, (AKAR / "index.html").read_bytes(), "text/html; charset=utf-8")
        if jalur == "/api/status":
            return self.json(200, status())
        bagian = jalur.strip("/").split("/")
        if len(bagian) in (2, 3) and bagian[0] == "sim" and POLA_HASH.match(bagian[1]):
            nama = bagian[2] if len(bagian) == 3 and bagian[2] else "index.html"
            p = CACHE / bagian[1] / nama
            if nama in BERKAS_SIM and p.is_file():
                return self.kirim(200, p.read_bytes(), BERKAS_SIM[nama], simpan=nama != "index.html")
        self.json(404, {"galat": "tidak ditemukan"})

    def do_POST(self):
        if self.path != "/api/jalankan":
            return self.json(404, {"galat": "tidak ditemukan"})
        try:
            n = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            n = -1
        if n <= 0 or n > MAKS_BODY:
            return self.json(413, {"galat": "proyek kosong atau lebih dari 1 MB"})
        kode, data = bangun(self.rfile.read(n))
        self.json(kode, data)


def main() -> None:
    CACHE.mkdir(parents=True, exist_ok=True)
    for p in CACHE.glob("tmp-*"):
        shutil.rmtree(str(p), ignore_errors=True)
    s = status()
    print("LVGL designer di http://%s:%d  (%s)" % (HOST, PORT, ", ".join("%s=%s" % kv for kv in s.items())),
          flush=True)
    ThreadingHTTPServer((HOST, PORT), Penangan).serve_forever()


if __name__ == "__main__":
    main()
