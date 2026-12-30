/* Render setiap layar lewat ui.c dan lewat mesin, bandingkan pikselnya, lalu
 * bandingkan perpindahan layar tiap event. Dijalankan uji.py di node. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl.h"
#include "ui.h"
#include "mesin.h"
#if LVGL_VERSION_MAJOR >= 9
#define kirim(o, k) lv_obj_send_event(o, k, indev)
#define lv_btn_class lv_button_class
#else
#define kirim(o, k) lv_event_send(o, k, indev)
#endif
#include "daftar.h" /* LEBAR, TINGGI, N_LAYAR, LAYAR_C */

void gambar_isi(void);
static uint32_t waktu; /* waktu dibekukan supaya animasi tidak membuat beda */
uint32_t SDL_GetTicks(void) { return waktu; }

static lv_indev_t * indev; /* penangan bawaan LVGL menganggap event datang dari indev */
static uint32_t fb[LEBAR * TINGGI], a[LEBAR * TINGGI];
#if LVGL_VERSION_MAJOR >= 9
static void flush(lv_display_t * d, const lv_area_t * r, uint8_t * p) { (void)r; (void)p; lv_display_flush_ready(d); }
static void baca(lv_indev_t * d, lv_indev_data_t * t) { (void)d; (void)t; }
static void siapkan(void)
{
    lv_display_t * d = lv_display_create(LEBAR, TINGGI);
    lv_tick_set_cb(SDL_GetTicks);
    indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, baca);
    lv_display_set_flush_cb(d, flush);
    lv_display_set_buffers(d, fb, NULL, sizeof(fb), LV_DISPLAY_RENDER_MODE_DIRECT);
}
#else
static void flush(lv_disp_drv_t * d, const lv_area_t * r, lv_color_t * p) { (void)r; (void)p; lv_disp_flush_ready(d); }
static void baca(lv_indev_drv_t * d, lv_indev_data_t * t) { (void)d; (void)t; }
static void siapkan(void)
{
    static lv_disp_draw_buf_t b; static lv_disp_drv_t d;
    lv_disp_draw_buf_init(&b, fb, NULL, LEBAR * TINGGI);
    lv_disp_drv_init(&d);
    d.hor_res = LEBAR; d.ver_res = TINGGI; d.flush_cb = flush; d.draw_buf = &b; d.direct_mode = 1;
    lv_disp_drv_register(&d);
    static lv_indev_drv_t in;
    lv_indev_drv_init(&in);
    in.type = LV_INDEV_TYPE_POINTER; in.read_cb = baca;
    indev = lv_indev_drv_register(&in);
}
#endif

static void gambar_layar(lv_obj_t * s)
{
    lv_scr_load(s);
    lv_obj_invalidate(s);
    lv_refr_now(NULL);
}

static void maju(int ms) { for(int i = 0; i < ms; i += 20) { waktu += 20; lv_timer_handler(); } }

static int indeks(int c)
{
    static lv_obj_t ** const L[] = LAYAR_C;
    lv_obj_t * s = lv_scr_act();
    for(int i = 0; i < N_LAYAR; i++) if(s == (c ? *L[i] : mesin_layar(i))) return i;
    return -1;
}

static int gagal, n_event, n_pindah;
static void event(lv_obj_t * x, lv_obj_t * y, lv_obj_t * sx, lv_obj_t * sy)
{
    if(lv_obj_get_child_cnt(x) != lv_obj_get_child_cnt(y)) { printf("  jumlah anak berbeda\n"); gagal++; return; }
    if(lv_obj_check_type(x, &lv_btn_class) || lv_obj_check_type(x, &lv_label_class) || lv_obj_check_type(x, &lv_obj_class)) {
        static const lv_event_code_t K[] = {LV_EVENT_PRESSED, LV_EVENT_RELEASED, LV_EVENT_CLICKED, LV_EVENT_VALUE_CHANGED};
        for(int k = 0; k < 4; k++) {
            int h[2];
            for(int c = 0; c < 2; c++) {
                lv_scr_load(c ? sx : sy);
                kirim(c ? x : y, K[k]);
                maju(400);
                h[c] = indeks(c);
            }
            n_event++;
            if(lv_scr_act() != sx) n_pindah++;
            if(h[0] != h[1] || h[0] < 0) { printf("  event %d: ui.c -> %d, mesin -> %d\n", k, h[1], h[0]); gagal++; }
        }
    }
    for(uint32_t i = 0; i < lv_obj_get_child_cnt(x); i++) event(lv_obj_get_child(x, i), lv_obj_get_child(y, i), sx, sy);
}

