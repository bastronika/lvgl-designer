/**
 * Titik masuk simulator WebAssembly. Peramban tidak boleh diblokir oleh
 * loop tak berujung, jadi lv_timer_handler() dijalankan per frame lewat
 * emscripten_set_main_loop. LEBAR/TINGGI diisi server dari ukuran layar proyek.
 */
#include <emscripten.h>
#include "lvgl.h"
#include "ui.h"
#include "port_sdl.h"

void gambar_isi(void);

static void langkah(void)
{
    lv_timer_handler();
}

int main(void)
{
    lv_init();
    port_sdl_init(LEBAR, TINGGI);
    gambar_isi();
    ui_init();
    EM_ASM(if(Module.siap) Module.siap(););
    emscripten_set_main_loop(langkah, 0, 1);
    return 0;
}
