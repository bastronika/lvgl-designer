/* Lihat ui_efek.h. */
#include "ui_efek.h"
#include "ui_widget.h"
#include <stdlib.h>
#include <string.h>

#define LAMA_MASUK 450
#define MAKS_HIAS 40

typedef struct {
    const ui_efek_t * e;
    lv_obj_t * o;
    lv_opa_t opa, opa_kini;
    int32_t geser;          /* pergeseran terakhir untuk .gerak */
    int32_t awal, tujuan, terakhir; /* .isi pada slider, bar, busur */
    char * teks;            /* .isi pada label */
    uint32_t huruf;
    bool mengisi;
    uint8_t giliran;
    lv_obj_t * hias[MAKS_HIAS];
} keadaan_t;

static keadaan_t * st;
static int n_st;
bool ui_efek_diam;

static bool tipe(lv_obj_t * o, const lv_obj_class_t * k) { return lv_obj_check_type(o, k); }

static void mulai_anim(keadaan_t * k, lv_anim_exec_xcb_t f, int32_t a, int32_t b, uint32_t lama, uint32_t tunda, lv_anim_path_cb_t alur, bool ulang)
{
    lv_anim_t n;
    lv_anim_init(&n);
    lv_anim_set_var(&n, k);
    lv_anim_set_exec_cb(&n, f);
    lv_anim_set_values(&n, a, b);
#if LVGL_VERSION_MAJOR >= 9
    lv_anim_set_duration(&n, lama);
#else
    lv_anim_set_time(&n, lama);
#endif
    lv_anim_set_delay(&n, tunda);
    lv_anim_set_path_cb(&n, alur);
    if(ulang) lv_anim_set_repeat_count(&n, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&n);
}

static void pudar(keadaan_t * k, int32_t v)
{
    lv_opa_t x = v >= 256 ? k->opa : v <= 0 ? 0 : k->opa * v / 256;
    if(x == k->opa_kini) return;
    k->opa_kini = x;
    lv_obj_set_style_opa(k->o, x, 0);
}

/* ---------- animasi masuk, v = 0..256 ---------- */
static void maju_masuk(void * a, int32_t v)
{
    keadaan_t * k = a;
    int32_t s = 256 - v;
    pudar(k, k->e->masuk == UI_MASUK_PANTUL ? v * 3 : v);
    switch(k->e->masuk) {
        case UI_MASUK_NAIK: lv_obj_set_style_translate_y(k->o, 40 * s / 256, 0); break;
        case UI_MASUK_TURUN: lv_obj_set_style_translate_y(k->o, -40 * s / 256, 0); break;
        case UI_MASUK_KIRI: lv_obj_set_style_translate_x(k->o, -70 * s / 256, 0); break;
        case UI_MASUK_KANAN: lv_obj_set_style_translate_x(k->o, 70 * s / 256, 0); break;
        case UI_MASUK_PANTUL: lv_obj_set_style_translate_y(k->o, -110 * s / 256, 0); break;
        default: break;
    }
}

/* ---------- mengisi dan mengetik ---------- */
static int32_t nilai_kini(lv_obj_t * o)
{
    double v;
    if(ui_widget_nilai(o, &v)) return (int32_t)v;
    return tipe(o, &lv_slider_class) ? lv_slider_get_value(o) : tipe(o, &lv_bar_class) ? lv_bar_get_value(o) : lv_arc_get_value(o);
}

static void atur(keadaan_t * k, int32_t v)
{
    if(ui_widget_atur(k->o, v)) { }
    else if(tipe(k->o, &lv_slider_class)) lv_slider_set_value(k->o, v, LV_ANIM_OFF);
    else if(tipe(k->o, &lv_bar_class)) lv_bar_set_value(k->o, v, LV_ANIM_OFF);
    else lv_arc_set_value(k->o, v);
    k->terakhir = nilai_kini(k->o);
}

/* Nilai diubah pihak lain (sentuhan, hubungan, kode): jangan ditimpa lagi. */
static void maju_isi(void * a, int32_t v)
{
    keadaan_t * k = a;
    if(!k->mengisi) return;
    if(nilai_kini(k->o) != k->terakhir) { k->mengisi = false; return; }
    atur(k, k->awal + (int32_t)((int64_t)(k->tujuan - k->awal) * v / 1024));
    if(v >= 1024) k->mengisi = false;
}