int main(void)
{
    static lv_obj_t ** const L[] = LAYAR_C;
    lv_init();
    siapkan();
    gambar_isi();
    ui_init();
    const char * g = mesin_muat(JSON, PAKET, sizeof(PAKET));
    if(g) { printf("  mesin menolak: %s\n", g); return 1; }
    if(mesin_jumlah_layar() != N_LAYAR) { printf("  jumlah layar salah\n"); return 1; }

    for(int i = 0; i < N_LAYAR; i++) {
        gambar_layar(*L[i]); memcpy(a, fb, sizeof(fb));
        memset(fb, 0x55, sizeof(fb));
        gambar_layar(mesin_layar(i));
        int beda = 0, pertama = -1, ragam = 0;
        for(int k = 0; k < LEBAR * TINGGI; k++) {
            if((a[k] ^ fb[k]) & 0xffffff) { if(pertama < 0) pertama = k; beda++; }
            if(a[k] != a[0]) ragam++;
        }
        if(beda) { printf("  layar %d: %d piksel beda, pertama di (%d,%d)\n", i, beda, pertama % LEBAR, pertama / LEBAR); gagal++; }
        if(!ragam) { printf("  layar %d kosong, uji tidak berarti\n", i); gagal++; }
    }
    for(int i = 0; i < N_LAYAR; i++) event(*L[i], mesin_layar(i), *L[i], mesin_layar(i));

    /* Muat ulang saat animasi pindah layar masih berjalan, berkali-kali. */
    for(int i = 0; i < 20; i++) {
        lv_scr_load_anim(mesin_layar(N_LAYAR - 1), LV_SCR_LOAD_ANIM_MOVE_LEFT, 300, 0, false);
        maju(100);
        if(mesin_muat(JSON, PAKET, sizeof(PAKET))) { printf("  muat ulang gagal\n"); gagal++; break; }
        maju(i % 2 ? 400 : 20);
    }
    maju(400);
    if(indeks(0) != 0) { printf("  setelah muat ulang layar pertama tidak tampil\n"); gagal++; }
    /* Masukan rusak: ditolak, UI lama tetap. */
    static const char * const R[] = {"", "{", "[]", "{\"screens\":[]}", "{\"screens\":[{\"kids\":[{\"type\":\"x\"}]}]}", "{\"screens\":[{\"kids\":[7]}]}"};
    for(unsigned i = 0; i < sizeof(R) / sizeof(R[0]); i++)
        if(!mesin_muat(R[i], NULL, 0) || indeks(0) != 0) { printf("  masukan rusak %u tidak ditolak\n", i); gagal++; }
    /* Paket gambar rusak: ditolak tanpa membaca di luar batas. */
    for(unsigned k = 0; k < 400 && k < sizeof(PAKET); k++) {
        static uint8_t p[sizeof(PAKET)] __attribute__((aligned(4)));
        memcpy(p, PAKET, sizeof(p));
        mesin_muat(JSON, p, k);
        if(k >= 4 && k < 16) continue; /* versi, panjang, crc diperiksa firmware */
        p[k] ^= 0xff;
        mesin_muat(JSON, p, sizeof(p));
        lv_refr_now(NULL);
        if(mesin_muat(JSON, PAKET, sizeof(PAKET))) { printf("  paket baik ditolak setelah paket rusak\n"); gagal++; break; }
    }
    /* Isian hilang tidak boleh menjatuhkan mesin. */
    static const char * const J[] = {"obj","btn","label","slider","sw","cb","bar","arc","spin","led","ta","dd","roller","img","chart","kb"};
    for(unsigned i = 0; i < sizeof(J) / sizeof(J[0]); i++) {
        char t[128]; snprintf(t, sizeof(t), "{\"screens\":[{\"kids\":[{\"type\":\"%s\",\"w\":50,\"h\":50}]}]}", J[i]);
        if(mesin_muat(t, NULL, 0)) { printf("  %s tanpa properti ditolak\n", J[i]); gagal++; }
        lv_refr_now(NULL); maju(40);
    }
    printf("  %d layar, %d event (%d pindah layar)\n", N_LAYAR, n_event, n_pindah);
    return gagal ? 1 : 0;
}
