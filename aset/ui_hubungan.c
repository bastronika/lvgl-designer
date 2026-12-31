/* Lihat ui_hubungan.h. */
#include "ui_hubungan.h"
#include "ui_widget.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if LVGL_VERSION_MAJOR >= 9
#define KELAS_BTN lv_button_class
#else
#define KELAS_BTN lv_btn_class
#endif
#define MAKS_DALAM 8 /* A mengubah B mengubah A ... harus berhenti */

static const ui_io_t * io;
static ui_hub_t * hub;
static int n_io, n_hub, dalam;
static bool mulai; /* penyelarasan awal: tindakan sekali jalan ditahan */
static double nilai_io[UI_MAKS_IO];
static bool pernah[UI_MAKS_IO];
static uint32_t n_event;
void (*ui_hub_pemantau)(lv_obj_t * o, int io);

/* Pengganti bila ui_io.cpp tidak dipakai. */
__attribute__((weak)) void ui_io_siapkan(const ui_io_t * a, int n) { (void)a; (void)n; }
__attribute__((weak)) void ui_io_tulis(int i, const ui_io_t * a, double v, const char * t) { (void)i; (void)a; (void)v; (void)t; }

static bool jenis(const lv_obj_t * o, const lv_obj_class_t * k) { return lv_obj_check_type((lv_obj_t *)o, k); }
static bool ada_centang(const lv_obj_t * o) { return jenis(o, &lv_switch_class) || jenis(o, &lv_checkbox_class); }
static bool keluaran(int i) { return io[i].jenis <= UI_IO_BL || io[i].jenis == UI_IO_SER; }
static int32_t bulat(double v)
{
    if(v != v) return 0;
    if(v > 2e9) v = 2e9;
    if(v < -2e9) v = -2e9;
    return (int32_t)(v < 0 ? v - 0.5 : v + 0.5);
}

/* ---------- membaca ---------- */
/* Punya nilai sendiri; selain itu (tombol, label, gambar) hanya ditekan/dilepas. */
static bool bernilai(const lv_obj_t * o)
{
    if(ui_widget_nilai((lv_obj_t *)o, NULL)) return true;
    return jenis(o, &lv_slider_class) || jenis(o, &lv_bar_class) || jenis(o, &lv_arc_class) || ada_centang(o)
           || jenis(o, &lv_dropdown_class) || jenis(o, &lv_roller_class) || jenis(o, &lv_textarea_class) || jenis(o, &lv_led_class);
}

static double baca(lv_obj_t * o)
{
    double v;
    if(ui_widget_nilai(o, &v)) return v;
    if(jenis(o, &lv_slider_class)) return lv_slider_get_value(o);
    if(jenis(o, &lv_bar_class)) return lv_bar_get_value(o);
    if(jenis(o, &lv_arc_class)) return lv_arc_get_value(o);
    if(ada_centang(o)) return lv_obj_has_state(o, LV_STATE_CHECKED);
    if(jenis(o, &lv_dropdown_class)) return lv_dropdown_get_selected(o);
    if(jenis(o, &lv_roller_class)) return lv_roller_get_selected(o);
    if(jenis(o, &lv_textarea_class)) return strtod(lv_textarea_get_text(o), NULL);
    if(jenis(o, &lv_led_class)) return lv_led_get_brightness(o) > 127;
    return 0;
}

static const char * baca_teks(lv_obj_t * o, char * b, uint32_t n)
{
    if(ui_widget_ada(o, NULL)) return ui_widget_teks(o, b, n);
    if(jenis(o, &lv_textarea_class)) return lv_textarea_get_text(o);
    if(jenis(o, &lv_dropdown_class)) { lv_dropdown_get_selected_str(o, b, n); return b; }
    if(jenis(o, &lv_roller_class)) { lv_roller_get_selected_str(o, b, n); return b; }
    return NULL;
}

static bool rentang(lv_obj_t * o, int i, double * a, double * b)
{
    *a = 0; *b = 1;
    if(!o) {
        switch(io[i].jenis) {
            case UI_IO_PWM: case UI_IO_BL: *b = 100; break;
            case UI_IO_SERVO: *b = 180; break;
            case UI_IO_ADC: case UI_IO_SER: *a = io[i].min; *b = io[i].max; break;
            default: break;
        }
        return *a != *b;
    }
    if(jenis(o, &lv_chart_class)) return false;
    if(ui_widget_rentang(o, a, b)) return *a != *b;
    if(jenis(o, &lv_slider_class)) { *a = lv_slider_get_min_value(o); *b = lv_slider_get_max_value(o); }
    else if(jenis(o, &lv_bar_class)) { *a = lv_bar_get_min_value(o); *b = lv_bar_get_max_value(o); }
    else if(jenis(o, &lv_arc_class)) { *a = lv_arc_get_min_value(o); *b = lv_arc_get_max_value(o); }
    else if(!ada_centang(o) && !jenis(o, &lv_led_class) && bernilai(o)) return false; /* pilihan dan teks */
    return *a != *b;
}

