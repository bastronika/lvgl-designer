/* LVGL 9 membawa driver SDL sendiri; berkas ini hanya membungkusnya. */
#include "lvgl.h"
#if LVGL_VERSION_MAJOR >= 9
#include "port_sdl.h"

void port_sdl_init(int w, int h)
{
    lv_sdl_window_create(w, h);
    lv_sdl_mouse_create();
    lv_sdl_keyboard_create();
}

#endif
