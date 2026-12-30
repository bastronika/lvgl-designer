/* Simulator WebAssembly: satu build untuk semua desain. Halaman (web.html)
 * memanggil dsm_mulai() sekali, lalu dsm_muat() setiap kali desain berubah. */
#include <emscripten.h>
#include <stdlib.h>
#include "lvgl.h"
#include "mesin.h"
#include "port_sdl.h"

static void langkah(void) { lv_timer_handler(); }

EMSCRIPTEN_KEEPALIVE void dsm_mulai(int w, int h)
{
    lv_init();
    port_sdl_init(w, h);
    emscripten_set_main_loop(langkah, 0, 0);
}

/* json dan paket dialokasikan halaman dengan malloc; di sini dibebaskan. */
EMSCRIPTEN_KEEPALIVE const char * dsm_muat(char * json, uint8_t * paket, uint32_t panjang)
{
    static uint8_t * dipakai;
    const char * galat = mesin_muat(json, paket, panjang);
    free(json);
    if(galat) free(paket);
    else { free(dipakai); dipakai = paket; }
    return galat;
}

int main(void) { return 0; }
