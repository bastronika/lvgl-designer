/**
 * Simulator SDL untuk ui.c keluaran LVGL UI designer (LVGL 8 dan 9).
 *
 *   ./sim                 jendela interaktif (perlu DISPLAY)
 *   ./sim --foto DIR      buka tiap layar, simpan tangkapan ke DIR
 *   ./sim --uji DIR       skenario uji proyek contoh: klik lewat event mouse
 *                         SDL sungguhan, periksa hasilnya, simpan tangkapan
 *
 * Tanpa layar, jalankan dengan SDL_VIDEODRIVER=dummy.
 * Kode keluar 0 bila semua pemeriksaan lulus.
 */
#include <stdio.h>
#include <string.h>
#include <SDL2/SDL.h>
#include "lvgl.h"
#include "ui.h"
#include "port_sdl.h"
#if LVGL_VERSION_MAJOR >= 9
#include "src/display/lv_display_private.h" /* daftar layar: 9.2 belum punya API publiknya */
#endif

#ifndef LEBAR
#define LEBAR 480
#endif
#ifndef TINGGI
#define TINGGI 320
#endif

#if LVGL_VERSION_MAJOR >= 9
#define layar_aktif() lv_screen_active()
#define muat_layar(s) lv_screen_load(s)
#else
#define layar_aktif() lv_scr_act()
#define muat_layar(s) lv_scr_load(s)
#endif

void img_logo_isi(void);

static int gagal = 0;
static const char * folder = NULL;
static SDL_Window * jendela;

static void periksa(int benar, const char * apa)
{
    printf("  %s  %s\n", benar ? "LULUS" : "GAGAL", apa);
    if(!benar) gagal++;
}

/* Jalankan LVGL selama `ms` milidetik waktu nyata. */
static void jalan(uint32_t ms)
{
    uint32_t akhir = SDL_GetTicks() + ms;
    while(SDL_GetTicks() < akhir) {
        lv_timer_handler();
        SDL_Delay(5);
    }
}

/* Simpan isi jendela SDL (yang benar-benar ditampilkan) sebagai PPM. */
static void foto(const char * nama)
{
    if(!folder) return;
    jalan(100);
    lv_obj_invalidate(layar_aktif());
    jalan(50);
    SDL_Renderer * r = SDL_GetRenderer(jendela);
    static uint8_t buf[LEBAR * TINGGI * 3];
    if(SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_RGB24, buf, LEBAR * 3) != 0) {
        printf("  GAGAL  baca piksel SDL: %s\n", SDL_GetError());
        gagal++;
        return;
    }
    char jalur[512];
    snprintf(jalur, sizeof jalur, "%s/%s.ppm", folder, nama);
    FILE * f = fopen(jalur, "wb");
    if(!f) { perror(jalur); gagal++; return; }
    fprintf(f, "P6\n%d %d\n255\n", LEBAR, TINGGI);
    fwrite(buf, 1, sizeof buf, f);
    fclose(f);

    /* Layar yang tergambar harus berisi sesuatu, bukan satu warna rata. */
    int beda = 0;
    for(size_t i = 3; i < sizeof buf; i += 3)
        if(memcmp(buf + i, buf, 3) != 0) { beda = 1; break; }
    char ket[128];
    snprintf(ket, sizeof ket, "tangkapan %s tidak kosong", nama);
    periksa(beda, ket);
}

#ifdef UJI_CONTOH
/* Kirim event mouse SDL ke jendela, sama seperti klik pengguna. */
static void mouse(Uint32 jenis, int x, int y)
{
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = jenis;
    if(jenis == SDL_MOUSEMOTION) {
        e.motion.windowID = SDL_GetWindowID(jendela);
        e.motion.x = x;
        e.motion.y = y;
        e.motion.state = 0;
    }
    else {
        e.button.windowID = SDL_GetWindowID(jendela);
        e.button.button = SDL_BUTTON_LEFT;
        e.button.state = jenis == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
        e.button.clicks = 1;
        e.button.x = x;
        e.button.y = y;
    }
    SDL_PushEvent(&e);
}

static void klik_xy(int x, int y)
{
    mouse(SDL_MOUSEMOTION, x, y);
    jalan(40);
    mouse(SDL_MOUSEBUTTONDOWN, x, y);
    jalan(80);
    mouse(SDL_MOUSEBUTTONUP, x, y);
    jalan(80);
}

/* Klik pada titik relatif (0..1) di dalam objek. */
static void klik(lv_obj_t * o, float fx, float fy)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    klik_xy(a.x1 + (int)((a.x2 - a.x1) * fx), a.y1 + (int)((a.y2 - a.y1) * fy));
}

static int tercentang(lv_obj_t * o)
{
    return lv_obj_has_state(o, LV_STATE_CHECKED);
}