static size_t potong(const char * t, uint32_t n)
{
    size_t i = 0;
    while(t[i] && n--) { i++; while((t[i] & 0xC0) == 0x80) i++; }
    return i;
}

static void tulis_huruf(keadaan_t * k, uint32_t n)
{
    size_t i = potong(k->teks, n);
    char c = k->teks[i];
    k->teks[i] = 0;
    lv_label_set_text(k->o, k->teks);
    k->teks[i] = c;
    k->huruf = n;
}

static void ketik(void * a, int32_t v)
{
    keadaan_t * k = a;
    if(!k->mengisi || (uint32_t)v == k->huruf) return;
    size_t i = potong(k->teks, k->huruf);
    const char * kini = lv_label_get_text(k->o);
    if(strncmp(kini, k->teks, i) || kini[i]) { k->mengisi = false; return; }
    tulis_huruf(k, v);
    if(!k->teks[potong(k->teks, v)]) k->mengisi = false;
}

/* ---------- gerakan terus-menerus, v = 0..1000 ---------- */
static void geser_ke(keadaan_t * k, int32_t v, bool x)
{
    if(v == k->geser) return;
    k->geser = v;
    if(x) lv_obj_set_style_translate_x(k->o, v, 0);
    else lv_obj_set_style_translate_y(k->o, v, 0);
}

static void maju_gerak(void * a, int32_t v)
{
    keadaan_t * k = a;
    int32_t s = lv_trigo_sin(v * 360 / 1000); /* -32767..32767 */
    switch(k->e->gerak) {
        case UI_GERAK_DENYUT: lv_obj_set_style_shadow_opa(k->o, 130 + s * 100 / 32767, 0); break;
        case UI_GERAK_KEDIP: pudar(k, v < 500 ? 256 : 30); break;
        case UI_GERAK_NAPAS: pudar(k, 178 + s * 78 / 32767); break;
        case UI_GERAK_APUNG: geser_ke(k, s * 6 / 32767, false); break;
        case UI_GERAK_GOYANG: geser_ke(k, v < 300 ? lv_trigo_sin(v * 1080 / 300) * 5 / 32767 : 0, true); break;
        default: break;
    }
}

/* ---------- saat ditekan ---------- */
static void riak(void * a, int32_t v)
{
    keadaan_t * k = a;
    lv_obj_set_style_outline_pad(k->o, v * 16 / 256, 0);
    lv_obj_set_style_outline_opa(k->o, 200 - v * 200 / 256, 0);
}

static void getar(void * a, int32_t v)
{
    lv_obj_set_style_translate_x(((keadaan_t *)a)->o, v >= 1000 ? 0 : lv_trigo_sin(v * 1080 / 1000) * 6 / 32767, 0);
}

/* ---------- partikel latar ---------- */
static uint32_t acak(uint32_t i) { i = (i + 1) * 2654435761u; i ^= i >> 15; i *= 2246822519u; return i ^ i >> 13; }

/* Tiap panggilan hanya memindahkan seperempatnya, supaya daerah yang digambar
 * ulang tetap sedikit. v = 0..30000; tiap partikel berputar bulat dalam rentang itu. */
static void maju_hias(void * a, int32_t v)
{
    keadaan_t * k = a;
    int32_t w = lv_obj_get_width(k->o), h = lv_obj_get_height(k->o);
    k->giliran++;
    for(int i = 0; i < k->e->jumlah && i < MAKS_HIAS; i++) {
        lv_obj_t * p = k->hias[i];
        if(!p || (!ui_efek_diam && ((i + k->giliran) & 3))) continue;
        uint32_t r = acak(i), putar = 2 + r % 3;
        int32_t f = (v * putar + (r >> 8) % 30000) % 30000;
        if(k->e->hias == UI_HIAS_BINTANG) {
            int32_t s = lv_trigo_sin((int32_t)((v * (putar + 3) + (r >> 8) % 30000) % 30000 * 360 / 30000));
            lv_obj_set_style_bg_opa(p, 140 + s * 110 / 32767, 0);
            continue;
        }
        int32_t y = f * (h + 30) / 30000 - 15, x = (int32_t)((r >> 4) % (uint32_t)(w ? w : 1)) + lv_trigo_sin(f * 720 / 30000 % 360) * 12 / 32767;
        lv_obj_set_pos(p, x, k->e->hias == UI_HIAS_GELEMBUNG ? h - y : y);
    }
}

