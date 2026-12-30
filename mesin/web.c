/* Simulator WebAssembly: satu build untuk semua desain. Halaman (web.html)
 * memanggil dsm_mulai() sekali, lalu dsm_muat() setiap kali desain berubah. */
#include <emscripten.h>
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

EMSCRIPTEN_KEEPALIVE const char * dsm_muat(const char * json) { return mesin_muat(json); }

int main(void) { return 0; }