/* ---------- menjalankan ---------- */
static void jalan(ui_hub_t * h, double v, const char * teks);

/* Sumber berubah: jalankan semua hubungan "saat berubah" miliknya. */
static void sebar(lv_obj_t * o, int i)
{
    if(dalam >= MAKS_DALAM) return;
    dalam++;
    char b[128];
    double v = o ? baca(o) : nilai_io[i];
    for(int k = 0; k < n_hub; k++) {
        ui_hub_t * h = &hub[k];
        if(h->saat == UI_SAAT_UBAH && (o ? h->dari && *h->dari == o : !h->dari && h->dari_io == i))
            jalan(h, v, o ? baca_teks(o, b, sizeof(b)) : NULL);
    }
    if(ui_hub_pemantau) ui_hub_pemantau(o, i);
    dalam--;
}

static void tulis_io(int i, double v, const char * teks)
{
    double a, b;
    if(!keluaran(i)) return;
    if(io[i].jenis == UI_IO_OUT) v = v != 0;
    else if(io[i].jenis != UI_IO_SER && rentang(NULL, i, &a, &b)) v = v < a ? a : v > b ? b : v;
    bool beda = v != nilai_io[i];
    if(!beda && !teks && pernah[i]) return;
    nilai_io[i] = v;
    pernah[i] = true;
    ui_io_tulis(i, &io[i], v, teks);
    if(beda) sebar(NULL, i);
}

static void tulis_nilai(lv_obj_t * o, int i, double v)
{
    if(!o) { tulis_io(i, v, NULL); return; }
    double lama = baca(o);
    int32_t n = bulat(v);
    if(ui_widget_atur(o, v)) { }
    else if(jenis(o, &lv_slider_class)) lv_slider_set_value(o, n, LV_ANIM_OFF);
    else if(jenis(o, &lv_bar_class)) lv_bar_set_value(o, n, LV_ANIM_OFF);
    else if(jenis(o, &lv_arc_class)) lv_arc_set_value(o, n);
    else if(jenis(o, &lv_dropdown_class)) lv_dropdown_set_selected(o, n < 0 ? 0 : n);
    else if(jenis(o, &lv_roller_class)) lv_roller_set_selected(o, n < 0 ? 0 : n, LV_ANIM_OFF);
    else if(jenis(o, &lv_chart_class)) {
        lv_chart_series_t * s = lv_chart_get_series_next(o, NULL);
        if(s) lv_chart_set_next_value(o, s, n);
        return;
    }
    else if(ada_centang(o)) { if(v != 0) lv_obj_add_state(o, LV_STATE_CHECKED); else lv_obj_clear_state(o, LV_STATE_CHECKED); }
    else if(jenis(o, &lv_led_class)) { if(v != 0) lv_led_on(o); else lv_led_off(o); }
    else return;
    if(baca(o) != lama) sebar(o, -1);
}

/* Nyala = nilai tertinggi, mati = nilai terendah. */
static void tulis_nyala(lv_obj_t * o, int i, bool ya)
{
    double a, b;
    if(rentang(o, i, &a, &b)) tulis_nilai(o, i, ya ? b : a);
}

static bool nyala(lv_obj_t * o, int i)
{
    double a, b;
    return rentang(o, i, &a, &b) && (o ? baca(o) : nilai_io[i]) != a;
}

static void tulis_teks(lv_obj_t * o, const char * t)
{
    if(!o || ui_widget_tulis(o, t)) return;
    if(jenis(o, &KELAS_BTN)) o = lv_obj_get_child(o, 0);
    if(!o) return;
    if(jenis(o, &lv_label_class)) lv_label_set_text(o, t);
    else if(jenis(o, &lv_checkbox_class)) lv_checkbox_set_text(o, t);
    else if(jenis(o, &lv_textarea_class)) {
        if(strcmp(lv_textarea_get_text(o), t) == 0) return;
        uint32_t n = n_event;
        lv_textarea_set_text(o, t);
        if(n == n_event) sebar(o, -1); /* sebagian versi LVGL tidak mengirim event */
    }
}

