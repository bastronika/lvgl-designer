#!/usr/bin/env python3
"""Gabungkan Lua dan logika.c menjadi satu berkas ui_lua.c untuk ekspor kode C,
supaya proyek pengguna cukup menambah satu berkas dan bukan puluhan.

    python mesin/gabung.py [keluaran]      bawaan mesin/build/ui_lua.c
"""
import re
import sys
from pathlib import Path

DIR = Path(__file__).resolve().parent
LUA = DIR / "lua"
SISTEM = "assert ctype errno float limits locale math setjmp signal stdarg stddef stdint stdio stdlib string time".split()
# Urutan sama dengan onelua.c milik Lua.
INTI = ("lzio lctype lopcodes lmem lundump ldump lstate lgc llex lcode lparser ldebug lfunc lobject ltm lstring ltable ldo lvm lapi "
        "lauxlib lbaselib lmathlib lstrlib ltablib").split()


def bantu():
    """gaya_c_lua.h: gaya_c.lua sebagai teks C tanpa komentar dan lekukan."""
    baris = [b.strip() for b in (DIR / "gaya_c.lua").read_text(encoding="utf-8").splitlines()]
    isi = "/* Dibuat dari gaya_c.lua oleh gabung.py; jangan diubah. */\nstatic const char GAYA_C_LUA[] =\n" + "\n".join(
        '"%s\\n"' % ("" if b.startswith("--") else b.replace("\\", "\\\\").replace('"', '\\"')) for b in baris) + ";\n"
    p = DIR / "gaya_c_lua.h"
    if not p.exists() or p.read_text(encoding="utf-8") != isi:
        p.write_text(isi, encoding="utf-8", newline="\n")


def gabung():
    bantu()
    sudah = set()

    def isi(p):
        def ganti(m):
            nama = m.group(1)
            if nama in ("gaya_c.h", "gaya_c_lua.h"):
                return isi(DIR / nama)
            if not (LUA / nama).exists():
                return m.group(0)
            if nama in sudah:
                return ""
            sudah.add(nama)
            return isi(LUA / nama)
        teks = p.read_text(encoding="utf-8").replace('"lua/', '"')
        return re.sub(r'^#\s*include\s+"([^"]+)".*$', ganti, teks, flags=re.M)

    awal = """/* ui_lua.c: Lua 5.4 (MIT, hak cipta di bagian lua.h) dan penjalan logika dari
 * Bastronika LVGL Designer dalam satu berkas. Dibuat otomatis; jangan diubah. */
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif
#define LUA_CORE
#define LUA_LIB
"""
    sudah.add("lprefix.h")
    b = [awal, isi(LUA / "lprefix.h")] + ["#include <%s.h>\n" % s for s in SISTEM]
    sudah.add("luaconf.h")
    b += [isi(LUA / "luaconf.h"), "#undef LUAI_FUNC\n#undef LUAI_DDEC\n#undef LUAI_DDEF\n#undef LUA_API\n#undef LUALIB_API\n#undef LUAMOD_API\n"
          "#define LUAI_FUNC static\n#define LUAI_DDEC(def)\n#define LUAI_DDEF static\n#define LUA_API static\n#define LUALIB_API static\n#define LUAMOD_API static\n"]
    b += [isi(LUA / (n + ".c")) for n in INTI]
    b.append(isi(DIR / "logika.c"))
    return "\n".join(b)


if __name__ == "__main__":
    keluar = Path(sys.argv[1]) if len(sys.argv) > 1 else DIR / "build" / "ui_lua.c"
    keluar.parent.mkdir(parents=True, exist_ok=True)
    keluar.write_text(gabung(), encoding="utf-8", newline="\n")
