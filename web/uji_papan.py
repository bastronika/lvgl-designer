"""Daftar board di aset/papan.json harus cocok dengan pin dan partisi di firmware."""
import configparser
import json
import re
from pathlib import Path

AKAR = Path(__file__).resolve().parent.parent
FW = AKAR / "firmware" / "esp32s3-800x480"
CADANGAN = set(range(26, 38)) | {19, 20, 43, 44}  # flash, PSRAM OPI, USB, UART0
isi = (FW / "src" / "papan.h").read_text(encoding="utf-8")
isi = re.sub(r"/\*.*?\*/", "", isi, flags=re.S)
_, waveshare, panlee, bawaan = re.split(r"#if defined\(PAPAN_WAVESHARE\)|#elif defined\(PAPAN_PANLEE\)|#else", isi)
BLOK = {"mesin": bawaan, "waveshare": waveshare, "panlee": panlee}
ini = configparser.ConfigParser(interpolation=None, inline_comment_prefixes=None)
ini.read(FW / "platformio.ini", encoding="utf-8")

for id_, p in json.loads((AKAR / "aset" / "papan.json").read_text(encoding="utf-8")).items():
    blok = BLOK[p["env"]]
    makro = dict(re.findall(r"#define (\w+)(?:\(p, keluar\))? +(.+)", blok))
    layar = [int(x) for x in makro["PIN_RGB"].split(",")]
    assert len(layar) == 20 and len(set(layar)) == 20, id_ + ": pin layar kembar"
    lain = [int(v) for k, v in makro.items() if re.match(r"PIN_(BACKLIGHT|SENTUH)", k) and int(v) >= 0]
    terpakai = set(layar) | set(lain)
    assert len(terpakai) == 20 + len(lain), id_ + ": pin sentuh atau backlight sama dengan pin layar"
    aturan = makro["PIN_BOLEH"].split("//")[0].replace("&&", " and ").replace("||", " or ").replace("!", " not ")
    for pin in range(49):
        keluar, masuk = (bool(eval(aturan, {"p": pin, "keluar": k})) for k in (True, False))
        assert keluar == (pin in p["pin"]), "%s: GPIO %d berbeda di papan.h" % (id_, pin)
        assert masuk == (pin in p["pin"] + p["pin_masuk"]), "%s: GPIO %d (masuk) berbeda di papan.h" % (id_, pin)
        assert not (masuk and pin in terpakai | (CADANGAN - set(lain))), "%s: GPIO %d sudah dipakai" % (id_, pin)
    env = ini["env:" + p["env"]]
    csv = (FW / env.get("board_build.partitions", "partisi-mesin.csv")).read_text(encoding="utf-8")
    alamat, ukuran = (int(x, 16) for x in re.findall(r"0x\w+", re.search(r"^gambar,.*", csv, re.M).group(0))[-2:])
    assert ukuran == p["gambar"] and alamat + ukuran <= int(p["flash"][:-2]) << 20, id_ + ": partisi gambar"
    assert env.get("board_build.flash_size", "16MB") == p["flash"], id_ + ": ukuran flash"
    print("ok    ", id_)
print("SEMUA LULUS")
