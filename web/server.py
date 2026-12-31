#!/usr/bin/env python3
"""Server LVGL UI designer dengan simulator WebAssembly.

    GET  /                  designer (index.html)
    GET  /api/status        apakah emcc dan pustaka LVGL wasm siap
    POST /api/jalankan      body: JSON proyek -> {"url": "sim/<hash>/"} atau {"galat": ...}
    GET  /sim/<hash>/...    hasil build (index.html, index.js, index.wasm)
    GET  /mesin/<8|9>/...   simulator siap pakai: membaca JSON proyek, tanpa kompilasi

    Khusus dari komputer ini sendiri (localhost), lihat boleh_lokal():
    GET  /api/board         profil board (aset/papan.json) dan port USB
    POST /api/upload        {"proyek":…, "papan":…, "port":…} -> mulai build + flash
    GET  /api/upload        keadaan dan log upload terakhir

Server tidak pernah menerima kode C. Ia menerima JSON proyek, yang
divalidasi dan diubah jadi ui.c oleh sim/gen.js (generator yang sama dengan
designer), lalu dikompilasi dengan Emscripten dan di-link ke pustaka LVGL
yang sudah dibangun sekali oleh web/siapkan.sh. Build yang sama di-cache
berdasarkan hash kode, jadi menekan Jalankan dua kali tanpa perubahan instan.

Pengaturan lewat env: LVGL_HOST (bawaan 0.0.0.0, di Windows 127.0.0.1),
LVGL_PORT (8850), EMSDK (~/emsdk), PIO (lokasi pio bila tidak ditemukan).
"""
import base64
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Dict, List, Optional, Tuple

AKAR = Path(__file__).resolve().parent.parent
SIM = AKAR / "sim"
CACHE = AKAR / "web" / "cache"
EMSDK = Path(os.environ.get("EMSDK", str(Path.home() / "emsdk")))
WINDOWS = os.name == "nt"
EMCC = EMSDK / "upstream" / "emscripten" / ("emcc.bat" if WINDOWS else "emcc")
HOST = os.environ.get("LVGL_HOST", "127.0.0.1" if WINDOWS else "0.0.0.0")
PORT = int(os.environ.get("LVGL_PORT", "8850"))

MAKS_BODY = 1 << 20          # 1 MB JSON proyek
MAKS_GAMBAR = 6 << 20        # ukuran partisi gambar di board
SIMPAN_BUILD = 40            # build lama di luar ini dihapus
POLA_HASH = re.compile(r"^[0-9a-f]{24}$")
ASET_DIR = AKAR / "aset"
ASET = {"logo.svg": "image/svg+xml", "Montserrat-Medium.ttf": "font/ttf", "gambar.js": "text/javascript; charset=utf-8",
        "papan.json": "application/json", "ui_hubungan.c": "text/plain; charset=utf-8", "ui_hubungan.h": "text/plain; charset=utf-8",
        "ui_efek.c": "text/plain; charset=utf-8", "ui_efek.h": "text/plain; charset=utf-8",
        "ui_widget.c": "text/plain; charset=utf-8", "ui_widget.h": "text/plain; charset=utf-8",
        "ui_io.cpp": "text/plain; charset=utf-8", "editor.js": "text/javascript; charset=utf-8", "editor.css": "text/css; charset=utf-8"}
# Untuk ekspor desain yang memakai logika Lua.
ASET_LUA = {"ui_lua.c": AKAR / "mesin" / "build" / "ui_lua.c", "logika.h": AKAR / "mesin" / "logika.h"}
BERKAS_SIM = {
    "index.html": "text/html; charset=utf-8",
    "index.js": "text/javascript; charset=utf-8",
    "index.wasm": "application/wasm",
}

# Satu kompilasi dalam satu waktu: Jetson dipakai juga untuk layanan lain.
kunci_build = threading.Lock()

MESIN = AKAR / "mesin"
FIRMWARE = AKAR / "firmware" / "esp32s3-800x480"  # satu sumber untuk semua board; bedanya env PlatformIO
PAPAN = json.loads((ASET_DIR / "papan.json").read_text(encoding="utf-8"))
kunci_upload = threading.Lock()
upload = {"jalan": False, "ok": None, "tahap": "", "log": ""}  # type: Dict[str, object]


