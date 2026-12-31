#!/usr/bin/env python3
"""Kumpulkan bahan aplikasi desktop sebelum `cargo tauri build` / `cargo tauri dev`.

    aplikasi/dist/           halaman designer + simulator siap pakai
    aplikasi/bahan/<papan>/  firmware siap pakai, ditanam ke dalam aplikasi

Butuh simulator sudah dibangun (web/siapkan.py atau siapkan.sh) dan PlatformIO.
"""
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

DIR = Path(__file__).resolve().parent
AKAR = DIR.parent
sys.path.insert(0, str(AKAR / "web"))


def tampilan():
    dist = DIR / "dist"
    if dist.exists():
        shutil.rmtree(str(dist))
    dist.mkdir()
    shutil.copy(str(AKAR / "index.html"), str(dist))
    shutil.copytree(str(AKAR / "aset"), str(dist / "aset"))
    for v in ("8", "9"):
        shutil.copytree(str(AKAR / "mesin" / "build" / ("web-v" + v)), str(dist / "mesin" / v))
    for p in (AKAR / "mesin" / "build" / "ui_lua.c", AKAR / "mesin" / "logika.h"):
        shutil.copy(str(p), str(dist / "aset"))
    shutil.copytree(str(AKAR / "mesin" / "build" / "periksa"), str(dist / "mesin" / "periksa"))


def firmware():
    from server import PIO
    if not PIO:
        raise SystemExit("PlatformIO tidak ditemukan")
    proyek = AKAR / "firmware" / "esp32s3-800x480"
    for papan, p in json.loads((AKAR / "aset" / "papan.json").read_text(encoding="utf-8")).items():
        subprocess.run([PIO, "run", "-s", "-d", str(proyek), "-e", p["env"]], check=True)
        # esptool memakai pustaka dari Python milik PlatformIO.
        python = next(q for q in (Path(PIO).with_name(n) for n in ("python.exe", "python")) if q.exists())
        subprocess.run([str(python), str(Path(__file__)), "bagian", str(proyek / ".pio" / "build" / p["env"]),
                        str(DIR / "bahan" / papan), p["flash"]], check=True)


def bagian(build, keluar, flash):
    from flash import bagian_firmware
    keluar.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        for (alamat, berkas), nama in zip(bagian_firmware(build, tmp, flash), ("boot", "partisi", "otadata", "firmware")):
            shutil.copy(berkas, str(keluar / (nama + ".bin")))


if __name__ == "__main__":
    if sys.argv[1:2] == ["bagian"]:
        bagian(Path(sys.argv[2]), Path(sys.argv[3]), sys.argv[4])
    else:
        tampilan()
        firmware()
        print("Bahan siap.")
