/* Urutan panggilan di sini sengaja mengikuti gen() di index.html baris demi
 * baris. Mengubah salah satunya berarti mengubah keduanya, lalu jalankan
 * uji.py. Nama API memakai ejaan LVGL 8; LVGL 9 menyediakan aliasnya. */
#include "mesin.h"
#include "cJSON.h"
#include "ui_hubungan.h"
#include "ui_efek.h"
#include "ui_widget.h"
#include "logika.h"
#if LVGL_VERSION_MAJOR >= 9
#include "src/display/lv_display_private.h" /* prev_scr, lihat mesin_muat() */
#if __has_include("src/misc/cache/instance/lv_image_cache.h")
#include "src/misc/cache/instance/lv_image_cache.h"
#else
#include "src/misc/cache/lv_image_cache.h"
#endif
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAKS_LAYAR 32
#define MAKS_DALAM 17
#define UTAMA (LV_PART_MAIN | LV_STATE_DEFAULT)

typedef struct { const char * id, * nama; lv_obj_t * o; } ta_t;
typedef struct { lv_obj_t * kb; const char * ta; } kb_t;

static lv_obj_t * layar[MAKS_LAYAR];
static int jumlah;

/* keadaan selama satu kali muat */
static lv_obj_t * baru[MAKS_LAYAR];
static const cJSON * daftar_layar;
static ta_t * ta; static int n_ta;
static kb_t * kb; static int n_kb;
static int layar_ke, anak_ke; /* nomor widget yang langsung di layar; -1 di dalam panel */
static ta_t * wid; static int n_wid; /* semua widget, untuk hubungan */
static const char * galat;

/* animasi: tabel untuk ui_efek.c beserta penunjuk objeknya */
typedef struct { ui_efek_t * e; lv_obj_t ** o; int n; } efek_t;
static efek_t efek;

/* ---------- pembacaan JSON ---------- */
/* Ribuan potongan kecil JSON diambil dari beberapa blok besar dan dibuang sekaligus:
 * jauh lebih cepat daripada malloc() dan free() satu per satu, terutama di PSRAM. */
#define ISI_BLOK 65536
typedef struct blok { struct blok * lanjut; size_t pakai, isi; } blok_t;
static blok_t * blok;
static void * blok_ambil(size_t n)
{
    n = (n + 7) & ~(size_t)7;
    if(!blok || blok->isi - blok->pakai < n) {
        size_t isi = n > ISI_BLOK ? n : ISI_BLOK;
        blok_t * b = malloc(sizeof(blok_t) + 8 + isi);
        if(!b) return NULL;
        b->lanjut = blok; b->pakai = 0; b->isi = isi;
        blok = b;
    }
    uint8_t * p = (uint8_t *)(((uintptr_t)(blok + 1) + 7) & ~(uintptr_t)7) + blok->pakai;
    blok->pakai += n;
    return p;
}
static void blok_diam(void * p) { (void)p; }
static void blok_buang(void) { while(blok) { blok_t * b = blok; blok = b->lanjut; free(b); } }
static cJSON * baca_json(const char * json)
{
    cJSON_Hooks h = {blok_ambil, blok_diam};
    cJSON_InitHooks(&h);
    cJSON * akar = cJSON_Parse(json);
    cJSON_InitHooks(NULL);
    return akar;
}

static const cJSON * ambil(const cJSON * o, const char * k) { return cJSON_GetObjectItemCaseSensitive(o, k); }

static const char * teks(const cJSON * o, const char * k)
{
    const cJSON * v = ambil(o, k);
    return cJSON_IsString(v) ? v->valuestring : "";
}

static bool kosong(const cJSON * o, const char * k)
{
    const cJSON * v = ambil(o, k);
    return !v || cJSON_IsNull(v) || (cJSON_IsString(v) && !v->valuestring[0]);
}

static int32_t batasi(double d)
{
    if(!(d > -1e6)) return d == d ? -1000000 : 0;
    return d < 1e6 ? (int32_t)d : 1000000;
}

static int32_t angka(const cJSON * o, const char * k)
{
    const cJSON * v = ambil(o, k);
    if(cJSON_IsNumber(v)) return batasi(v->valuedouble);
    if(cJSON_IsString(v)) return batasi(strtod(v->valuestring, NULL));
    return cJSON_IsTrue(v) ? 1 : 0;
}

/* LVGL membagi dengan (maks-min): tidak boleh nol. */
static int32_t maks(const cJSON * p) { return angka(p, "max") == angka(p, "min") ? angka(p, "max") + 1 : angka(p, "max"); }

static bool benar(const cJSON * o, const char * k) { return cJSON_IsTrue(ambil(o, k)); }

static lv_color_t warna(const char * s) { return lv_color_hex((uint32_t)strtoul(s[0] == '#' ? s + 1 : s, NULL, 16)); }

/* Warna teks yang terbaca di atas warna s; sama dengan teksDi() di index.html. */
static lv_color_t teks_di(const char * s)
{
    uint32_t n = strtoul(s[0] == '#' ? s + 1 : s, NULL, 16);
    return lv_color_hex((n >> 16) * 299 + (n >> 8 & 255) * 587 + (n & 255) * 114 > 150000 ? 0x000000 : 0xffffff);
}

/* ---------- sumber daya ---------- */
static const lv_font_t * font(int32_t px)
{
    switch(px) {
#define F(n) case n: return &lv_font_montserrat_##n;
        F(8) F(10) F(12) F(14) F(16) F(18) F(20) F(22) F(24) F(26) F(28) F(30) F(32) F(36) F(40) F(48)
#undef F
    }
    return NULL;
}