static void uji_contoh(void)
{
    char ket[160];
    puts("Layar Main");
    periksa(layar_aktif() == ui_Main, "ui_init() memuat layar pertama (Main)");
    foto("01-main");

    int awal = lv_slider_get_value(ui_Brightness);
    klik(ui_Brightness, 0.2f, 0.5f);
    int kini = lv_slider_get_value(ui_Brightness);
    snprintf(ket, sizeof ket, "klik slider Kecerahan di 20%% mengubah nilai (%d -> %d)", awal, kini);
    periksa(kini != awal && kini >= 10 && kini <= 30, ket);

    periksa(tercentang(ui_FanSwitch), "switch Kipas awalnya menyala");
    klik(ui_FanSwitch, 0.5f, 0.5f);
    periksa(!tercentang(ui_FanSwitch), "klik switch Kipas mematikannya");

    klik(ui_BtnSettings, 0.5f, 0.5f);
    jalan(600); /* animasi geser 300 ms */
    periksa(layar_aktif() == ui_Settings, "tombol Pengaturan pindah ke layar Settings");

    puts("Layar Settings");
    foto("02-settings");
    periksa(tercentang(ui_NightMode), "checkbox Mode malam awalnya tercentang");
    klik(ui_NightMode, 0.1f, 0.5f);
    periksa(!tercentang(ui_NightMode), "klik checkbox Mode malam melepas centangnya");

    klik(ui_Language, 0.5f, 0.5f);
    periksa(lv_dropdown_is_open(ui_Language), "klik dropdown Bahasa membuka daftarnya");
    foto("03-dropdown-terbuka");
    /* Opsi ke-2 (English) ada tepat di bawah kotak dropdown. */
    lv_obj_t * daftar = lv_dropdown_get_list(ui_Language);
    lv_area_t a;
    lv_obj_get_coords(daftar, &a);
    int tinggi_baris = (a.y2 - a.y1) / 3;
    klik_xy((a.x1 + a.x2) / 2, a.y1 + tinggi_baris + tinggi_baris / 2);
    snprintf(ket, sizeof ket, "memilih opsi English (indeks %d)", (int)lv_dropdown_get_selected(ui_Language));
    periksa(lv_dropdown_get_selected(ui_Language) == 1, ket);

    klik(ui_BtnBack, 0.5f, 0.5f);
    jalan(600);
    periksa(layar_aktif() == ui_Main, "tombol Kembali pindah ke layar Main");
    periksa(!tercentang(ui_FanSwitch), "status switch Kipas tetap tersimpan setelah pindah layar");
}
#endif

/* Layar kosong bawaan display, ada sebelum ui_init(). */
static lv_obj_t * layar_bawaan;

/* Foto setiap layar yang dibuat ui_init(). Display juga menyimpan layar
 * bawaannya dan layer top/sys (v9: juga bottom) di daftar yang sama. */
static void foto_semua_layar(void)
{
    lv_obj_t * pertama = layar_aktif();
#if LVGL_VERSION_MAJOR >= 9
    lv_display_t * d = lv_display_get_default();
#else
    lv_disp_t * d = lv_disp_get_default();
#endif
    unsigned no = 0;
    for(uint32_t i = 0; i < d->screen_cnt; i++) {
        lv_obj_t * s = d->screens[i];
        if(s == layar_bawaan || s == lv_layer_top() || s == lv_layer_sys()) continue;
#if LVGL_VERSION_MAJOR >= 9
        if(s == lv_layer_bottom()) continue;
#endif
        muat_layar(s);
        jalan(200);
        char nama[32];
        snprintf(nama, sizeof nama, "layar-%u", ++no);
        foto(nama);
    }
    muat_layar(pertama);
}

int main(int argc, char ** argv)
{
    int uji = 0;
    if(argc == 3 && strcmp(argv[1], "--uji") == 0) { uji = 1; folder = argv[2]; }
    else if(argc == 3 && strcmp(argv[1], "--foto") == 0) { uji = 2; folder = argv[2]; }
    else if(argc != 1) { fprintf(stderr, "pemakaian: %s [--uji DIR | --foto DIR]\n", argv[0]); return 2; }

    lv_init();
    port_sdl_init(LEBAR, TINGGI);
    jendela = SDL_GetWindowFromID(1);
    for(Uint32 id = 2; !jendela && id < 16; id++) jendela = SDL_GetWindowFromID(id);
    if(!jendela) { fprintf(stderr, "jendela SDL tidak ditemukan: %s\n", SDL_GetError()); return 1; }
    printf("LVGL %d.%d.%d, video SDL: %s\n", LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH,
           SDL_GetCurrentVideoDriver());

    img_logo_isi();
    layar_bawaan = layar_aktif();
    ui_init();
    jalan(300);

    if(uji == 0) {
        for(;;) jalan(1000);
    }
    if(uji == 1) {
#ifdef UJI_CONTOH
        uji_contoh();
#else
        puts("skenario --uji hanya untuk proyek contoh (dibangun dengan UJI_CONTOH)");
        return 2;
#endif
    }
    if(uji == 2) foto_semua_layar();

    printf("%s: %d pemeriksaan gagal\n", gagal ? "GAGAL" : "LULUS", gagal);
    return gagal ? 1 : 0;
}