static void tulis_format(const ui_hub_t * h, lv_obj_t * o, double v, const char * teks)
{
    char angka[24];
    if(!teks) {
        static const int32_t P[] = {1, 10, 100, 1000};
        int32_t p = P[h->des > 3 ? 3 : h->des], n = bulat(v * p);
        uint32_t m = n < 0 ? 0u - (uint32_t)n : (uint32_t)n;
        if(p == 1) snprintf(angka, sizeof(angka), "%s%u", n < 0 ? "-" : "", (unsigned)m);
        else snprintf(angka, sizeof(angka), "%s%u.%0*u", n < 0 ? "-" : "", (unsigned)(m / p), h->des > 3 ? 3 : h->des, (unsigned)(m % p));
        teks = angka;
    }
    const char * f = h->fmt && h->fmt[0] ? h->fmt : "{}", * q = strstr(f, "{}");
    if(!q) { tulis_teks(o, f); return; }
    size_t a = q - f, n = strlen(teks), c = strlen(q + 2);
    char * b = malloc(a + n + c + 1);
    if(!b) return;
    memcpy(b, f, a);
    memcpy(b + a, teks, n);
    memcpy(b + a + n, q + 2, c + 1);
    tulis_teks(o, b);
    free(b);
}

static void tampil(lv_obj_t * o, bool ya)
{
    if(!o) return;
    if(ya) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void jalan(ui_hub_t * h, double v, const char * teks)
{
    lv_obj_t * o = h->ke ? *h->ke : NULL, * d = h->dari ? *h->dari : NULL;
    int i = h->ke_io;
    if(!o && (h->ke || i < 0 || i >= n_io)) return;
    bool cocok = h->op == '>' ? v > h->ambang : h->op == '<' ? v < h->ambang : h->op == '=' ? v == h->ambang : true;

    if(h->aksi <= UI_TAMPIL) {
        double a = 0, b = 1, c, e;
        bool ada = h->op != 0 || rentang(d, h->dari_io, &a, &b);
        if(h->op) { v = cocok; teks = NULL; }
        switch(h->aksi) {
            case UI_NILAI:
                if(!o && teks && io[i].jenis == UI_IO_SER) { tulis_io(i, v, teks); break; }
                if(h->skala && ada && rentang(o, i, &c, &e)) v = c + (v - a) * (e - c) / (b - a);
                tulis_nilai(o, i, v);
                break;
            case UI_IKUT: tulis_nyala(o, i, v != 0); break;
            case UI_TEKS: tulis_format(h, o, v, teks); break;
            default: tampil(o, v != 0); break;
        }
        return;
    }

    if(h->saat == UI_SAAT_UBAH) {
        if(h->op) { /* hanya saat syarat mulai terpenuhi, bukan terus-menerus */
            bool tadi = h->tadi;
            h->tadi = cocok;
            if(!cocok || tadi) return;
        }
        else if(mulai || (d && !bernilai(d) && v == 0)) return;
        if(mulai && (h->aksi == UI_TAMBAH || h->aksi == UI_TUKAR || h->aksi == UI_TUKAR_TAMPIL || h->aksi == UI_LAYAR)) return;
    }
    else if(!cocok) return;

    switch(h->aksi) {
        case UI_ISI_NILAI: tulis_nilai(o, i, h->nilai); break;
        case UI_TAMBAH: tulis_nilai(o, i, (o ? baca(o) : nilai_io[i]) + h->nilai); break;
        case UI_NYALAKAN: tulis_nyala(o, i, true); break;
        case UI_MATIKAN: tulis_nyala(o, i, false); break;
        case UI_TUKAR: tulis_nyala(o, i, !nyala(o, i)); break;
        case UI_ISI_TEKS: tulis_teks(o, h->fmt ? h->fmt : ""); break;
        case UI_TAMPILKAN: tampil(o, true); break;
        case UI_SEMBUNYIKAN: tampil(o, false); break;
        case UI_TUKAR_TAMPIL: if(o) tampil(o, lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)); break;
        case UI_LAYAR: if(o && !lv_obj_get_parent(o)) lv_scr_load(o); break;
        default: break;
    }
}

/* ---------- pemicu ---------- */
static void event(lv_event_t * e)
{
    ui_hub_t * h = lv_event_get_user_data(e);
    if(h < hub || h >= hub + n_hub) return;
    lv_obj_t * o = *h->dari;
    char b[128];
    n_event++;
    if(dalam >= MAKS_DALAM) return;
    dalam++;
    double v = bernilai(o) ? baca(o) : lv_event_get_code(e) == LV_EVENT_PRESSED || h->saat != UI_SAAT_UBAH;
    jalan(h, v, baca_teks(o, b, sizeof(b)));
    dalam--;
}