/* Pengganti untuk gambar yang hanya berupa nama variabel di firmware pengguna. */
#define SISI 32
static uint32_t piksel[SISI * SISI];
static const lv_img_dsc_t gambar = {
#if LVGL_VERSION_MAJOR >= 9
    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_ARGB8888, .w = SISI, .h = SISI, .stride = SISI * 4 },
#else
    .header = { .cf = LV_IMG_CF_TRUE_COLOR_ALPHA, .w = SISI, .h = SISI },
#endif
    .data_size = sizeof(piksel), .data = (const uint8_t *)piksel
};

/* Tata letak: lihat paket() di aset/gambar.js. */
typedef struct { char nama[48]; uint16_t w, h; uint32_t fmt, letak, ukuran; } entri_t;
typedef struct { const char * nama; lv_img_dsc_t d; } gbr_t;
static gbr_t * gbr, * gbr_baru;
static int n_gbr_baru;

static const char * baca_paket(const uint8_t * b, uint32_t panjang)
{
    gbr_baru = NULL; n_gbr_baru = 0;
    if(!b || panjang == 0) return NULL;
    if(panjang < 32 || memcmp(b, "BTRG", 4) != 0) return "paket gambar rusak";
    b += 16; panjang -= 16;
    uint32_t n;
    memcpy(&n, b, 4);
    if(n > (panjang - 16) / sizeof(entri_t)) return "paket gambar rusak";
    if(n == 0) return NULL;
    gbr_baru = calloc(n, sizeof(*gbr_baru));
    if(!gbr_baru) return "memori habis";
    const entri_t * e = (const entri_t *)(b + 16);
    for(uint32_t i = 0; i < n; i++, e++) {
        static const uint8_t BPP[] = {4, 2, 3};
        if(e->nama[47] || e->fmt > 2 || !e->w || !e->h || e->w > 2047 || e->h > 2047 || e->letak % 4
           || e->ukuran != (uint32_t)e->w * e->h * BPP[e->fmt] || e->letak > panjang || e->ukuran > panjang - e->letak)
            return "paket gambar rusak";
        lv_img_dsc_t * d = &gbr_baru[i].d;
        gbr_baru[i].nama = e->nama;
        d->header.w = e->w;
        d->header.h = e->h;
#if LVGL_VERSION_MAJOR >= 9
        d->header.magic = LV_IMAGE_HEADER_MAGIC;
        d->header.cf = e->fmt == 0 ? LV_COLOR_FORMAT_ARGB8888 : e->fmt == 1 ? LV_COLOR_FORMAT_RGB565 : LV_COLOR_FORMAT_RGB565A8;
        d->header.stride = e->w * (e->fmt == 0 ? 4 : 2);
#else
        if(e->fmt != 0) return "format gambar tidak didukung";
        d->header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
#endif
        d->data = b + e->letak;
        d->data_size = e->ukuran;
    }
    n_gbr_baru = n;
    return NULL;
}

/* Varian gambar seukuran pemakaiannya; NULL bila tidak ada di paket. */
static const lv_img_dsc_t * cari_gambar(const char * nama, int32_t w, int32_t h, bool isi)
{
    char v[64];
    snprintf(v, sizeof(v), "%s_%s%dx%d", nama, isi ? "isi" : "", (int)w, (int)h);
    for(int i = 0; i < n_gbr_baru; i++) if(strcmp(gbr_baru[i].nama, v) == 0) return &gbr_baru[i].d;
    return NULL;
}

/* Ubin gradasi dari gradasi() di aset/gambar.js. */
static const lv_img_dsc_t * cari_gradasi(const char * a, const char * b, bool hor, int32_t n)
{
    char v[64];
    if(strlen(a) != 7 || strlen(b) != 7) return NULL;
    snprintf(v, sizeof(v), "grad_%s_%s_%s%d", a + 1, b + 1, hor ? "hor" : "ver", (int)n);
    for(char * c = v; *c; c++) if(*c >= 'A' && *c <= 'Z') *c += 'a' - 'A';
    for(int i = 0; i < n_gbr_baru; i++) if(strcmp(gbr_baru[i].nama, v) == 0) return &gbr_baru[i].d;
    return NULL;
}

/* ---------- event: pindah layar ---------- */
static const struct { const char * nama; lv_scr_load_anim_t a; } ANIM[] = {
    {"none", LV_SCR_LOAD_ANIM_NONE}, {"fade", LV_SCR_LOAD_ANIM_FADE_IN},
    {"left", LV_SCR_LOAD_ANIM_MOVE_LEFT}, {"right", LV_SCR_LOAD_ANIM_MOVE_RIGHT},
    {"top", LV_SCR_LOAD_ANIM_MOVE_TOP}, {"bottom", LV_SCR_LOAD_ANIM_MOVE_BOTTOM},
};

static void pindah(lv_event_t * e)
{
    uintptr_t d = (uintptr_t)lv_event_get_user_data(e);
    int tujuan = d & 0xff, a = d >> 8;
    if(tujuan >= jumlah) return;
    if(a) lv_scr_load_anim(layar[tujuan], ANIM[a].a, 300, 0, false);
    else lv_scr_load(layar[tujuan]);
}

