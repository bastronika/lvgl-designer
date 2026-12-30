/**
 * Driver SDL minimal untuk LVGL 8 (v8 tidak membawa driver SDL sendiri;
 * aslinya ada di repo terpisah lv_drivers). LVGL 9 memakai driver bawaannya.
 */
#include "lvgl.h"
#if LVGL_VERSION_MAJOR == 8

#include <SDL2/SDL.h>
#include <stdlib.h>
#include "port_sdl.h"

static SDL_Window * jendela;
static SDL_Renderer * perender;
static SDL_Texture * tekstur;
static uint32_t * fb;
static int lebar, tinggi;
static int mx, my, mtekan;

static void flush_cb(lv_disp_drv_t * drv, const lv_area_t * a, lv_color_t * warna)
{
    for(int y = a->y1; y <= a->y2; y++)
        for(int x = a->x1; x <= a->x2; x++)
            fb[y * lebar + x] = lv_color_to32(*warna++);

    if(lv_disp_flush_is_last(drv)) {
        SDL_UpdateTexture(tekstur, NULL, fb, lebar * 4);
        SDL_RenderClear(perender);
        SDL_RenderCopy(perender, tekstur, NULL, NULL);
        SDL_RenderPresent(perender);
    }
    lv_disp_flush_ready(drv);
}

static void baca_mouse(lv_indev_drv_t * drv, lv_indev_data_t * data)
{
    LV_UNUSED(drv);
    data->point.x = mx;
    data->point.y = my;
    data->state = mtekan ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* Dijalankan sebagai timer LVGL, setara driver bawaan v9. */
static void poll_sdl(lv_timer_t * t)
{
    LV_UNUSED(t);
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
        switch(e.type) {
            case SDL_MOUSEMOTION: mx = e.motion.x; my = e.motion.y; break;
            case SDL_MOUSEBUTTONDOWN: if(e.button.button == SDL_BUTTON_LEFT) { mx = e.button.x; my = e.button.y; mtekan = 1; } break;
            case SDL_MOUSEBUTTONUP: if(e.button.button == SDL_BUTTON_LEFT) { mx = e.button.x; my = e.button.y; mtekan = 0; } break;
            case SDL_QUIT: exit(0);
        }
    }
}

void port_sdl_init(int w, int h)
{
    lebar = w;
    tinggi = h;
    SDL_Init(SDL_INIT_VIDEO);
    jendela = SDL_CreateWindow("LVGL 8 Simulator", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w, h, 0);
    perender = SDL_CreateRenderer(jendela, -1, SDL_RENDERER_SOFTWARE);
    tekstur = SDL_CreateTexture(perender, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    fb = calloc((size_t)w * h, 4);

    static lv_disp_draw_buf_t draw_buf;
    lv_color_t * buf = malloc(sizeof(lv_color_t) * w * 40);
    lv_disp_draw_buf_init(&draw_buf, buf, NULL, w * 40);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = w;
    disp_drv.ver_res = h;
    disp_drv.flush_cb = flush_cb;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = baca_mouse;
    lv_indev_drv_register(&indev_drv);

    lv_timer_create(poll_sdl, 5, NULL);
}

#endif