static void buat_hias(keadaan_t * k)
{
    lv_obj_update_layout(k->o);
    int32_t w = lv_obj_get_width(k->o), h = lv_obj_get_height(k->o);
    for(int i = 0; i < k->e->jumlah && i < MAKS_HIAS; i++) {
        uint32_t r = acak(i);
        bool gelembung = k->e->hias == UI_HIAS_GELEMBUNG;
        int32_t u = gelembung ? 8 + (int32_t)(r % 19) : 2 + (int32_t)(r % 4);
        lv_obj_t * p = k->hias[i] = lv_obj_create(k->o);
        lv_obj_remove_style_all(p);
        lv_obj_clear_flag(p, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(p, LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_set_size(p, u, u);
        lv_obj_set_pos(p, (r >> 4) % (uint32_t)(w ? w : 1), (r >> 14) % (uint32_t)(h ? h : 1));
        lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(p, lv_color_hex(k->e->warna), 0);
        lv_obj_set_style_bg_opa(p, gelembung ? 45 : 200, 0);
        if(gelembung) {
            lv_obj_set_style_border_width(p, 1, 0);
            lv_obj_set_style_border_color(p, lv_color_hex(k->e->warna), 0);
            lv_obj_set_style_border_opa(p, 120, 0);
        }
        lv_obj_move_background(p);
    }
    maju_hias(k, 0);
}

/* ---------- siklus layar ---------- */
/* Hentikan dan tampilkan keadaan akhirnya. */
static void tuntas(keadaan_t * k)
{
    if(!k->o) return;
    lv_anim_del(k, NULL);
    if(k->e->hias) return;
    pudar(k, 256);
    if(k->e->masuk > UI_MASUK_PUDAR || k->e->gerak >= UI_GERAK_APUNG || k->e->tekan == UI_TEKAN_GETAR) {
        lv_obj_set_style_translate_x(k->o, 0, 0);
        lv_obj_set_style_translate_y(k->o, 0, 0);
        k->geser = 0;
    }
    if(k->e->tekan == UI_TEKAN_RIAK) lv_obj_set_style_outline_opa(k->o, 0, 0);
    if(!k->mengisi) return;
    if(k->teks) ketik(k, 9999);
    else maju_isi(k, 1024);
    k->mengisi = false;
}

static void jalankan(keadaan_t * k)
{
    const ui_efek_t * e = k->e;
    if(!k->o) return;
    tuntas(k);
    if(ui_efek_diam) return;
    if(e->hias) { mulai_anim(k, maju_hias, 0, 30000, 30000, 0, lv_anim_path_linear, true); return; }
    uint32_t t = e->tunda;
    if(e->masuk) {
        maju_masuk(k, 0);
        mulai_anim(k, maju_masuk, 0, 256, e->masuk == UI_MASUK_PANTUL ? 2 * LAMA_MASUK : LAMA_MASUK, t, e->masuk == UI_MASUK_PANTUL ? lv_anim_path_bounce : lv_anim_path_ease_out, false);
    }
    if(e->isi && tipe(k->o, &lv_label_class)) {
        free(k->teks);
        const char * s = lv_label_get_text(k->o);
        k->teks = malloc(strlen(s) + 1);
        if(k->teks) {
            strcpy(k->teks, s);
            uint32_t n = 0;
            for(; *s; s++) if((*s & 0xC0) != 0x80) n++;
            k->mengisi = n > 0;
            if(n) { tulis_huruf(k, 0); mulai_anim(k, ketik, 0, n, n * 55, t, lv_anim_path_linear, false); }
        }
    }
    else if(e->isi && (tipe(k->o, &lv_slider_class) || tipe(k->o, &lv_bar_class) || tipe(k->o, &lv_arc_class) || ui_widget_nilai(k->o, NULL))) {
        k->tujuan = nilai_kini(k->o);
        k->awal = tipe(k->o, &lv_slider_class) ? lv_slider_get_min_value(k->o) : tipe(k->o, &lv_bar_class) ? lv_bar_get_min_value(k->o) : tipe(k->o, &lv_arc_class) ? lv_arc_get_min_value(k->o) : 0;
        double a, b;
        if(ui_widget_rentang(k->o, &a, &b)) k->awal = (int32_t)a;
        k->mengisi = true;
        atur(k, k->awal);
        mulai_anim(k, maju_isi, 0, 1024, 900, t, lv_anim_path_ease_out, false);
    }
    if(e->gerak) mulai_anim(k, maju_gerak, 0, 1000, e->tempo < 200 ? 200 : e->tempo, e->masuk ? t + 2 * LAMA_MASUK + 50 : t, lv_anim_path_linear, true);
}

static void peristiwa(lv_event_t * e)
{
    keadaan_t * k = lv_event_get_user_data(e);
    if(k < st || k >= st + n_st || !k->o) return;
    switch(lv_event_get_code(e)) {
        case LV_EVENT_SCREEN_LOAD_START: jalankan(k); break;
        case LV_EVENT_SCREEN_UNLOADED: tuntas(k); break;
        case LV_EVENT_DELETE: lv_anim_del(k, NULL); k->o = NULL; break;
        case LV_EVENT_PRESSED: if(!ui_efek_diam) mulai_anim(k, riak, 0, 256, 420, 0, lv_anim_path_ease_out, false); break;
        case LV_EVENT_CLICKED: if(!ui_efek_diam) mulai_anim(k, getar, 0, 1000, 320, 0, lv_anim_path_linear, false); break;
        default: break;
    }
}

const ui_efek_t * ui_efek_ambil(int i) { return i >= 0 && i < n_st ? st[i].e : NULL; }

void ui_efek_lepas(void)
{
    for(int i = 0; i < n_st; i++) { lv_anim_del(&st[i], NULL); free(st[i].teks); }
    free(st);
    st = NULL;
    n_st = 0;
}

void ui_efek_mulai(const ui_efek_t * tabel, int n)
{
    ui_efek_lepas();
    st = calloc(n ? n : 1, sizeof(*st));
    if(!st) return;
    n_st = n;
    for(int i = 0; i < n; i++) {
        keadaan_t * k = &st[i];
        lv_obj_t * o = k->o = *tabel[i].o;
        k->e = &tabel[i];
        if(!o) continue;
        lv_obj_t * l = lv_obj_get_screen(o);
        k->opa = k->opa_kini = lv_obj_get_style_opa(o, LV_PART_MAIN);
        if(k->e->hias) buat_hias(k);
        if(k->e->gerak == UI_GERAK_DENYUT && lv_obj_get_style_shadow_width(o, LV_PART_MAIN) < 10) {
            lv_obj_set_style_shadow_width(o, 26, 0);
            lv_obj_set_style_shadow_color(o, lv_obj_get_style_bg_color(o, LV_PART_MAIN), 0);
        }
        if(k->e->tekan == UI_TEKAN_RIAK) {
            lv_obj_set_style_outline_width(o, 3, 0);
            lv_obj_set_style_outline_color(o, lv_obj_get_style_bg_color(o, LV_PART_MAIN), 0);
            lv_obj_set_style_outline_opa(o, 0, 0);
            lv_obj_add_event_cb(o, peristiwa, LV_EVENT_PRESSED, k);
        }
        if(k->e->tekan == UI_TEKAN_GETAR) lv_obj_add_event_cb(o, peristiwa, LV_EVENT_CLICKED, k);
        lv_obj_add_event_cb(o, peristiwa, LV_EVENT_DELETE, k);
        lv_obj_add_event_cb(l, peristiwa, LV_EVENT_SCREEN_LOAD_START, k);
        lv_obj_add_event_cb(l, peristiwa, LV_EVENT_SCREEN_UNLOADED, k);
        if(l == lv_scr_act()) jalankan(k);
    }
}