static void pasang(ui_hub_t * h)
{
    lv_obj_t * o = *h->dari;
    if(h->saat == UI_SAAT_UBAH && bernilai(o)) { lv_obj_add_event_cb(o, event, LV_EVENT_VALUE_CHANGED, h); return; }
    if(!lv_obj_get_parent(o)) return;
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    if(h->saat == UI_SAAT_KLIK) lv_obj_add_event_cb(o, event, LV_EVENT_CLICKED, h);
    if(h->saat == UI_SAAT_TEKAN || h->saat == UI_SAAT_UBAH) lv_obj_add_event_cb(o, event, LV_EVENT_PRESSED, h);
    if(h->saat == UI_SAAT_LEPAS || h->saat == UI_SAAT_UBAH) {
        lv_obj_add_event_cb(o, event, LV_EVENT_RELEASED, h);
        lv_obj_add_event_cb(o, event, LV_EVENT_PRESS_LOST, h);
    }
}

void ui_hub_masuk(int i, double v)
{
    if(i < 0 || i >= n_io) return;
    double lama = nilai_io[i];
    bool awal = !pernah[i];
    if(!awal && v == lama) return;
    nilai_io[i] = v;
    pernah[i] = true;
    mulai = awal;
    sebar(NULL, i);
    mulai = false;
    if(awal || (lama != 0) == (v != 0)) return;
    for(int k = 0; k < n_hub; k++) {
        ui_hub_t * h = &hub[k];
        if(h->dari || h->dari_io != i || h->saat == UI_SAAT_UBAH) continue;
        if((h->saat == UI_SAAT_LEPAS) == (v == 0)) jalan(h, 1, NULL);
    }
}

double ui_hub_nilai(lv_obj_t * o, int i) { return o ? baca(o) : i >= 0 && i < n_io ? nilai_io[i] : 0; }
void ui_hub_atur(lv_obj_t * o, int i, double v) { if(o || (i >= 0 && i < n_io)) tulis_nilai(o, i, v); }
void ui_hub_teks(lv_obj_t * o, int i, const char * t)
{
    if(o) tulis_teks(o, t);
    else if(i >= 0 && i < n_io && io[i].jenis == UI_IO_SER) tulis_io(i, strtod(t, NULL), t);
}
const char * ui_hub_baca_teks(lv_obj_t * o, char * b, uint32_t n)
{
    if(jenis(o, &KELAS_BTN)) o = lv_obj_get_child(o, 0);
    if(!o) return NULL;
    if(jenis(o, &lv_label_class)) return lv_label_get_text(o);
    if(jenis(o, &lv_checkbox_class)) return lv_checkbox_get_text(o);
    return baca_teks(o, b, n);
}

void ui_hub_lepas(void) { n_io = n_hub = 0; }
int ui_hub_jumlah_io(void) { return n_io; }
const ui_io_t * ui_hub_io(int i) { return i >= 0 && i < n_io ? &io[i] : NULL; }

void ui_hub_mulai(const ui_io_t * a, int na, ui_hub_t * h, int nh)
{
    io = a; n_io = na > UI_MAKS_IO ? UI_MAKS_IO : na;
    hub = h; n_hub = nh;
    dalam = 0;
    memset(nilai_io, 0, sizeof(nilai_io));
    memset(pernah, 0, sizeof(pernah));
    ui_io_siapkan(io, n_io);
    mulai = true;
    for(int i = 0; i < n_io; i++)
        if(io[i].jenis <= UI_IO_BL) { nilai_io[i] = io[i].awal; pernah[i] = true; ui_io_tulis(i, &io[i], io[i].awal, NULL); }
    for(int k = 0; k < n_hub; k++) {
        hub[k].tadi = false;
        if(hub[k].dari) pasang(&hub[k]);
    }
    /* Selaraskan tujuan dengan keadaan awal sumbernya. */
    for(int k = 0; k < n_hub; k++) {
        if(hub[k].saat != UI_SAAT_UBAH) continue;
        char b[128];
        if(hub[k].dari) jalan(&hub[k], baca(*hub[k].dari), baca_teks(*hub[k].dari, b, sizeof(b)));
        else if(hub[k].dari_io >= 0 && hub[k].dari_io < n_io && io[hub[k].dari_io].jenis <= UI_IO_BL) jalan(&hub[k], nilai_io[hub[k].dari_io], NULL);
    }
    mulai = false;
}
