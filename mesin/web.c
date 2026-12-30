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
/* Catatan dan galat logika Lua. */
void logika_lapor(bool galat, const char * teks)
{
    EM_ASM({ if(window.logikaLapor) window.logikaLapor(!!$0, UTF8ToString($1)); }, galat, teks);
}
EMSCRIPTEN_KEEPALIVE void sim_masuk(int i, double v) { ui_hub_masuk(i, v); }

int main(void) { return 0; }
