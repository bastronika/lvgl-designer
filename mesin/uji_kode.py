#!/usr/bin/env python3
"""Uji ekspor kode C: tiap berkas dikompilasi sendiri-sendiri dengan peringatan sebagai
galat, lalu desain berlogika di-link dari berkas ekspornya saja dan dijalankan.

    python mesin/uji_kode.py
"""
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

AKAR = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(AKAR / "web"))
from server import EMCC, NODE, SIM, env_emcc, pustaka  # noqa: E402
from gabung import gabung  # noqa: E402

UTAMA = r"""
#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "logika.h"
static uint8_t buf[480 * 320 * 4];
static uint32_t waktu;
static char hasil[512];
void logika_lapor(bool galat, const char * t) { snprintf(hasil + strlen(hasil), sizeof(hasil) - strlen(hasil), "%s%s\n", galat ? "GALAT " : "", t); }
uint32_t SDL_GetTicks(void) { return waktu; } /* dipakai lv_conf.h LVGL 8 */

#if LVGL_VERSION_MAJOR >= 9
static void siram(lv_display_t * d, const lv_area_t * a, uint8_t * p) { (void)a; (void)p; lv_display_flush_ready(d); }
#else
static void siram(lv_disp_drv_t * d, const lv_area_t * a, lv_color_t * p) { (void)a; (void)p; lv_disp_flush_ready(d); }
#endif
int main(void)
{
    lv_init();
#if LVGL_VERSION_MAJOR >= 9
    lv_tick_set_cb(SDL_GetTicks);
    lv_display_t * d = lv_display_create(480, 320);
    lv_display_set_buffers(d, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(d, siram);
#else

    static lv_disp_draw_buf_t db; static lv_disp_drv_t dr;
    lv_disp_draw_buf_init(&db, buf, NULL, 480 * 320); lv_disp_drv_init(&dr);
    dr.hor_res = 480; dr.ver_res = 320; dr.draw_buf = &db; dr.flush_cb = siram; lv_disp_drv_register(&dr);
#endif
    ui_init();
    for(int i = 0; i < 100; i++) { waktu += 5; lv_timer_handler(); }
    const char * harus = "c \"12\" true\n\xc3\xa9 \"8\" ?\?= \\\n";
    if(strcmp(hasil, harus) || lv_scr_act() != ui_utama) { printf("hasil '%s', seharusnya '%s'\n", hasil, harus); return 1; }
    return 0;
}
"""


def uji(tugas):
    v, mode, kerja = tugas
    d = Path(kerja) / (mode + v)
    d.mkdir()
    subprocess.run([NODE, str(SIM / "gen.js"), mode, v, str(d)], check=True, stdout=subprocess.DEVNULL)
    aset = ["ui_hubungan.c", "ui_efek.c", "ui_widget.c"]
    for n in aset + ["ui_hubungan.h", "ui_efek.h", "ui_widget.h"]:
        shutil.copy(str(AKAR / "aset" / n), str(d))
    shutil.copy(str(AKAR / "mesin" / "logika.h"), str(d))
    buatan = [p for p in sorted(d.glob("ui*.c")) if p.name not in aset + ["ui_semua.c"]]
    if mode == "logika":
        (d / "ui_lua.c").write_text(gabung(), encoding="utf-8")
        (d / "utama.c").write_text(UTAMA, encoding="utf-8")
        buatan.append(d / "ui_lua.c")
    flag = ["-O1", "-DLV_CONF_INCLUDE_SIMPLE", "-I" + str(SIM / ("conf" + v)), "-isystem", str(SIM / "lib" / ("lvgl" + v)), "-I" + str(SIM), "-I" + str(d), "-sUSE_SDL=2"]
    pesan = ""

    def jalan(p):
        return subprocess.run([str(x) for x in p], env=env_emcc(), cwd=str(d), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
    r = jalan([EMCC, *flag, "-Wall", "-Wextra", "-Werror", "-c", *buatan])
    pesan += r.stdout.decode("utf-8", "replace")
    if r.returncode == 0 and mode == "logika":
        r = jalan([EMCC, *flag, "-sALLOW_MEMORY_GROWTH=1", "-sENVIRONMENT=node", "-sSTACK_SIZE=1MB", "-sEXIT_RUNTIME=1", d / "utama.c",
                   *[p.with_suffix(".o") for p in buatan], *[d / n for n in aset], pustaka(v), "-o", d / "uji.js"])
        pesan += r.stdout.decode("utf-8", "replace")
        if r.returncode == 0:
            r = jalan([NODE, d / "uji.js"])
            pesan += r.stdout.decode("utf-8", "replace")
    return "LVGL %s %s, %d berkas" % (v, mode, len(buatan)), r.returncode == 0, pesan[-3000:]


def main():
    gagal = 0
    with tempfile.TemporaryDirectory(prefix="uji-kode-") as kerja, ThreadPoolExecutor(min(6, os.cpu_count() or 2)) as k:
        for nama, ok, pesan in k.map(uji, [(v, m, kerja) for v in "89" for m in ("contoh", "semua", "logika")]):
            print("%s  %s\n%s" % ("LULUS" if ok else "GAGAL", nama, "" if ok else pesan.rstrip()), flush=True)
            gagal += not ok
    print("SEMUA LULUS" if not gagal else "%d GAGAL" % gagal)
    return 1 if gagal else 0


if __name__ == "__main__":
    sys.exit(main())
