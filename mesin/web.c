/* Simulator WebAssembly: satu build untuk semua desain. Halaman (web.html)
 * memanggil sim_mulai() sekali, lalu sim_muat() setiap kali desain berubah. */
#include <emscripten.h>
#include <stdlib.h>
#include "lvgl.h"
#include "mesin.h"
#include "ui_hubungan.h"
#include "ui_efek.h"
#include "logika.h"
#include "port_sdl.h"

static void langkah(void) { lv_timer_handler(); }

EMSCRIPTEN_KEEPALIVE void sim_mulai(int w, int h)
{
    lv_init();
    port_sdl_init(w, h);
    emscripten_set_main_loop(langkah, 0, 0);
}

/* json dan paket dialokasikan halaman dengan malloc; di sini dibebaskan. */
EMSCRIPTEN_KEEPALIVE const char * sim_muat(char * json, uint8_t * paket, uint32_t panjang)
{
    static uint8_t * dipakai;
    const char * galat = mesin_muat(json, paket, panjang);
    free(json);
    if(galat) free(paket);
    else { free(dipakai); dipakai = paket; }
    return galat;
}

/* Untuk tangkapan layar: panggil sim_diam() sebelum sim_muat(), lalu sim_potret()
 * menggambar layar ke-i saat itu juga, tanpa menunggu bingkai berikutnya. */
EMSCRIPTEN_KEEPALIVE void sim_diam(void) { ui_efek_diam = true; }
EMSCRIPTEN_KEEPALIVE int sim_potret(int i)
{
    if(i < 0 || i >= mesin_jumlah_layar()) return 0;
    lv_scr_load(mesin_layar(i));
    lv_obj_invalidate(mesin_layar(i));
    lv_refr_now(NULL);
    return 1;
}

/* Hardware tiruan: halaman menampilkan keluaran dan mengisi masukan. */
void ui_io_tulis(int i, const ui_io_t * io, double v, const char * teks)
{
    (void)io;
    EM_ASM({ if(window.ioKeluar) window.ioKeluar($0, $1, $2 ? UTF8ToString($2) : null); }, i, v, teks);
}
/* Catatan dan galat logika. */
void logika_lapor(bool galat, const char * teks)
{
    EM_ASM({ if(window.logikaLapor) window.logikaLapor(!!$0, UTF8ToString($1)); }, galat, teks);
}
/* Pilihan layar di halaman simulator. */
EMSCRIPTEN_KEEPALIVE void sim_layar(int i) { if(mesin_layar(i)) lv_scr_load(mesin_layar(i)); }
EMSCRIPTEN_KEEPALIVE int sim_layar_kini(void)
{
    for(int i = 0; i < mesin_jumlah_layar(); i++) if(mesin_layar(i) == lv_scr_act()) return i;
    return -1;
}
/* Simpanan simpan() dan ingat(): di peramban, terpisah dari desain. */
bool logika_simpan(const char * nama, double v)
{
    return EM_ASM_INT({ try { localStorage.setItem('lvgl-simpanan-' + UTF8ToString($0), $1); return 1; } catch(e) { return 0; } }, nama, v);
}
bool logika_ingat(const char * nama, double * v)
{
    *v = EM_ASM_DOUBLE({ try { var s = localStorage.getItem('lvgl-simpanan-' + UTF8ToString($0)); return s === null ? NaN : +s; } catch(e) { return NaN; } }, nama);
    return *v == *v;
}
/* Serial mentah: byte keluar ke window.serialKeluar, byte masuk lewat sim_serial(). */
void logika_serial_kirim(int port, const uint8_t * d, size_t n)
{
    EM_ASM({ if(window.serialKeluar) window.serialKeluar($0, HEAPU8.slice($1, $1 + $2)); }, port, d, n);
}
EMSCRIPTEN_KEEPALIVE void sim_serial(int port, uint8_t * d, int n) { logika_serial_masuk(port, d, n); free(d); }
EMSCRIPTEN_KEEPALIVE void sim_masuk(int i, double v) { ui_hub_masuk(i, v); }

int main(void) { return 0; }