static void pasang_event(lv_obj_t * o, const cJSON * e)
{
    const char * go = teks(e, "go");
    if(!go[0]) return;
    int tujuan = 0;
    const cJSON * s;
    cJSON_ArrayForEach(s, daftar_layar) {
        if(strcmp(teks(s, "id"), go) == 0) break;
        tujuan++;
    }
    if(!s) return;
    const char * ev = teks(e, "ev");
    lv_event_code_t kode = LV_EVENT_CLICKED;
    if(strcmp(ev, "value") == 0) kode = LV_EVENT_VALUE_CHANGED;
    else if(strcmp(ev, "pressed") == 0) kode = LV_EVENT_PRESSED;
    else if(strcmp(ev, "released") == 0) kode = LV_EVENT_RELEASED;
    uintptr_t a = 0;
    for(unsigned i = 0; i < sizeof(ANIM) / sizeof(ANIM[0]); i++)
        if(strcmp(teks(e, "anim"), ANIM[i].nama) == 0) a = i;
    lv_obj_add_event_cb(o, pindah, kode, (void *)(a << 8 | (uintptr_t)tujuan));
}

/* ---------- widget ---------- */
static void grafik(lv_obj_t * o, const cJSON * p, const char * ic)
{
    /* Sama dengan titikGrafik() di index.html: bagian kosong = 0, "-" = titik yang belum
     * terisi, bukan angka = dilewati. */
    const char * s = teks(p, "pts");
    int n = 0;
    for(int tahap = 0; tahap < 2; tahap++) {
        lv_chart_series_t * seri = NULL;
        if(tahap) {
            bool batang = strcmp(teks(p, "ctype"), "bar") == 0;
            if(batang && n < 2) n = 2; /* LVGL membagi dengan (n-1) */
            lv_chart_set_type(o, batang ? LV_CHART_TYPE_BAR : LV_CHART_TYPE_LINE);
            lv_chart_set_point_count(o, n ? n : 1);
            lv_chart_set_range(o, LV_CHART_AXIS_PRIMARY_Y, angka(p, "min"), maks(p));
            seri = lv_chart_add_series(o, ic[0] ? warna(ic) : lv_palette_main(LV_PALETTE_BLUE), LV_CHART_AXIS_PRIMARY_Y);
        }
        for(const char * q = s;; q++) {
            char * akhir;
            double d = strtod(q, &akhir);
            bool belum = akhir == q && *q == '-';
            if(akhir == q) { d = 0; akhir += belum; }
            akhir += strspn(akhir, " \t\r\n");
            if(*akhir == ',' || !*akhir) {
                if(tahap) lv_chart_set_next_value(o, seri, belum ? LV_CHART_POINT_NONE : batasi(d));
                else n++;
            }
            q = strchr(akhir, ',');
            if(!q) break;
        }
    }
}

/* Posisi dan ukuran, langsung setelah objek dibuat: beberapa setelan sesudahnya
 * (mis. textarea satu baris) mengubah tinggi lagi. */