def cari_node() -> Optional[str]:
    kandidat = [shutil.which("node"), str(Path.home() / ".local" / "bin" / "node")]
    kandidat += sorted(str(p) for p in EMSDK.glob("node/*/bin/node*"))
    for k in kandidat:
        if k and os.access(k, os.X_OK):
            return k
    return None


NODE = cari_node()


def cari_pio() -> Optional[str]:
    penv = Path.home() / ".platformio" / "penv"
    for k in (os.environ.get("PIO"), str(penv / "Scripts" / "pio.exe"), str(penv / "bin" / "pio"), shutil.which("pio")):
        if k and os.path.isfile(k):
            return k
    return None


PIO = cari_pio()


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
    for p in (SIM / "web_main.c", SIM / "web_shell.html", SIM / "gambar_pengganti.h", ASET_DIR / "ui_hubungan.c", ASET_DIR / "ui_efek.c", ASET_DIR / "ui_widget.c", pustaka(v)):
        st = p.stat()
        h.update(("%s:%d:%d" % (p.name, st.st_size, int(st.st_mtime))).encode())
    return h.digest()


def bersihkan_pesan(teks: str, tmp: str) -> str:
    for awal in (tmp, str(AKAR)):
        teks = teks.replace(awal + os.sep, "").replace(awal.replace(os.sep, "/") + "/", "")
    teks = teks.replace(str(EMSDK), "emsdk")
    return teks[-4000:]


def pangkas_cache() -> None:
    build = sorted((p for p in CACHE.iterdir() if POLA_HASH.match(p.name)),
                   key=lambda p: p.stat().st_mtime, reverse=True)
    for p in build[SIMPAN_BUILD:]:
        shutil.rmtree(p, ignore_errors=True)