static void ukuran(lv_obj_t * o, const cJSON * w, bool isi)
{
    /* Tampilannya dihitung ulang sekali di widget(), bukan sekali per isian gaya. */
    lv_obj_enable_style_refresh(false);
    lv_obj_set_pos(o, angka(w, "x"), angka(w, "y"));
    if(isi) lv_obj_set_size(o, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    else lv_obj_set_size(o, angka(w, "w"), angka(w, "h"));
}

static double pecahan(const cJSON * o, const char * k)
{
    const cJSON * v = ambil(o, k);
    double d = cJSON_IsNumber(v) ? v->valuedouble : cJSON_IsString(v) ? strtod(v->valuestring, NULL) : cJSON_IsTrue(v);
    return d > 1e6 ? 1e6 : d < -1e6 ? -1e6 : d == d ? d : 0;
}

static int cari(const char * v, const char * const * d, int n)
{
    for(int i = 0; i < n; i++) if(strcmp(v, d[i]) == 0) return i;
    return -1;
}
#define CARI(v, d) cari(v, d, sizeof(d) / sizeof(d[0]))
#define PILIH(v, d) (CARI(v, d) + 1)

/* Widget dari ui_widget.c; urutannya sama dengan ui_widget_jenis_t. */
static const char * const TAMBAHAN[] = {"jarum", "tabel", "garis", "qr", "angka", "kal", "grup", "sinyal", "pejalan", "mundur", "simpang", "fase", "denah"};
static lv_obj_t * tambahan(int jenis, lv_obj_t * induk, const cJSON * p)
{
    static const char * const BENTUK[] = {"datar", "tegak", "turun", "naik"}, * const SIMBOL[] = {"bulat", "lurus", "kiri", "kanan"},
        * const STATUS[] = {"padam", "merah", "kuning", "hijau", "kuning_kedip", "merah_kedip", "hijau_kedip"}, * const LENGAN[] = {"utara", "timur", "selatan", "barat"};
    char lengan[5] = "----", lajur[160];
    ui_widget_t u = {0};
    int b = CARI(teks(p, "bentuk"), BENTUK);
    u.jenis = jenis;
    u.nilai = pecahan(p, jenis == UI_GRUP ? "sel" : "val");
    u.min = pecahan(p, "min"); u.max = pecahan(p, "max"); u.langkah = pecahan(p, "langkah");
    u.ada_awas = !kosong(p, "awas"); u.awas = pecahan(p, "awas");
    u.des = angka(p, "des"); u.bagi = angka(p, "bagi"); u.kolom = angka(p, "kolom");
    u.bentuk = b < 0 ? 0 : b; u.tebal = angka(p, "tebal"); u.putus = benar(p, "putus"); u.panah = benar(p, "panah");
    u.kepala = benar(p, "kepala"); u.satuan = teks(p, "satuan"); u.lebar = teks(p, "lebar");
    u.teks = teks(p, jenis == UI_TABEL ? "isi" : jenis == UI_QR ? "text" : jenis == UI_KALENDER ? "tgl" : "opts");
    if(jenis == UI_SINYAL || jenis == UI_PEJALAN) {
        int l = CARI(teks(p, "simbol"), SIMBOL), v = CARI(teks(p, "status"), STATUS);
        u.bentuk = l < 0 ? 0 : l; u.nilai = v < 0 ? 0 : v; u.datar = benar(p, "mendatar");
    }
    if(jenis == UI_MUNDUR) u.bagi = angka(p, "digit");
    if(jenis == UI_SIMPANG) {
        for(int i = 0; i < 4; i++) { int v = CARI(teks(p, LENGAN[i]), STATUS); if(v >= 0) lengan[i] = '0' + v; }
        u.teks = lengan;
    }
    if(jenis == UI_DENAH) {
        snprintf(lajur, sizeof(lajur), "%.36s|%.36s|%.36s|%.36s", teks(p, "lajurU"), teks(p, "lajurT"), teks(p, "lajurS"), teks(p, "lajurB"));
        u.teks = lajur; u.lebar = teks(p, "lampu"); u.nilai = pecahan(p, "aktif"); u.zebra = benar(p, "zebra"); u.arus = benar(p, "arus");
    }
    if(jenis == UI_FASE) u.teks = teks(p, "fase");
    return ui_widget_buat(induk, &u);
}

static lv_obj_t * buat(const char * t, lv_obj_t * induk, const cJSON * w, const cJSON * p, const char * ic)
{
    lv_obj_t * o;
#define JENIS(n) (strcmp(t, n) == 0)
    if(JENIS("obj")) {
        o = lv_obj_create(induk); ukuran(o, w, false);
        lv_obj_set_style_pad_all(o, angka(p, "pad"), UTAMA);
        if(!benar(p, "scroll")) lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    }
    else if(JENIS("btn")) {
        o = lv_btn_create(induk); ukuran(o, w, false);
        lv_obj_t * l = lv_label_create(o);
        lv_label_set_text(l, teks(p, "text"));
        lv_obj_center(l);
    }
    else if(JENIS("label")) { o = lv_label_create(induk); ukuran(o, w, benar(p, "auto")); lv_label_set_text(o, teks(p, "text")); }
    else if(JENIS("slider")) {
        o = lv_slider_create(induk); ukuran(o, w, false);
        lv_slider_set_range(o, angka(p, "min"), maks(p));
        lv_slider_set_value(o, angka(p, "val"), LV_ANIM_OFF);
    }
    else if(JENIS("bar")) {
        o = lv_bar_create(induk); ukuran(o, w, false);
        lv_bar_set_range(o, angka(p, "min"), maks(p));
        lv_bar_set_value(o, angka(p, "val"), LV_ANIM_OFF);
    }
    else if(JENIS("arc")) {
        o = lv_arc_create(induk); ukuran(o, w, false);
        lv_arc_set_range(o, angka(p, "min"), maks(p));
        lv_arc_set_value(o, angka(p, "val"));
    }
    else if(JENIS("sw")) { o = lv_switch_create(induk); ukuran(o, w, false); if(benar(p, "chk")) lv_obj_add_state(o, LV_STATE_CHECKED); }
    else if(JENIS("cb")) {
        o = lv_checkbox_create(induk); ukuran(o, w, benar(p, "auto"));
        lv_checkbox_set_text(o, teks(p, "text"));
        if(benar(p, "chk")) lv_obj_add_state(o, LV_STATE_CHECKED);
    }
    else if(JENIS("spin")) {
#if LVGL_VERSION_MAJOR >= 9
        o = lv_spinner_create(induk); ukuran(o, w, false);
        lv_spinner_set_anim_params(o, 1000, 60);
#else
        o = lv_spinner_create(induk, 1000, 60); ukuran(o, w, false);
#endif
    }
    else if(JENIS("led")) {
        o = lv_led_create(induk); ukuran(o, w, false);
        lv_led_set_color(o, warna(teks(p, "color")));
        if(benar(p, "on")) lv_led_on(o); else lv_led_off(o);
    }
    else if(JENIS("ta")) {
        o = lv_textarea_create(induk); ukuran(o, w, false);
        if(benar(p, "one")) lv_textarea_set_one_line(o, true);
        if(!kosong(p, "ph")) lv_textarea_set_placeholder_text(o, teks(p, "ph"));
        lv_textarea_set_text(o, teks(p, "text"));
    }
    else if(JENIS("dd")) {
        o = lv_dropdown_create(induk); ukuran(o, w, false);
        lv_dropdown_set_options(o, teks(p, "opts"));
        lv_dropdown_set_selected(o, angka(p, "sel"));
    }
    else if(JENIS("roller")) {
        o = lv_roller_create(induk); ukuran(o, w, false);
        lv_roller_set_options(o, teks(p, "opts"), LV_ROLLER_MODE_NORMAL);
        lv_roller_set_selected(o, angka(p, "sel"), LV_ANIM_OFF);
        lv_obj_set_height(o, angka(w, "h"));
    }
    else if(JENIS("img")) { o = lv_img_create(induk); ukuran(o, w, false); 
        const lv_img_dsc_t * g = cari_gambar(teks(p, "src"), angka(w, "w"), angka(w, "h"), false);
        lv_img_set_src(o, g ? g : &gambar);
    }
    else if(JENIS("chart")) { o = lv_chart_create(induk); ukuran(o, w, false); grafik(o, p, ic); }
    else if(JENIS("kb")) { o = lv_keyboard_create(induk); lv_obj_set_align(o, LV_ALIGN_TOP_LEFT); ukuran(o, w, false); }
    else {
        int j = CARI(t, TAMBAHAN);
        o = j < 0 ? NULL : tambahan(j, induk, p);
        if(o) ukuran(o, w, false);
    }
    return o;
}

/* Kaca buram dari kaca() di aset/gambar.js: latarnya sudah jadi satu gambar. */
static void gaya_kaca(lv_obj_t * o, const cJSON * s)
{
    char v[32];
    if(anak_ke < 0) return;
    snprintf(v, sizeof(v), "kaca_%d_%d", layar_ke, anak_ke);
    for(int i = 0; i < n_gbr_baru; i++) {
        if(strcmp(gbr_baru[i].nama, v)) continue;
        lv_obj_set_style_bg_opa(o, 0, UTAMA);
        lv_obj_set_style_bg_img_src(o, &gbr_baru[i].d, UTAMA);
        if(kosong(s, "rad")) lv_obj_set_style_radius(o, 8, UTAMA);
    }
}

static void gaya(lv_obj_t * o, const char * t, const cJSON * s)
{
    const lv_style_selector_t tekan = LV_PART_MAIN | LV_STATE_PRESSED;
    const char * v = teks(s, "bg");
    if(v[0]) {
        lv_obj_set_style_bg_color(o, warna(v), UTAMA);
        lv_obj_set_style_bg_opa(o, kosong(s, "opa") ? 255 : angka(s, "opa"), UTAMA);
    }
    else if(!kosong(s, "opa")) lv_obj_set_style_bg_opa(o, angka(s, "opa"), UTAMA);
    if((v = teks(s, "bg2"))[0]) {
        lv_obj_set_style_bg_grad_color(o, warna(v), UTAMA);
        lv_obj_set_style_bg_grad_dir(o, strcmp(teks(s, "gd"), "hor") == 0 ? LV_GRAD_DIR_HOR : LV_GRAD_DIR_VER, UTAMA);
    }
    if(!kosong(s, "rad")) lv_obj_set_style_radius(o, angka(s, "rad") >= 999 ? LV_RADIUS_CIRCLE : angka(s, "rad"), UTAMA);
    if(!kosong(s, "bw")) lv_obj_set_style_border_width(o, angka(s, "bw"), UTAMA);
    if((v = teks(s, "bc"))[0]) lv_obj_set_style_border_color(o, warna(v), UTAMA);
    if((v = teks(s, "tc"))[0]) lv_obj_set_style_text_color(o, warna(v), UTAMA);
    const lv_font_t * f = font(angka(s, "font"));
    if(f) lv_obj_set_style_text_font(o, f, UTAMA);
    if((v = teks(s, "al"))[0])
        lv_obj_set_style_text_align(o, v[0] == 'l' ? LV_TEXT_ALIGN_LEFT : v[0] == 'r' ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_CENTER, UTAMA);
#define ANGKA(k, f) if(!kosong(s, k)) lv_obj_set_style_##f(o, angka(s, k), UTAMA)
#define WARNA(k, f) if((v = teks(s, k))[0]) lv_obj_set_style_##f(o, warna(v), UTAMA)
    ANGKA("bo", border_opa);
    ANGKA("opv", opa);
    ANGKA("to", text_opa);
    ANGKA("ls", text_letter_space);
    ANGKA("sh", shadow_width);
    WARNA("shc", shadow_color);
    ANGKA("sho", shadow_opa);
    ANGKA("shx", shadow_ofs_x);
    ANGKA("shy", shadow_ofs_y);
    ANGKA("shs", shadow_spread);
    gaya_kaca(o, s);
    v = teks(s, "tk");
    if(strcmp(v, "ciut") == 0) {
        lv_obj_set_style_transform_width(o, -4, tekan);
        lv_obj_set_style_transform_height(o, -4, tekan);
    }
    else if(strcmp(v, "cahaya") == 0) {
        lv_obj_set_style_shadow_width(o, 28, tekan);
        lv_obj_set_style_shadow_color(o, warna(kosong(s, "bg") ? "#2196f3" : teks(s, "bg")), tekan);
        lv_obj_set_style_shadow_opa(o, 170, tekan);
        lv_obj_set_style_shadow_spread(o, 2, tekan);
    }
    if((v = teks(s, "ic"))[0]) {
        lv_color_t c = warna(v);
        const lv_style_selector_t ind = LV_PART_INDICATOR | LV_STATE_DEFAULT, cek = LV_PART_INDICATOR | LV_STATE_CHECKED,
                                  knob = LV_PART_KNOB | LV_STATE_DEFAULT;
        if(JENIS("slider") || JENIS("bar")) lv_obj_set_style_bg_color(o, c, ind);
        if(JENIS("slider") || JENIS("arc")) lv_obj_set_style_bg_color(o, c, knob);
        if(JENIS("arc") || JENIS("spin")) lv_obj_set_style_arc_color(o, c, ind);
        if(JENIS("sw") || JENIS("cb")) lv_obj_set_style_bg_color(o, c, cek);
        if(JENIS("cb")) lv_obj_set_style_border_color(o, c, ind);
        if(JENIS("roller")) {
            lv_obj_set_style_bg_color(o, c, LV_PART_SELECTED | LV_STATE_DEFAULT);
            lv_obj_set_style_text_color(o, teks_di(v), LV_PART_SELECTED | LV_STATE_DEFAULT);
        }
    }
    if((JENIS("slider") || JENIS("bar") || JENIS("sw")) && !kosong(s, "rad"))
        lv_obj_set_style_radius(o, angka(s, "rad") >= 999 ? LV_RADIUS_CIRCLE : angka(s, "rad"), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    if((JENIS("slider") || JENIS("bar")) && (v = teks(s, "ic2"))[0]) {
        lv_obj_set_style_bg_grad_color(o, warna(v), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_HOR, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    }
    if((JENIS("slider") || JENIS("arc") || JENIS("sw")) && (v = teks(s, "kn"))[0])
        lv_obj_set_style_bg_color(o, warna(v), LV_PART_KNOB | LV_STATE_DEFAULT);
    if(JENIS("arc") || JENIS("spin")) {
        ANGKA("aw", arc_width);
        if(!kosong(s, "aw")) lv_obj_set_style_arc_width(o, angka(s, "aw"), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        WARNA("tr", arc_color);
        ANGKA("tro", arc_opa);
    }
    if(JENIS("chart")) {
        WARNA("tr", line_color);
        ANGKA("tro", line_opa);
    }
    if(JENIS("kb")) {
        if((v = teks(s, "tr"))[0]) lv_obj_set_style_bg_color(o, warna(v), LV_PART_ITEMS | LV_STATE_DEFAULT);
        if(!kosong(s, "tro")) lv_obj_set_style_bg_opa(o, angka(s, "tro"), LV_PART_ITEMS | LV_STATE_DEFAULT);
    }
    if(ui_widget_ada(o, NULL)) {
        if((v = teks(s, "ic"))[0]) lv_obj_set_style_bg_color(o, warna(v), LV_PART_INDICATOR);
        WARNA("tr", line_color);
        ANGKA("tro", line_opa);
        ANGKA("aw", arc_width);
        ui_widget_segarkan(o);
    }
}

/* ---------- animasi dan gimmick ---------- */
static void tambah_efek(lv_obj_t * o, ui_efek_t e)
{
    ui_efek_t * a = realloc(efek.e, (efek.n + 1) * sizeof(*a));
    if(a) efek.e = a;
    lv_obj_t ** b = realloc(efek.o, (efek.n + 1) * sizeof(*b));
    if(b) efek.o = b;
    if(!a || !b) { galat = "memori habis"; return; }
    efek.e[efek.n] = e;
    efek.o[efek.n++] = o;
}

/* Urutan nama harus sama dengan enum di ui_efek.h. */
static void baca_efek(lv_obj_t * o, const char * t, const cJSON * s)
{
    static const char * const MASUK[] = {"pudar", "naik", "turun", "kiri", "kanan", "pantul"};
    static const char * const GERAK[] = {"denyut", "kedip", "napas", "apung", "goyang"};
    static const char * const TEKAN[] = {"riak", "getar"};
    ui_efek_t e = {0};
    e.masuk = PILIH(teks(s, "an"), MASUK);
    e.gerak = PILIH(teks(s, "gl"), GERAK);
    e.tekan = PILIH(teks(s, "tk"), TEKAN);
    e.isi = ((JENIS("slider") || JENIS("bar") || JENIS("arc") || JENIS("jarum")) && !kosong(s, "ni")) || (JENIS("label") && !kosong(s, "kt"));
    e.tunda = angka(s, "and");
    e.tempo = kosong(s, "gt") ? 1600 : angka(s, "gt");
    if(e.masuk || e.gerak || e.tekan || e.isi) tambah_efek(o, e);
}

static void baca_hias(lv_obj_t * o, const cJSON * s)
{
    static const char * const HIAS[] = {"salju", "bintang", "gelembung"};
    ui_efek_t e = {0};
    e.hias = PILIH(teks(s, "gim"), HIAS);
    if(!e.hias) return;
    e.jumlah = kosong(s, "gimn") ? 16 : angka(s, "gimn");
    const char * v = teks(s, "gimw");
    e.warna = v[0] ? strtoul(v + 1, NULL, 16) : 0xffffff;
    tambah_efek(o, e);
}

static void lepas_efek(efek_t * e) { free(e->e); free(e->o); memset(e, 0, sizeof(*e)); }

static void widget(const cJSON * w, lv_obj_t * induk, int dalam)
{
    if(galat) return;
    if(dalam > MAKS_DALAM) { galat = "panel bersarang terlalu dalam"; return; }
    const char * t = teks(w, "type");
    const cJSON * p = ambil(w, "p"), * s = ambil(w, "s");
    lv_obj_t * o = buat(t, induk, w, p, teks(s, "ic"));
    if(o) gaya(o, t, s);
    lv_obj_enable_style_refresh(true);
    if(!o) { galat = "jenis widget tidak dikenal"; return; }
    lv_obj_refresh_style(o, LV_PART_ANY, LV_STYLE_PROP_ANY);
    if(benar(p, "hidden")) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    pasang_event(o, ambil(w, "e"));
    baca_efek(o, t, s);

    ta_t * c = realloc(wid, (n_wid + 1) * sizeof(*wid));
    if(!c) { galat = "memori habis"; return; }
    wid = c; wid[n_wid].nama = teks(w, "name"); wid[n_wid].id = teks(w, "id"); wid[n_wid++].o = o;

    /* Keyboard bisa mendahului textarea-nya, jadi dihubungkan setelah layar selesai. */
    if(JENIS("ta")) {
        ta_t * b = realloc(ta, (n_ta + 1) * sizeof(*ta));
        if(!b) { galat = "memori habis"; return; }
        ta = b; ta[n_ta].id = teks(w, "id"); ta[n_ta++].o = o;
    }
    if(JENIS("kb") && !kosong(p, "ta")) {
        kb_t * b = realloc(kb, (n_kb + 1) * sizeof(*kb));
        if(!b) { galat = "memori habis"; return; }
        kb = b; kb[n_kb].kb = o; kb[n_kb++].ta = teks(p, "ta");
    }
    const cJSON * k;
    anak_ke = -1;
    cJSON_ArrayForEach(k, ambil(w, "kids")) widget(k, o, dalam + 1);
}

/* ---------- hubungan dan hardware ---------- */
typedef struct {
    ui_io_t * io; ui_hub_t * hub; lv_obj_t ** objek;
    int n_io, n_hub;
    cJSON * teks_io, * teks_hub; /* pemilik nama dan format yang dirujuk tabel */
} hubungan_t;

static void lepas_hubungan(hubungan_t * h)
{
    free(h->io); free(h->hub); free(h->objek);
    cJSON_Delete(h->teks_io); cJSON_Delete(h->teks_hub);
    memset(h, 0, sizeof(*h));
}

static bool ujung(const char * id, const hubungan_t * h, lv_obj_t ** o, int8_t * nomor)
{
    *o = NULL; *nomor = -1;
    if(!id[0]) return false;
    for(int i = 0; i < n_wid; i++) if(strcmp(wid[i].id, id) == 0) { *o = wid[i].o; return true; }
    const cJSON * e;
    int i = 0;
    cJSON_ArrayForEach(e, h->teks_io) {
        if(i >= h->n_io) break;
        if(strcmp(teks(e, "id"), id) == 0) { *nomor = i; return true; }
        i++;
    }
    i = 0;
    cJSON_ArrayForEach(e, daftar_layar) { if(strcmp(teks(e, "id"), id) == 0) { *o = baru[i]; return true; } i++; }
    return false;
}

static void baca_hubungan(cJSON * akar, hubungan_t * h)
{
    /* Urutan harus sama dengan enum di ui_hubungan.h. */
    static const char * const JENIS_IO[] = {"out", "pwm", "servo", "bl", "in", "adc", "ser"};
    static const char * const SAAT[] = {"ubah", "klik", "tekan", "lepas"};
    static const char * const AKSI[] = {"nilai", "ikut", "teks", "tampil", "isi_nilai", "tambah", "nyalakan", "matikan", "tukar",
                                        "isi_teks", "tampilkan", "sembunyikan", "tukar_tampil", "layar"};
    memset(h, 0, sizeof(*h));
    /* Disalin karena dipakai terus, sedangkan JSON-nya dibuang setelah selesai. */
    h->teks_io = cJSON_Duplicate(ambil(akar, "io"), true);
    h->teks_hub = cJSON_Duplicate(ambil(akar, "hub"), true);
    int a = cJSON_GetArraySize(h->teks_io), b = cJSON_GetArraySize(h->teks_hub);
    if(a > UI_MAKS_IO) { galat = "hardware terlalu banyak"; return; }
    h->io = calloc(a + 1, sizeof(*h->io));
    h->hub = calloc(b + 1, sizeof(*h->hub));
    h->objek = calloc(2 * b + 1, sizeof(*h->objek));
    if(!h->io || !h->hub || !h->objek) { galat = "memori habis"; return; }
    const cJSON * e;
    cJSON_ArrayForEach(e, h->teks_io) {
        int j = CARI(teks(e, "t"), JENIS_IO);
        if(j < 0) { galat = "jenis hardware tidak dikenal"; return; }
        ui_io_t * p = &h->io[h->n_io++];
        p->nama = teks(e, "name"); p->jenis = j; p->pin = angka(e, "pin"); p->balik = benar(e, "balik");
        p->tarik = angka(e, "tarik"); p->min = pecahan(e, "min"); p->max = pecahan(e, "max"); p->awal = pecahan(e, "awal"); p->frek = angka(e, "frek");
    }
    cJSON_ArrayForEach(e, h->teks_hub) {
        ui_hub_t * p = &h->hub[h->n_hub];
        lv_obj_t ** o = &h->objek[2 * h->n_hub];
        int s = CARI(teks(e, "ev"), SAAT), k = CARI(teks(e, "aksi"), AKSI);
        if(s < 0 || k < 0 || !ujung(teks(e, "dari"), h, &o[0], &p->dari_io) || !ujung(teks(e, "ke"), h, &o[1], &p->ke_io)) continue;
        p->dari = o[0] ? &o[0] : NULL; p->ke = o[1] ? &o[1] : NULL;
        p->saat = s; p->aksi = k; p->op = teks(e, "op")[0];
        p->ambang = pecahan(e, "amb"); p->nilai = pecahan(e, "val"); p->fmt = teks(e, "fmt");
        p->des = angka(e, "des"); p->skala = benar(e, "sk");
        h->n_hub++;
    }
}

/* ---------- logika ---------- */
/* Siapkan daftar nama dan berkasnya. Yang lebih belakang menang bila namanya sama,
 * jadi urutannya layar, widget, lalu hardware. */
static void baca_logika(cJSON * akar, const hubungan_t * h)
{
    const cJSON * e;
    int i = 0;
    cJSON_ArrayForEach(e, daftar_layar) logika_nama(teks(e, "name"), baru[i++], -1);
    for(i = n_wid - 1; i >= 0; i--) logika_nama(wid[i].nama, wid[i].o, -1);
    for(i = 0; i < h->n_io; i++) logika_nama(h->io[i].nama, NULL, i);
    cJSON_ArrayForEach(e, ambil(akar, "logika")) logika_berkas(teks(e, "nama"), teks(e, "isi"));
}

/* ---------- API ---------- */
int mesin_jumlah_layar(void) { return jumlah; }
lv_obj_t * mesin_layar(int i) { return i >= 0 && i < jumlah ? layar[i] : NULL; }

const char * mesin_muat(const char * json, const uint8_t * paket, uint32_t panjang)
{
    if(!piksel[0])
        for(int i = 0; i < SISI * SISI; i++)
            piksel[i] = ((i % SISI / 8 + i / SISI / 8) & 1) ? 0xFF1E3A5F : 0xFF2196F3;

    cJSON * akar = baca_json(json);
    if(!akar) { blok_buang(); return "JSON tidak terbaca"; }
    galat = NULL;
    daftar_layar = ambil(akar, "screens");
    int n = cJSON_GetArraySize(daftar_layar), i = 0;
    if(!cJSON_IsArray(daftar_layar) || n < 1 || n > MAKS_LAYAR) { blok_buang(); return "jumlah layar harus 1..32"; }

    galat = baca_paket(paket, panjang);
    if(galat) { free(gbr_baru); gbr_baru = NULL; blok_buang(); return galat; }

    memset(baru, 0, sizeof(baru));
    int32_t lebar = angka(akar, "w"), tinggi = angka(akar, "h");
    const cJSON * s, * w;
    cJSON_ArrayForEach(s, daftar_layar) {
        lv_obj_t * l = baru[i++] = lv_obj_create(NULL);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
        if(!kosong(s, "bg") || !kosong(s, "bg2")) {
            lv_obj_set_style_bg_color(l, warna(kosong(s, "bg") ? "#ffffff" : teks(s, "bg")), UTAMA);
            lv_obj_set_style_bg_opa(l, 255, UTAMA);
        }
        const lv_img_dsc_t * g = NULL;
        if(!kosong(s, "gbr")) g = cari_gambar(teks(s, "gbr"), lebar, tinggi, strcmp(teks(s, "gbrm"), "regang") != 0);
        if(!kosong(s, "bg2")) {
            bool hor = strcmp(teks(s, "arah"), "hor") == 0;
            const lv_img_dsc_t * u = g ? NULL : cari_gradasi(kosong(s, "bg") ? "#ffffff" : teks(s, "bg"), teks(s, "bg2"), hor, hor ? lebar : tinggi);
            if(u) {
                g = u;
#if LVGL_VERSION_MAJOR >= 9
                lv_obj_set_style_bg_image_tiled(l, true, UTAMA);
#else
                lv_obj_set_style_bg_img_tiled(l, true, UTAMA);
#endif
            }
            else {
                lv_obj_set_style_bg_grad_color(l, warna(teks(s, "bg2")), UTAMA);
                lv_obj_set_style_bg_grad_dir(l, hor ? LV_GRAD_DIR_HOR : LV_GRAD_DIR_VER, UTAMA);
            }
        }
        if(g) lv_obj_set_style_bg_img_src(l, g, UTAMA);
        baca_hias(l, s);
        layar_ke = i - 1;
        int nomor = 0;
        cJSON_ArrayForEach(w, ambil(s, "kids")) { anak_ke = nomor++; widget(w, l, 0); }
    }
    for(int k = 0; k < n_kb; k++)
        for(int j = 0; j < n_ta; j++)
            if(strcmp(kb[k].ta, ta[j].id) == 0) { lv_keyboard_set_textarea(kb[k].kb, ta[j].o); break; }
    free(ta); ta = NULL; n_ta = 0;
    free(kb); kb = NULL; n_kb = 0;
    static hubungan_t hub;
    static efek_t efek_lama;
    hubungan_t hub_baru = {0};
    if(!galat) baca_hubungan(akar, &hub_baru);
    if(!galat) logika_lepas();
    if(!galat && cJSON_GetArraySize(ambil(akar, "logika")) > 0) baca_logika(akar, &hub_baru);
    free(wid); wid = NULL; n_wid = 0;
    daftar_layar = NULL;
    blok_buang();

    if(galat) {
        for(i = 0; i < n; i++) if(baru[i]) lv_obj_del(baru[i]);
        free(gbr_baru); gbr_baru = NULL;
        lepas_hubungan(&hub_baru);
        lepas_efek(&efek);
        return galat;
    }
    ui_hub_lepas();
    ui_efek_lepas();
    lv_obj_t * lama[MAKS_LAYAR];
    int n_lama = jumlah;
    memcpy(lama, layar, sizeof(lama));
    memcpy(layar, baru, sizeof(layar));
    jumlah = n;
    lv_scr_load(layar[0]);
    /* Bila animasi pindah layar terpotong, LVGL tetap menyimpan layar asalnya
     * dan akan menggambarnya; di bawah ini layar itu dihapus. */
    lv_disp_get_default()->prev_scr = NULL;
    for(i = 0; i < n_lama; i++) lv_obj_del(lama[i]);
#if LVGL_VERSION_MAJOR >= 9
    lv_image_cache_drop(NULL);
#else
    lv_img_cache_invalidate_src(NULL);
#endif
    free(gbr);
    gbr = gbr_baru; gbr_baru = NULL;
    lepas_hubungan(&hub);
    hub = hub_baru;
    ui_hub_mulai(hub.io, hub.n_io, hub.hub, hub.n_hub);
    lepas_efek(&efek_lama);
    efek_lama = efek;
    memset(&efek, 0, sizeof(efek));
    for(i = 0; i < efek_lama.n; i++) efek_lama.e[i].o = &efek_lama.o[i];
    ui_efek_mulai(efek_lama.e, efek_lama.n);
    logika_mulai();
    return NULL;
}