def buat_ui(proyek: bytes, t: Path) -> Optional[str]:
    """Validasi proyek dan tulis ui.c, ui.h, layar.json, gambar.c ke t. Mengembalikan pesan galat."""
    r = subprocess.run([str(NODE), str(SIM / "gen.js"), "json", "-", str(t)], input=proyek,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
    if r.returncode != 0:
        return bersihkan_pesan(r.stderr.decode("utf-8", "replace"), str(t))
    # Setiap nama gambar di ui.h diberi gambar pengganti agar bisa di-link.
    nama_gambar = re.findall(r"LV_(?:IMAGE|IMG)_DECLARE\((\w+)\)", (t / "ui.h").read_text(encoding="utf-8"))
    lib = t / "ui_gambar.c"  # ada bila desain memakai gradasi
    isi = lib.read_text(encoding="utf-8") if lib.exists() else ""
    ada = set(re.findall(r"_dsc_t (\w+) =", isi))
    (t / "gambar.c").write_text('#include "gambar_pengganti.h"\n'
                                + "".join("GAMBAR(%s)\n" % n for n in nama_gambar if n not in ada) + isi, encoding="utf-8")
    return None


def bangun(proyek: bytes) -> Tuple[int, Dict[str, object]]:
    if not NODE:
        return 503, {"galat": "node tidak ditemukan di server"}
    CACHE.mkdir(parents=True, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix="tmp-", dir=str(CACHE))
    try:
        t = Path(tmp)
        galat = buat_ui(proyek, t)
        if galat:
            return 400, {"galat": galat}

        if json.loads((t / "proyek.json").read_text(encoding="utf-8")).get("logika"):
            return 400, {"galat": "desain dengan logika Lua butuh simulator siap pakai; jalankan %s" % ("python web/siapkan.py" if WINDOWS else "web/siapkan.sh")}
        ui_c = b"\0".join(p.read_bytes() for p in sorted(t.glob("ui*.c")))
        ui_h = (t / "ui.h").read_bytes()
        layar = json.loads((t / "layar.json").read_text())
        v = layar["ver"]
        if not pustaka(v).exists():
            return 503, {"galat": "pustaka LVGL %s untuk WebAssembly belum dibangun; jalankan %s"
                         % (v, "python web/siapkan.py" if WINDOWS else "web/siapkan.sh")}

        sidik = hashlib.sha256(ui_c + b"\0" + ui_h + b"\0" + json.dumps(layar, sort_keys=True).encode()
                               + sidik_alat(v)).hexdigest()[:24]
        tujuan = CACHE / sidik
        hasil = {"url": "sim/%s/" % sidik, "ver": v, "w": layar["w"], "h": layar["h"]}
        if (tujuan / "index.wasm").exists():
            os.utime(str(tujuan))
            hasil["cache"] = True
            return 200, hasil

        perintah = [
            str(EMCC), "-O2", "-DLV_CONF_INCLUDE_SIMPLE",
            "-I" + str(SIM / ("conf" + v)), "-I" + str(SIM / "lib" / ("lvgl" + v)), "-I" + str(SIM), "-I" + str(ASET_DIR), "-I" + tmp,
            "-DLEBAR=%d" % layar["w"], "-DTINGGI=%d" % layar["h"],
            "-sUSE_SDL=2", "-sALLOW_MEMORY_GROWTH=1", "-sENVIRONMENT=web",
            "--shell-file", str(SIM / "web_shell.html"),
            str(SIM / "web_main.c"), str(t / "ui_semua.c"), str(t / "gambar.c"), str(ASET_DIR / "ui_hubungan.c"), str(ASET_DIR / "ui_efek.c"), str(ASET_DIR / "ui_widget.c"), str(pustaka(v)),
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


# ---------- upload ke board ----------
def daftar_port() -> List[Dict[str, str]]:
    """Port serial USB saja; port Bluetooth dilewati."""
    if not PIO:
        return []
    r = subprocess.run([PIO, "device", "list", "--serial", "--json-output"],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
    try:
        semua = json.loads(r.stdout.decode("utf-8", "replace"))
    except ValueError:
        return []
    return [{"port": p["port"], "nama": p["description"]} for p in semua if p.get("hwid", "").startswith("USB")]


def catat(teks: str) -> None:
    upload["log"] = (str(upload["log"]) + teks)[-60000:]


def jalankan_catat(perintah: List[str]) -> bool:
    env = dict(os.environ, PYTHONIOENCODING="utf-8", PYTHONUTF8="1", PLATFORMIO_NO_ANSI="1", PYTHONUNBUFFERED="1")
    proses = subprocess.Popen(perintah, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env)
    batas = threading.Timer(1800, proses.kill)
    batas.start()
    try:
        for baris in proses.stdout:
            catat(bersihkan_pesan(baris.decode("utf-8", "replace"), str(AKAR)))
        return proses.wait() == 0
    finally:
        batas.cancel()


def firmware_usang(dir_fw: Path, hasil: Path) -> bool:
    if not hasil.exists():
        return True
    sumber = [MESIN / "mesin.c", MESIN / "mesin.h", MESIN / "cJSON.c", MESIN / "logika.c", dir_fw / "platformio.ini", *dir_fw.glob("partisi-mesin*.csv")]
    sumber += list(ASET_DIR.glob("ui_*.c*")) + list(ASET_DIR.glob("ui_*.h")) + list((MESIN / "lua").glob("*.[ch]"))
    sumber += list((dir_fw / "include").glob("*.h")) + list((dir_fw / "src").glob("*.*"))
    return max(p.stat().st_mtime for p in sumber) > hasil.stat().st_mtime


def kerjakan_upload(dir_fw: Path, papan: Dict[str, object], desain: bytes, gambar: bytes, port: str) -> None:
    ok = False
    tmp = Path(tempfile.mkdtemp(prefix="tmp-", dir=str(CACHE)))
    try:
        hasil = dir_fw / ".pio" / "build" / str(papan["env"])
        if firmware_usang(dir_fw, hasil / "firmware.bin"):
            upload["tahap"] = "Menyiapkan firmware (sekali saja)"
            if not jalankan_catat([str(PIO), "run", "-d", str(dir_fw), "-e", str(papan["env"])]):
                return
            os.utime(str(hasil / "firmware.bin"))
        upload["tahap"] = "Menulis ke board di " + port
        # Kepala 16 byte: dibaca firmware di src/main_mesin.cpp.
        (tmp / "desain.bin").write_bytes(struct.pack("<4sIII", b"BTRD", 1, len(desain), zlib.crc32(desain)) + desain)
        (tmp / "gambar.bin").write_bytes(gambar)
        python_pio = next(p for p in (Path(str(PIO)).with_name("python.exe"), Path(str(PIO)).with_name("python")) if p.exists())
        ok = jalankan_catat([str(python_pio), str(AKAR / "web" / "flash.py"), port, str(hasil), str(tmp / "desain.bin"),
                             str(tmp / "gambar.bin"), str(papan["flash"])])
    except Exception as e:  # utas latar: galat harus sampai ke pengguna
        catat("\n%s: %s\n" % (type(e).__name__, e))
    finally:
        shutil.rmtree(str(tmp), ignore_errors=True)
        upload.update(jalan=False, ok=ok, tahap="Selesai" if ok else "Gagal")
        kunci_upload.release()


def mulai_upload(isi: bytes) -> Tuple[int, Dict[str, object]]:
    if not PIO:
        return 503, {"galat": "PlatformIO tidak ditemukan. Pasang PlatformIO, atau isi env PIO."}
    if not NODE:
        return 503, {"galat": "node tidak ditemukan"}
    try:
        d = json.loads(isi.decode("utf-8"))
        proyek, id_papan, port = d["proyek"], str(d["papan"]), str(d["port"])
        gambar = base64.b64decode(d["gambar"], validate=True)
    except (ValueError, KeyError, TypeError):
        return 400, {"galat": "permintaan tidak lengkap"}
    if len(gambar) < 32 or gambar[:4] != b"BTRG":
        return 400, {"galat": "paket gambar rusak"}
    if len(gambar) > MAKS_GAMBAR:
        return 400, {"galat": "gambar di desain ini melebihi 6 MB; kurangi jumlah atau ukurannya"}
    papan = PAPAN.get(id_papan)
    if not papan:
        return 400, {"galat": "board tidak dikenal"}
    if len(gambar) > papan["gambar"]:
        return 400, {"galat": "gambar di desain ini %.1f MB, board ini hanya muat %.1f MB" % (len(gambar) / 1048576, papan["gambar"] / 1048576)}
    if port not in [p["port"] for p in daftar_port()]:
        return 400, {"galat": "port %s tidak ditemukan; periksa kabel USB" % port[:40]}
    if not kunci_upload.acquire(blocking=False):
        return 409, {"galat": "upload lain masih berjalan"}
    diserahkan = False
    CACHE.mkdir(parents=True, exist_ok=True)
    tmp = Path(tempfile.mkdtemp(prefix="tmp-", dir=str(CACHE)))
    try:
        galat = buat_ui(json.dumps(proyek).encode(), tmp)
        if galat:
            return 400, {"galat": galat}
        layar = json.loads((tmp / "layar.json").read_text())
        if (layar["ver"], layar["w"], layar["h"]) != (papan["ver"], papan["w"], papan["h"]):
            return 400, {"galat": "desain harus LVGL v%s ukuran %dx%d untuk board ini"
                                  % (papan["ver"], papan["w"], papan["h"])}
        desain = (tmp / "proyek.json").read_bytes()
        upload.update(jalan=True, ok=None, tahap="Memulai", log="")
        threading.Thread(target=kerjakan_upload, args=(FIRMWARE, papan, desain, gambar, port), daemon=True).start()
        diserahkan = True
        return 202, {"mulai": True}
    finally:
        shutil.rmtree(str(tmp), ignore_errors=True)
        if not diserahkan:
            kunci_upload.release()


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

    def boleh_lokal(self) -> bool:
        """Flash board hanya dari halaman designer di komputer ini.

        Alamat klien menolak perangkat lain di jaringan. Host dan Origin
        menolak situs lain yang dibuka di peramban yang sama (CSRF dan
        DNS rebinding).
        """
        host = self.headers.get("Host", "")
        asal = self.headers.get("Origin")
        return (self.client_address[0] in ("127.0.0.1", "::1")
                and host in ("localhost:%d" % PORT, "127.0.0.1:%d" % PORT)
                and asal in (None, "http://" + host))

    def do_GET(self):
        jalur = self.path.split("?", 1)[0]
        if jalur in ("/api/board", "/api/upload"):
            if not self.boleh_lokal():
                return self.json(403, {"galat": "upload hanya bisa dari komputer tempat server berjalan (http://localhost:%d)" % PORT})
            if jalur == "/api/upload":
                return self.json(200, upload)
            return self.json(200, {"pio": bool(PIO), "papan": PAPAN, "port": daftar_port()})
        if jalur in ("/", "/index.html"):
            return self.kirim(200, (AKAR / "index.html").read_bytes(), "text/html; charset=utf-8")
        if jalur == "/api/status":
            return self.json(200, status())
        bagian = jalur.strip("/").split("/")
        if len(bagian) == 2 and bagian[0] == "aset" and bagian[1] in ASET:
            return self.kirim(200, (AKAR / "aset" / bagian[1]).read_bytes(), ASET[bagian[1]])
        if len(bagian) == 2 and bagian[0] == "aset" and bagian[1] in ASET_LUA and ASET_LUA[bagian[1]].is_file():
            return self.kirim(200, ASET_LUA[bagian[1]].read_bytes(), "text/plain; charset=utf-8")
        if len(bagian) == 3 and bagian[:2] == ["mesin", "periksa"] and bagian[2] in ("periksa.js", "periksa.wasm"):
            p = MESIN / "build" / "periksa" / bagian[2]
            if p.is_file():
                return self.kirim(200, p.read_bytes(), BERKAS_SIM[bagian[2].replace("periksa", "index")])
        if len(bagian) == 3 and bagian[0] == "mesin" and bagian[1] in ("8", "9") and bagian[2] in BERKAS_SIM:
            p = MESIN / "build" / ("web-v" + bagian[1]) / bagian[2]
            if p.is_file():
                return self.kirim(200, p.read_bytes(), BERKAS_SIM[bagian[2]])
        if len(bagian) in (2, 3) and bagian[0] == "sim" and POLA_HASH.match(bagian[1]):
            nama = bagian[2] if len(bagian) == 3 and bagian[2] else "index.html"
            p = CACHE / bagian[1] / nama
            if nama in BERKAS_SIM and p.is_file():
                return self.kirim(200, p.read_bytes(), BERKAS_SIM[nama], simpan=nama != "index.html")
        self.json(404, {"galat": "tidak ditemukan"})

    def do_POST(self):
        if self.path not in ("/api/jalankan", "/api/upload"):
            return self.json(404, {"galat": "tidak ditemukan"})
        try:
            n = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            n = -1
        if n <= 0 or n > MAKS_BODY + (MAKS_GAMBAR * 4 // 3 + 4 if self.path == "/api/upload" else 0):
            return self.json(413, {"galat": "proyek kosong atau terlalu besar"})
        isi = self.rfile.read(n)
        if self.path == "/api/upload":
            if not self.boleh_lokal() or not self.headers.get("Content-Type", "").startswith("application/json"):
                return self.json(403, {"galat": "upload hanya bisa dari komputer tempat server berjalan"})
            kode, data = mulai_upload(isi)
        else:
            kode, data = bangun(isi)
        self.json(kode, data)


def main() -> None:
    CACHE.mkdir(parents=True, exist_ok=True)
    for p in CACHE.glob("tmp-*"):
        shutil.rmtree(str(p), ignore_errors=True)
    s = status()
    s["pio"] = bool(PIO)
    print("LVGL designer di http://%s:%d  (%s)" % (HOST, PORT, ", ".join("%s=%s" % kv for kv in s.items())),
          flush=True)
    ThreadingHTTPServer((HOST, PORT), Penangan).serve_forever()


if __name__ == "__main__":
    main()
