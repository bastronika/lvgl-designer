/* Lihat ui_widget.h. */
#include "ui_widget.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if LVGL_VERSION_MAJOR >= 9
#define PETA(p) ((const char * const *)(p))
#else
#define PETA(p) (p)
#endif
#define MAKS_BARIS 40
#define MAKS_KOLOM 12
#define MAKS_SEL 240
#define MAKS_BAGI 20
#if LVGL_VERSION_MAJOR >= 9
#define W32(c) lv_color_to_u32(c)
#define CTRL(n) LV_BUTTONMATRIX_CTRL_##n
#define TANPA LV_BUTTONMATRIX_BUTTON_NONE
#define KIRIM(o, k) lv_obj_send_event(o, k, NULL)
#else
#define W32(c) lv_color_to32(c)
#define CTRL(n) LV_BTNMATRIX_CTRL_##n
#define TANPA LV_BTNMATRIX_BTN_NONE
#define KIRIM(o, k) lv_event_send(o, k, NULL)
#endif
#define IND LV_PART_INDICATOR
#define TOMBOL LV_PART_ITEMS
#define DICENTANG ((lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_CHECKED)
#define DITEKAN ((lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_PRESSED)

typedef struct simpul {
    struct simpul * lanjut;
    lv_obj_t * o;
    ui_widget_t i;
    char * teks, * satuan, * lebar;
    double nilai;
    /* jarum: a = tulisan nilai; angka: a, b = tombol, c = tulisan; kalender: a, b = tombol, c = judul, d = hari; QR: a = kodenya */
    lv_obj_t * a, * b, * c, * d;
    lv_obj_t ** sel;    /* tabel: tulisan tiap sel; jarum: angka skala */
    int baris, kolom;   /* tabel; grup: kolom = banyak pilihan */
    const char ** peta; /* kalender dan grup */
    int tahun, bulan;   /* kalender: yang sedang terlihat */
    int qr_sisi, total; /* total = detik satu putaran diagram fase */
    uint32_t qr_warna[2];
    bool qr_baru, sibuk;
    struct denah * denah;
} simpul_t;
static simpul_t * daftar;

static simpul_t * cari(const lv_obj_t * o)
{
    simpul_t * s = daftar;
    while(s && s->o != o) s = s->lanjut;
    return s;
}

static char * salin(const char * t)
{
    size_t n = strlen(t ? t : "") + 1;
    char * b = malloc(n);
    if(b) memcpy(b, t ? t : "", n);
    return b;
}

/* ---------- angka ---------- */
static double pangkat(int des) { return des <= 0 ? 1 : des == 1 ? 10 : des == 2 ? 100 : 1000; }
static double bulatkan(double v, int des)
{
    if(!(v > -1e6)) v = v == v ? -1e6 : 0;
    if(v > 1e6) v = 1e6;
    double p = pangkat(des), n = floor(v * p + 0.5) / p;
    return n == 0 ? 0 : n;
}

/* Tanpa %f: sebagian printf di mikrokontroler tidak mendukungnya. */
static void tulis_angka(char * b, size_t n, double v, int des, const char * satuan)
{
    double p = pangkat(des);
    long m = (long)floor(fabs(bulatkan(v, des)) * p + 0.5);
    const char * tanda = bulatkan(v, des) < 0 ? "-" : "", * sela = satuan && satuan[0] && satuan[0] != '%' ? " " : "";
    if(!satuan) satuan = "";
    if(des <= 0) snprintf(b, n, "%s%ld%s%s", tanda, m, sela, satuan);
    else snprintf(b, n, "%s%ld.%0*ld%s%s", tanda, m / (long)p, des > 3 ? 3 : des, m % (long)p, sela, satuan);
}

/* ---------- objek dasar ---------- */
static lv_obj_t * polos(lv_obj_t * induk)
{
    lv_obj_t * o = lv_obj_create(induk);
    lv_obj_remove_style_all(o);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t * tulisan(lv_obj_t * induk)
{
    lv_obj_t * o = lv_label_create(induk);
    lv_obj_remove_style_all(o);
    lv_label_set_text(o, "");
    return o;
}

static lv_obj_t * tombol(lv_obj_t * induk, const char * t)
{
    lv_obj_t * o = polos(induk), * l = tulisan(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(0x808080), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(o, 90, LV_STATE_PRESSED);
    lv_label_set_text(l, t);
    lv_obj_center(l);
    return o;
}

static int32_t lebar(const lv_obj_t * o) { return lv_obj_get_style_width(o, 0); }
static int32_t tinggi(const lv_obj_t * o) { return lv_obj_get_style_height(o, 0); }
static int32_t tepi(const lv_obj_t * o) { return lv_obj_get_style_border_width(o, 0); }
static int32_t tinggi_huruf(const lv_obj_t * o) { return lv_font_get_line_height(lv_obj_get_style_text_font(o, 0)); }
static lv_color_t warna_isi(const lv_obj_t * o) { return lv_obj_get_style_bg_color(o, IND); }

/* Warna tulisan yang terbaca di atas warna c. */
static lv_color_t teks_di(lv_color_t c)
{
    uint32_t n = W32(c) & 0xffffff;
    return lv_color_hex((n >> 16) * 299 + (n >> 8 & 255) * 587 + (n & 255) * 114 > 150000 ? 0x000000 : 0xffffff);
}

/* Panjang tulisan ditentukan lebih dulu, jadi tidak perlu menunggu tata letak. */
static void taruh(lv_obj_t * l, int32_t x, int32_t y, int32_t w, lv_text_align_t rata)
{
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w < 1 ? 1 : w, tinggi_huruf(l));
    lv_obj_set_style_text_align(l, rata, 0);
}

/* ---------- menggambar ---------- */
#if LVGL_VERSION_MAJOR >= 9
typedef lv_layer_t kanvas_t;
#define KANVAS(e) lv_event_get_layer(e)
#else
typedef lv_draw_ctx_t kanvas_t;
#define KANVAS(e) lv_event_get_draw_ctx(e)
#endif

static void garis(kanvas_t * k, double x0, double y0, double x1, double y1, int t, lv_color_t c, lv_opa_t opa, bool bulat)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = c; d.width = t; d.opa = opa; d.round_start = d.round_end = bulat;
#if LVGL_VERSION_MAJOR >= 9
    d.p1.x = (int32_t)floor(x0 + 0.5); d.p1.y = (int32_t)floor(y0 + 0.5);
    d.p2.x = (int32_t)floor(x1 + 0.5); d.p2.y = (int32_t)floor(y1 + 0.5);
    lv_draw_line(k, &d);
#else
    lv_point_t a = {(lv_coord_t)floor(x0 + 0.5), (lv_coord_t)floor(y0 + 0.5)}, b = {(lv_coord_t)floor(x1 + 0.5), (lv_coord_t)floor(y1 + 0.5)};
    lv_draw_line(k, &d, &a, &b);
#endif
}

static void busur(kanvas_t * k, int x, int y, int r, int t, int a0, int a1, lv_color_t c, lv_opa_t opa)
{
    if(a1 <= a0 || r < 1) return;
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.color = c; d.width = t; d.opa = opa;
#if LVGL_VERSION_MAJOR >= 9
    d.center.x = x; d.center.y = y; d.radius = r; d.start_angle = a0 % 360; d.end_angle = a1 % 360;
    lv_draw_arc(k, &d);
#else
    lv_point_t p = {x, y};
    lv_draw_arc(k, &d, &p, r, a0 % 360, a1 % 360);
#endif
}

static void kotak(kanvas_t * k, int x0, int y0, int x1, int y1, int rad, lv_color_t c, lv_opa_t opa)
{
    if(x1 < x0 || y1 < y0) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c; d.bg_opa = opa; d.radius = rad;
    lv_area_t a = {x0, y0, x1, y1};
    lv_draw_rect(k, &d, &a);
}

typedef struct { double cx, cy, r, tebal, dalam, besar; } jarum_t;
static jarum_t ukur_jarum(const lv_obj_t * o)
{
    jarum_t j;
    int32_t w = lebar(o), h = tinggi(o), t = lv_obj_get_style_arc_width(o, 0), s = w < h ? w : h;
    j.cx = w / 2.0; j.cy = h / 2.0;
    j.r = s / 2.0 - 2 - tepi(o);
    if(j.r < 4) j.r = 4;
    j.tebal = t > 0 ? t : s / 24 > 3 ? s / 24 : 3;
    if(j.tebal > j.r) j.tebal = j.r;
    j.besar = j.r / 9;
    j.dalam = j.r - j.tebal - 3 - j.besar;
    if(j.dalam < 1) j.dalam = 1;
    return j;
}
static double bagian(const simpul_t * s, double v)
{
    double f = (v - s->i.min) / (s->i.max - s->i.min);
    return f < 0 ? 0 : f > 1 ? 1 : f;
}
#define RAD(a) ((a) * 3.14159265358979 / 180)

static void gambar_jarum(simpul_t * s, kanvas_t * k, int x, int y)
{
    const jarum_t j = ukur_jarum(s->o);
    lv_opa_t p = lv_obj_get_style_opa_recursive(s->o, 0), pj = p * lv_obj_get_style_line_opa(s->o, 0) / 255;
    lv_color_t teks = lv_obj_get_style_text_color(s->o, 0), isi = warna_isi(s->o), merah = lv_color_hex(0xe53935);
    double cx = x + j.cx, cy = y + j.cy;
    int aw = s->i.ada_awas ? 135 + (int)floor(270 * bagian(s, s->i.awas) + 0.5) : 405;
    busur(k, (int)cx, (int)cy, (int)j.r, (int)j.tebal, 135, aw, lv_obj_get_style_line_color(s->o, 0), pj);
    busur(k, (int)cx, (int)cy, (int)j.r, (int)j.tebal, aw, 405, merah, p);
    int n = s->i.bagi * 5;
    for(int i = 0; i <= n; i++) {
        bool besar = i % 5 == 0;
        double a = RAD(135 + 270.0 * i / n), r1 = j.r - j.tebal - 3, r0 = r1 - (besar ? j.besar : j.besar / 2);
        if(!besar && j.r < 45) continue;
        garis(k, cx + r0 * cos(a), cy + r0 * sin(a), cx + r1 * cos(a), cy + r1 * sin(a), besar ? 2 : 1, teks, besar ? p : p / 2, false);
    }
    double a = RAD(135 + 270 * bagian(s, s->nilai)), t = j.r / 25 < 3 ? 3 : j.r / 25;
    garis(k, cx - j.r * 0.12 * cos(a), cy - j.r * 0.12 * sin(a), cx + j.dalam * cos(a), cy + j.dalam * sin(a), (int)t, isi, p, true);
    int h = (int)(j.r / 11) < 4 ? 4 : (int)(j.r / 11);
    kotak(k, (int)cx - h, (int)cy - h, (int)cx + h, (int)cy + h, LV_RADIUS_CIRCLE, isi, p);
}

static void gambar_garis(simpul_t * s, kanvas_t * k, int x, int y)
{
    int t = s->i.tebal;
    double w = lebar(s->o), h = tinggi(s->o), g = t / 2.0 + (s->i.panah ? t + 3 : 0);
    double x0 = t / 2.0, y0 = h / 2, x1 = w - 1 - t / 2.0, y1 = h / 2;
    switch(s->i.bentuk) {
        case UI_GARIS_TEGAK: x0 = x1 = w / 2; y0 = t / 2.0; y1 = h - 1 - t / 2.0; break;
        case UI_GARIS_TURUN: x0 = y0 = g; x1 = w - 1 - g; y1 = h - 1 - g; break;
        case UI_GARIS_NAIK: x0 = g; y0 = h - 1 - g; x1 = w - 1 - g; y1 = g; break;
        default: break;
    }
    lv_opa_t p = lv_obj_get_style_opa_recursive(s->o, 0);
    lv_color_t c = warna_isi(s->o);
    double dx = x1 - x0, dy = y1 - y0, l = sqrt(dx * dx + dy * dy);
    if(l < 1) return;
    dx /= l; dy /= l;
    x0 += x; y0 += y;
    double isi = s->i.putus ? t * 2 + 4 : l, sela = t * 2 + 3;
    if(l / (isi + sela) > 200) isi = l;
    for(double a = 0; a < l; a += isi + sela) {
        double b = a + isi > l ? l : a + isi;
        garis(k, x0 + dx * a, y0 + dy * a, x0 + dx * b, y0 + dy * b, t, c, p, !s->i.putus);
    }
    if(s->i.panah) {
        double u = t * 3 + 6;
        if(u > l) u = l;
        for(int i = -1; i <= 1; i += 2) { /* dua sayap, 30 derajat dari garisnya */
            double ex = x0 + dx * l, ey = y0 + dy * l, ax = -dx * 0.866 - i * dy * 0.5, ay = -dy * 0.866 + i * dx * 0.5;
            garis(k, ex, ey, ex + ax * u, ey + ay * u, t, c, p, true);
        }
    }
}

static void gambar_tabel(simpul_t * s, kanvas_t * k, int x, int y)
{
    int b = tepi(s->o), w = lebar(s->o) - 2 * b, h = tinggi(s->o) - 2 * b, r = lv_obj_get_style_radius(s->o, 0) - b;
    lv_opa_t p = lv_obj_get_style_opa_recursive(s->o, 0);
    x += b; y += b;
    if(s->i.kepala) {
        int t = h / s->baris;
        if(r > t / 2) r = t / 2;
        if(r < 0) r = 0;
        kotak(k, x, y, x + w - 1, y + t - 1, r, warna_isi(s->o), p);
        if(r && s->baris > 1) kotak(k, x, y + t - r, x + w - 1, y + t - 1, 0, warna_isi(s->o), p);
    }
    for(int i = s->i.kepala ? 2 : 1; i < s->baris; i++)
        kotak(k, x, y + h * i / s->baris, x + w - 1, y + h * i / s->baris, 0, lv_obj_get_style_line_color(s->o, 0), p * lv_obj_get_style_line_opa(s->o, 0) / 255);
}

/* ---------- lalu lintas ---------- */
static const char * const STATUS[] = {"padam", "merah", "kuning", "hijau", "kuning kedip", "merah kedip", "hijau kedip"};
#define STATUS_N 7
static const uint32_t LAMPU[] = {0xff3b30, 0xffcc00, 0x34c759}, LAMPU_PADAM[] = {0x4a1a17, 0x4a3d0d, 0x123f20};

/* Semua lampu kedip menyala bersamaan karena memakai jam yang sama. */
static int fase_kedip(void) { return lv_tick_get() / 500 % 2; }

/* Nomor lampu yang menyala: 0 merah, 1 kuning, 2 hijau, -1 tidak ada. */
static int menyala(int status)
{
    static const int8_t L[] = {-1, 0, 1, 2, 1, 0, 2};
    if(status < 0 || status >= STATUS_N || (status > 3 && fase_kedip())) return -1;
    return L[status];
}

/* "hijau", "hijau kedip", "hijau_kedip", atau angkanya; -1 bila bukan status. */
static int baca_status(const char * t)
{
    if(!t) return -1;
    if(t[0] >= '0' && t[0] < '0' + STATUS_N && !t[1]) return t[0] - '0';
    for(int i = 0; i < STATUS_N; i++) {
        const char * a = STATUS[i], * b = t;
        while(*a && (*a == *b || (*a == ' ' && *b == '_'))) { a++; b++; }
        if(!*a && !*b) return i;
    }
    return -1;
}

static bool berlampu(const simpul_t * s) { return s->i.jenis == UI_SINYAL || s->i.jenis == UI_PEJALAN || s->i.jenis == UI_SIMPANG || s->i.jenis == UI_DENAH; }

static bool denah_kedip(const struct denah * d);
static void segarkan_arus(simpul_t * s);
static lv_timer_t * jam_kedip;
static void kedip(lv_timer_t * t)
{
    static int lama = -1;
    (void)t;
    for(simpul_t * s = daftar; s; s = s->lanjut) if(s->i.jenis == UI_DENAH && s->i.arus) segarkan_arus(s);
    int f = fase_kedip();
    if(f == lama) return;
    lama = f;
    for(simpul_t * s = daftar; s; s = s->lanjut)
        if(berlampu(s) && (s->i.jenis == UI_SIMPANG ? strpbrk(s->teks, "456") != NULL : s->i.jenis == UI_DENAH ? denah_kedip(s->denah) : s->nilai > 3)) lv_obj_invalidate(s->o);
}

static void bulatan(kanvas_t * k, double x, double y, double r, lv_color_t c, lv_opa_t opa)
{
    int a = (int)floor(x + 0.5), b = (int)floor(y + 0.5), n = (int)floor(r + 0.5);
    kotak(k, a - n, b - n, a + n, b + n, LV_RADIUS_CIRCLE, c, opa);
}

/* Panah dari pusat (x, y) ke arah (dx, dy), panjang setengahnya r. */
static void panah(kanvas_t * k, double x, double y, double dx, double dy, double r, int t, lv_color_t c, lv_opa_t opa)
{
    double ex = x + dx * r, ey = y + dy * r;
    garis(k, x - dx * r, y - dy * r, ex, ey, t, c, opa, true);
    for(int i = -1; i <= 1; i += 2)
        garis(k, ex, ey, ex + (-dx - i * dy) * r * 0.6, ey + (-dy + i * dx) * r * 0.6, t, c, opa, true);
}

/* Orang berdiri atau berjalan di dalam lingkaran berjari-jari r. */
static void orang(kanvas_t * k, double x, double y, double r, bool jalan, lv_color_t c, lv_opa_t opa)
{
    static const int8_t DIAM[][4] = {{0, -30, 0, 15}, {0, -28, -22, 8}, {0, -28, 22, 8}, {-6, 15, -9, 68}, {6, 15, 9, 68}},
                        JALAN[][4] = {{0, -30, 0, 15}, {0, -28, -32, 2}, {0, -28, 32, -4}, {0, 15, -28, 66}, {0, 15, 26, 66}};
    int t = r / 6 < 2 ? 2 : (int)(r / 6);
    bulatan(k, x, y - r * 0.58, r * 0.16 < 1 ? 1 : r * 0.16, c, opa);
    for(int i = 0; i < 5; i++) {
        const int8_t * g = jalan ? JALAN[i] : DIAM[i];
        garis(k, x + r * g[0] / 100, y + r * g[1] / 100, x + r * g[2] / 100, y + r * g[3] / 100, i ? t : t + 1, c, opa, true);
    }
}

static void gambar_sinyal(simpul_t * s, kanvas_t * k, int x, int y)
{
    bool pejalan = s->i.jenis == UI_PEJALAN;
    int b = tepi(s->o), n = pejalan ? 2 : 3, nyala = menyala((int)s->nilai);
    double w = lebar(s->o) - 2 * b, h = tinggi(s->o) - 2 * b, sw = s->i.datar ? w / n : w, sh = s->i.datar ? h : h / n, r = (sw < sh ? sw : sh) * 0.42;
    lv_opa_t p = lv_obj_get_style_opa_recursive(s->o, 0);
    if(r < 1) return;
    for(int i = 0; i < n; i++) {
        int l = pejalan ? i * 2 : i;
        double cx = x + b + (s->i.datar ? sw * (i + 0.5) : w / 2), cy = y + b + (s->i.datar ? h / 2 : sh * (i + 0.5));
        lv_color_t c = lv_color_hex(l == nyala ? LAMPU[l] : LAMPU_PADAM[l]);
        if(!pejalan && s->i.bentuk == UI_SINYAL_BULAT) { bulatan(k, cx, cy, r, c, p); continue; }
        bulatan(k, cx, cy, r, lv_color_hex(0x0b0e10), p);
        if(pejalan) orang(k, cx, cy, r, i == 1, c, p);
        else panah(k, cx, cy, s->i.bentuk == UI_SINYAL_KIRI ? -1 : s->i.bentuk == UI_SINYAL_KANAN ? 1 : 0, s->i.bentuk == UI_SINYAL_LURUS ? -1 : 0, r * 0.6, r / 5 < 2 ? 2 : (int)(r / 5), c, p);
    }
}

static void gambar_mundur(simpul_t * s, kanvas_t * k, int x, int y)
{
    /* bit 0 sampai 6: atas, kanan atas, kanan bawah, bawah, kiri bawah, kiri atas, tengah */
    static const uint8_t RUAS[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    int b = tepi(s->o), n = s->i.bagi;
    double w = lebar(s->o) - 2 * b, h = tinggi(s->o) - 2 * b, sel = w / n, dh = h * 0.84 < sel * 1.44 ? h * 0.84 : sel * 1.44, dw = dh / 1.8;
    int t = dh / 9 < 2 ? 2 : (int)(dh / 9);
    lv_opa_t p = lv_obj_get_style_opa_recursive(s->o, 0), pp = p * lv_obj_get_style_line_opa(s->o, 0) / 255;
    lv_color_t c = warna_isi(s->o), padam = lv_obj_get_style_line_color(s->o, 0);
    long v = (long)s->nilai, batas = 1;
    for(int i = 0; i < n; i++) batas *= 10;
    for(int i = n - 1; i >= 0; i--) {
        int m = v >= batas ? 0x40 : v < 0 || (v == 0 && i < n - 1) ? 0 : RUAS[v % 10]; /* terlalu besar: garis-garis */
        if(v < batas && v >= 0) v /= 10;
        int x0 = (int)(x + b + sel * i + (sel - dw) / 2), y0 = (int)(y + b + (h - dh) / 2), x1 = x0 + (int)dw - 1, y1 = y0 + (int)dh - 1, yt = (y0 + y1) / 2, q = t / 2;
        const int R[7][4] = {
            {x0 + q + 1, y0, x1 - q - 1, y0 + t - 1}, {x1 - t + 1, y0 + q + 1, x1, yt - 1}, {x1 - t + 1, yt + 1, x1, y1 - q - 1},
            {x0 + q + 1, y1 - t + 1, x1 - q - 1, y1}, {x0, yt + 1, x0 + t - 1, y1 - q - 1}, {x0, y0 + q + 1, x0 + t - 1, yt - 1},
            {x0 + q + 1, yt - q, x1 - q - 1, yt - q + t - 1}};
        for(int nyala = 0; nyala < 2; nyala++)
            for(int j = 0; j < 7; j++)
                if((m >> j & 1) == nyala) kotak(k, R[j][0], R[j][1], R[j][2], R[j][3], q, nyala ? c : padam, nyala ? p : pp);
    }
}

/* Lengan searah jarum jam dari atas. Kendaraan berjalan di lajur kiri. */
static void gambar_simpang(simpul_t * s, kanvas_t * k, int x, int y)
{
    static const int8_t A[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    int b = tepi(s->o), n = (int)strlen(s->teks);
    double w = lebar(s->o) - 2 * b, h = tinggi(s->o) - 2 * b, cx = x + b + w / 2, cy = y + b + h / 2, j = (w < h ? w : h) * 0.36, g = j / 2;
    lv_opa_t p = lv_obj_get_style_opa_recursive(s->o, 0), pj = p * lv_obj_get_style_line_opa(s->o, 0) / 255;
    lv_color_t jalan = lv_obj_get_style_line_color(s->o, 0), putih = lv_color_hex(0xffffff);
    int t = j / 24 < 1 ? 1 : (int)(j / 24);
    if(j < 8) return;
    int kx0 = (int)(cx - g), ky0 = (int)(cy - g), kx1 = (int)(cx + g), ky1 = (int)(cy + g);
    kotak(k, kx0, ky0, kx1, ky1, 0, jalan, pj);
    for(int i = 0; i < 4; i++) {
        if(i >= n || s->teks[i] == '-') continue;
        double ax = A[i][0], ay = A[i][1], ujung = (ax != 0 ? w : h) / 2 - 1; /* a menjauhi pusat; lajur masuk ada di sisi (-ay, ax) */
        if(i == 0) kotak(k, kx0, y + b, kx1, ky0 - 1, 0, jalan, pj);
        else if(i == 1) kotak(k, kx1 + 1, ky0, (int)(cx + ujung), ky1, 0, jalan, pj);
        else if(i == 2) kotak(k, kx0, ky1 + 1, kx1, (int)(cy + ujung), 0, jalan, pj);
        else kotak(k, x + b, ky0, kx0 - 1, ky1, 0, jalan, pj);
        for(double q = g * 1.25; q + g * 0.3 < ujung; q += g * 0.6)
            garis(k, cx + ax * q, cy + ay * q, cx + ax * (q + g * 0.3), cy + ay * (q + g * 0.3), t, putih, p * 2 / 3, false);
    }
    for(int i = 0; i < 4; i++) {
        if(i >= n || s->teks[i] == '-') continue;
        double ax = A[i][0], ay = A[i][1], sx = -ay, sy = ax, q = g * 1.12, m = g * 0.5;
        int nyala = menyala(s->teks[i] - '0'), lawan = (i + 2) % 4;
        garis(k, cx + ax * q + sx * g * 0.1, cy + ay * q + sy * g * 0.1, cx + ax * q + sx * g * 0.9, cy + ay * q + sy * g * 0.9, t * 2, putih, p, false);
        bulatan(k, cx + ax * g * 1.62 + sx * m, cy + ay * g * 1.62 + sy * m, g * 0.34, lv_color_hex(0x0b0e10), p);
        bulatan(k, cx + ax * g * 1.62 + sx * m, cy + ay * g * 1.62 + sy * m, g * 0.26, lv_color_hex(nyala < 0 ? 0x4b545b : LAMPU[nyala]), p);
        if(nyala == 2 && lawan < n && s->teks[lawan] != '-') panah(k, cx + sx * m, cy + sy * m, -ax, -ay, g * 0.7, t * 2 + 1, lv_color_hex(LAMPU[2]), p);
    }
}

/* Potongan berikutnya dari "H20,K3,M37"; false bila habis. */
static bool potong(const char ** q, int * lampu, int * detik)
{
    while(**q == ',' || **q == ' ') (*q)++;
    if(!**q || **q == '\n' || **q == '|') return false;
    char c = **q & ~0x20;
    *lampu = c == 'M' ? 0 : c == 'K' ? 1 : c == 'H' ? 2 : -1;
    (*q)++;
    *detik = 0;
    while(**q >= '0' && **q <= '9') { if(*detik < 10000) *detik = *detik * 10 + **q - '0'; (*q)++; }
    while(**q && **q != ',' && **q != '\n' && **q != '|') (*q)++;
    return true;
}

typedef struct { int nama, kiri, lebar, baris, atas; } fase_t;
static fase_t ukur_fase(const simpul_t * s)
{
    fase_t u;
    int b = tepi(s->o), w = lebar(s->o) - 2 * b, h = tinggi(s->o) - 2 * b, f = tinggi_huruf(s->o);
    u.nama = s->kolom * f * 6 / 10 + 8;
    if(u.nama > w * 4 / 10) u.nama = w * 4 / 10;
    u.kiri = u.nama + 8;
    u.lebar = w - u.kiri - 12;
    u.atas = 6;
    u.baris = (h - u.atas - f - 4) / (s->baris ? s->baris : 1);
    return u;
}

static void gambar_fase(simpul_t * s, kanvas_t * k, int x, int y)
{
    const fase_t u = ukur_fase(s);
    lv_opa_t p = lv_obj_get_style_opa_recursive(s->o, 0);
    int b = tepi(s->o), tebal = u.baris * 6 / 10, sela = (u.baris - tebal) / 2;
    const char * q = s->teks;
    if(u.lebar < 1 || tebal < 1 || s->total < 1) return;
    x += b + u.kiri; y += b + u.atas;
    for(int i = 0; i < s->baris; i++) {
        int l, d, t = 0;
        q += strcspn(q, "|\n");
        if(*q == '|') q++;
        while(potong(&q, &l, &d)) {
            int x0 = x + (int)((double)u.lebar * t / s->total), x1 = x + (int)((double)u.lebar * (t + d) / s->total) - 1;
            kotak(k, x0, y + u.baris * i + sela, x1, y + u.baris * i + sela + tebal - 1, 0, lv_color_hex(l < 0 ? 0x9aa3aa : LAMPU[l]), p);
            t += d;
        }
        q += strcspn(q, "\n");
        if(*q) q++;
    }
    if(s->nilai >= 0) {
        int cx = x + (int)(u.lebar * (s->nilai > s->total ? s->total : s->nilai) / s->total);
        kotak(k, cx - 1, y, cx + 1, y + u.baris * s->baris - 1, 0, warna_isi(s->o), p);
        bulatan(k, cx, y, 4, warna_isi(s->o), p);
    }
}

/* ---------- denah simpang rinci ---------- */
#define MAKS_LAJUR 5
enum { BELOK_KIRI = 1, LURUS = 2, BELOK_KANAN = 4 };
struct denah {
    uint8_t n[4], gerak[4][MAKS_LAJUR], lampu[4][MAKS_LAJUR]; /* lengan searah jarum jam dari atas, lajur dari kiri pengemudi */
    uint8_t terisi[4];  /* bit per lajur: ada kendaraan di detektor */
    bool jalan[4];      /* penyeberang boleh jalan */
};

/* "<^ ^ >|^|<|" : lengan dipisah |, lajur dipisah spasi. Tanda yang berulang juga memulai lajur baru: "<^^>" = "<^ ^>". */
static void isi_denah(struct denah * d, const char * t)
{
    for(int i = 0; i < 4; i++) {
        while(*t && *t != '|') {
            uint8_t g = 0;
            for(; *t && *t != '|' && *t != ' '; t++) {
                uint8_t b = *t == '<' ? BELOK_KIRI : *t == '^' ? LURUS : *t == '>' ? BELOK_KANAN : 0;
                if(g & b) break;
                g |= b;
            }
            if(g && d->n[i] < MAKS_LAJUR) d->gerak[i][d->n[i]++] = g;
            while(*t == ' ') t++;
        }
        if(*t) t++;
    }
}

/* "333,11,3,1": lengan dipisah koma; satu angka berlaku untuk semua lajurnya. */
static void lampu_denah(struct denah * d, const char * t)
{
    for(int i = 0; i < 4 && *t; i++) {
        int n = (int)strcspn(t, ",");
        for(int j = 0; j < d->n[i]; j++) {
            int k = n == 1 ? 0 : j;
            if(k < n && t[k] >= '0' && t[k] < '0' + STATUS_N) d->lampu[i][j] = t[k] - '0';
        }
        t += n;
        if(*t) t++;
    }
}

static bool denah_kedip(const struct denah * d)
{
    for(int i = 0; i < 4; i++) for(int j = 0; j < d->n[i]; j++) if(d->lampu[i][j] > 3) return true;
    return false;
}

typedef struct { double cx, cy, u, g[4]; int keluar; } denah_t;
static denah_t ukur_denah(const simpul_t * s)
{
    denah_t k;
    double w = lebar(s->o) - 2 * tepi(s->o), h = tinggi(s->o) - 2 * tepi(s->o);
    int maks = 1;
    for(int i = 0; i < 4; i++) if(s->denah->n[i] > maks) maks = s->denah->n[i];
    k.keluar = maks > 2 ? 2 : 1;
    k.cx = w / 2; k.cy = h / 2;
    k.u = (w < h ? w : h) / 2 / (maks + 5.6);
    for(int i = 0; i < 4; i++) { /* jarak pusat ke mulut lengan: tepi lajur masuk atau keluar di sampingnya */
        int n = s->denah->n[(i + 3) % 4];
        k.g[i] = k.u * (n > k.keluar ? n : k.keluar);
    }
    return k;
}

static void kotak_arah(kanvas_t * k, double cx, double cy, const int8_t * a, double p0, double p1, double q0, double q1, lv_color_t c, lv_opa_t opa)
{
    /* p sepanjang lengan menjauhi pusat, q ke sisi lajur masuk */
    double x0 = cx + a[0] * p0 - a[1] * q0, y0 = cy + a[1] * p0 + a[0] * q0, x1 = cx + a[0] * p1 - a[1] * q1, y1 = cy + a[1] * p1 + a[0] * q1, t;
    if(x1 < x0) { t = x0; x0 = x1; x1 = t; }
    if(y1 < y0) { t = y0; y0 = y1; y1 = t; }
    int ax = (int)floor(x0 + 0.5), ay = (int)floor(y0 + 0.5), bx = (int)floor(x1 + 0.5) - 1, by = (int)floor(y1 + 0.5) - 1;
    kotak(k, ax, ay, bx < ax ? ax : bx, by < ay ? ay : by, 0, c, opa);
}

/* Satu cabang panah lajur dari (x, y) ke arah (dx, dy). */
static void cabang(kanvas_t * k, double x, double y, double dx, double dy, double r, double kepala, int t, lv_color_t c, lv_opa_t opa)
{
    double ex = x + dx * r, ey = y + dy * r;
    garis(k, x, y, ex, ey, t, c, opa, true);
    for(int i = -1; i <= 1; i += 2) garis(k, ex, ey, ex + (-dx - i * dy) * kepala, ey + (-dy + i * dx) * kepala, t, c, opa, true);
}

/* Satu persegi di antara lengan i (arah p) dan lengan searah jarum jam berikutnya (arah r). */
static const int8_t ARAH[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
static void kotak_sudut(kanvas_t * k, double cx, double cy, int i, bool tukar, double p0, double p1, double r0, double r1, lv_color_t c, lv_opa_t opa)
{
    const int8_t * a = ARAH[tukar ? (i + 1) % 4 : i], * b = ARAH[tukar ? i : (i + 1) % 4];
    int x0 = (int)floor(cx + a[0] * p0 + b[0] * r0 + 0.5), x1 = (int)floor(cx + a[0] * p1 + b[0] * r1 + 0.5), y0 = (int)floor(cy + a[1] * p0 + b[1] * r0 + 0.5), y1 = (int)floor(cy + a[1] * p1 + b[1] * r1 + 0.5), t;
    if(x1 < x0) { t = x0; x0 = x1; x1 = t; }
    if(y1 < y0) { t = y0; y0 = y1; y1 = t; }
    kotak(k, x0, y0, x1 - 1, y1 - 1, 0, c, opa);
}

/* Baris setebal 1 piksel yang ujungnya dihaluskan. */
static void baris_halus(kanvas_t * k, double cx, double cy, int i, bool tukar, int p, double r0, double r1, lv_color_t c, lv_opa_t opa)
{
    double u = floor(r1), s = r1 - u;
    if(r1 <= r0) return;
    if(u > r0) kotak_sudut(k, cx, cy, i, tukar, p, p + 1, r0, u, c, opa);
    if(s > 0.05) kotak_sudut(k, cx, cy, i, tukar, p, p + 1, u, u + 1, c, (lv_opa_t)(opa * s));
}

static void jalan_denah(kanvas_t * k, double cx, double cy, const struct denah * d, const denah_t * m, double uv, double ud, lv_color_t c, lv_opa_t opa)
{
    double kel = floor(m->keluar * m->u + 0.5), lengkung = floor(m->u + 0.5);
    for(int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        double n = floor(d->n[i] * m->u + 0.5), uj = i % 2 ? ud : uv, uk = i % 2 ? uv : ud, p1 = floor(m->g[i] + 0.5) + lengkung, r1 = floor(m->g[j] + 0.5) + lengkung;
        double seberang = floor(d->n[(i + 3) % 4] * m->u + 0.5);
        if(d->n[i] && d->n[j]) {
            kotak_sudut(k, cx, cy, i, false, 0, uj, 0, n, c, opa);
            kotak_sudut(k, cx, cy, i, false, 0, kel, n, uk, c, opa);
            for(int p = (int)kel; p < p1; p++) { /* sudut jalan melengkung */
                double f = (p1 - p - 0.5) / (p1 - kel);
                baris_halus(k, cx, cy, i, false, p, n, r1 - (r1 - n) * sqrt(1 - f * f), c, opa);
            }
        }
        else if(d->n[j]) {
            kotak_sudut(k, cx, cy, i, false, 0, kel, 0, uk, c, opa);
            for(int p = (int)kel; p < seberang; p++) baris_halus(k, cx, cy, i, false, p, 0, r1 * (seberang - p - 0.5) / (seberang - kel), c, opa);
        }
        else if(d->n[i]) {
            kotak_sudut(k, cx, cy, i, false, 0, uj, 0, n, c, opa);
            if(d->n[(i + 2) % 4]) for(int p = (int)n; p < kel; p++) baris_halus(k, cx, cy, i, true, p, 0, p1 * (kel - p - 0.5) / (kel - n), c, opa);
        }
        else if(d->n[(i + 2) % 4] && seberang > 0)
            for(int p = 0; p < seberang; p++) baris_halus(k, cx, cy, i, false, p, 0, kel * sqrt(1 - (p + 0.5) * (p + 0.5) / (seberang * seberang)), c, opa);
    }
}

#define ARUS_N 11
/* Titik-titik jalur dari lajur j lengan i menuju lengan e. */
static void jalur_denah(const struct denah * d, const denah_t * m, double henti, int i, int j, int b, int e, double x[ARUS_N], double y[ARUS_N])
{
    int kl = b == 0 ? m->keluar - 1 : b == 2 ? 0 : d->n[i] - 1 - j;
    if(kl >= m->keluar) kl = m->keluar - 1;
    const int8_t * a = ARAH[i], * z = ARAH[e];
    double u = m->u, q = (d->n[i] - j - 0.5) * u, r = -(kl + 0.5) * u, ga = m->g[i] + u * 0.4, ge = m->g[e] + u * 0.4, gu = ge + u * 1.1;
    double x0 = a[0] * ga - a[1] * q, y0 = a[1] * ga + a[0] * q, x1 = z[0] * ge - z[1] * r, y1 = z[1] * ge + z[0] * r;
    double kx = b == 1 ? (x0 + x1) / 2 : i % 2 ? x1 : x0, ky = b == 1 ? (y0 + y1) / 2 : i % 2 ? y0 : y1;
    x[0] = a[0] * henti - a[1] * q; y[0] = a[1] * henti + a[0] * q;
    for(int t = 0; t < ARUS_N - 2; t++) {
        double f = t / (double)(ARUS_N - 3), v = 1 - f;
        x[t + 1] = v * v * x0 + 2 * v * f * kx + f * f * x1;
        y[t + 1] = v * v * y0 + 2 * v * f * ky + f * f * y1;
    }
    x[ARUS_N - 1] = z[0] * gu - z[1] * r; y[ARUS_N - 1] = z[1] * gu + z[0] * r;
}

/* Hanya tengah simpang yang digambar ulang, dan hanya selama ada lampu hijau. */
static void segarkan_arus(simpul_t * s)
{
    const denah_t m = ukur_denah(s);
    bool hijau = false;
    lv_area_t a;
    for(int i = 0; i < 4; i++) for(int j = 0; j < s->denah->n[i]; j++) hijau |= menyala(s->denah->lampu[i][j]) == 2;
    if(!hijau) return;
    lv_obj_get_coords(s->o, &a);
    int cx = a.x1 + tepi(s->o) + (int)m.cx, cy = a.y1 + tepi(s->o) + (int)m.cy, r = (int)(m.u * 2) + 1;
    lv_area_t b = {cx - (int)m.g[3] - r, cy - (int)m.g[0] - r, cx + (int)m.g[1] + r, cy + (int)m.g[2] + r};
    lv_obj_invalidate_area(s->o, &b);
}

static int langkah_arus(void) { return (int)(lv_tick_get() / 100 % 20); }

static void gambar_denah(simpul_t * s, kanvas_t * k, int x, int y)
{
    const struct denah * d = s->denah;
    const denah_t m = ukur_denah(s);
    double w = lebar(s->o) - 2 * tepi(s->o), h = tinggi(s->o) - 2 * tepi(s->o), u = m.u, cx = floor(x + tepi(s->o) + m.cx), cy = floor(y + tepi(s->o) + m.cy);
    lv_opa_t p = lv_obj_get_style_opa_recursive(s->o, 0), pj = p * lv_obj_get_style_line_opa(s->o, 0) / 255;
    lv_color_t jalan = lv_obj_get_style_line_color(s->o, 0), putih = lv_color_hex(0xffffff), isi = warna_isi(s->o), hijau = lv_color_hex(LAMPU[2]);
    int t = u / 8 < 1 ? 1 : (int)(u / 8), ada = 0;
    double sela = s->i.zebra ? 1.75 : 1;
    if(u < 3) return;
    for(int i = 0; i < 4; i++) ada += d->n[i] > 0;
    if(!ada) return;
    jalan_denah(k, cx, cy, d, &m, h / 2, w / 2, jalan, pj);
    for(int i = 0; i < 4; i++) {
        const int8_t * a = ARAH[i];
        double ujung = (i % 2 ? w : h) / 2, henti = m.g[i] + sela * u;
        int n = d->n[i];
        if(!n) continue;
        for(int j = 0; j < n; j++) { /* lajur diberi rona warna lampunya */
            int l = menyala(d->lampu[i][j]);
            if(l >= 0) kotak_arah(k, cx, cy, a, henti, ujung, (n - j - 1) * u + 1, (n - j) * u - 1, lv_color_hex(LAMPU[l]), p / 5);
        }
        kotak_arah(k, cx, cy, a, henti, ujung, -t / 2.0, t / 2.0 + 0.5, putih, p * 4 / 5);
        for(int j = 1 - m.keluar; j < n; j++)
            for(double q = henti; j && q < ujung - 1; q += u * 0.9) kotak_arah(k, cx, cy, a, q, q + u * 0.35 < ujung ? q + u * 0.35 : ujung, j * u, j * u + 1, putih, p / 2);
    }
    for(int lapis = 0; lapis < 2; lapis++) /* pita dulu, lalu titik yang bergerak di atasnya */
        for(int i = 0; i < 4; i++) for(int j = 0; j < d->n[i]; j++) {
            if(menyala(d->lampu[i][j]) != 2) continue;
            for(int b = 0; b < 3; b++) {
                int e = (i + 1 + b) % 4; /* kiri, lurus, kanan */
                double X[ARUS_N], Y[ARUS_N];
                if(!(d->gerak[i][j] >> b & 1) || !d->n[e]) continue;
                jalur_denah(d, &m, m.g[i] + sela * u, i, j, b, e, X, Y);
                if(!lapis) {
                    lv_color_t c = lv_color_mix(hijau, jalan, 120);
                    int tp = u * 0.42 < 2 ? 2 : (int)(u * 0.42);
                    for(int z = 1; z < ARUS_N; z++) garis(k, cx + X[z - 1], cy + Y[z - 1], cx + X[z], cy + Y[z], tp, c, p, true);
                    cabang(k, cx + X[ARUS_N - 1], cy + Y[ARUS_N - 1], ARAH[e][0], ARAH[e][1], u * 0.1, u * 0.34, t + 1, hijau, p);
                }
                else if(s->i.arus)
                    for(int z = 0; z < 2; z++) {
                        double f = ((langkah_arus() + z * 10) % 20) / 20.0 * (ARUS_N - 1);
                        int o = (int)f;
                        f -= o;
                        bulatan(k, cx + X[o] + (X[o + 1] - X[o]) * f, cy + Y[o] + (Y[o + 1] - Y[o]) * f, u * 0.13 < 1 ? 1 : u * 0.13, putih, p);
                    }
            }
        }
    for(int i = 0; i < 4; i++) {
        const int8_t * a = ARAH[i];
        double henti = m.g[i] + sela * u;
        int n = d->n[i];
        if(!n) continue;
        if(s->i.zebra)
            for(double q = -m.keluar * u + u * 0.14; q < n * u - u * 0.2; q += u * 0.5)
                kotak_arah(k, cx, cy, a, m.g[i] + u * 0.55, m.g[i] + u * 1.35, q, q + u * 0.22, d->jalan[i] ? hijau : putih, d->jalan[i] ? p : p * 3 / 5);
        for(int j = 0; j < n; j++) {
            double q = (n - j - 0.5) * u, sx = -a[1], sy = a[0], hx = -a[0], hy = -a[1];
            int l = menyala(d->lampu[i][j]), b = d->gerak[i][j], tl = u * 0.24 < 2 ? 2 : (int)(u * 0.24);
            double lx = cx + a[0] * (henti + tl * 0.5) - a[1] * q, ly = cy + a[1] * (henti + tl * 0.5) + a[0] * q, lr = u * 0.4 - tl * 0.5;
            double c = henti + u * 1.35, px = cx + a[0] * c - a[1] * q, py = cy + a[1] * c + a[0] * q;
            lv_opa_t pa = l == 2 ? p : p * 3 / 5;
            garis(k, lx - sx * lr, ly - sy * lr, lx + sx * lr, ly + sy * lr, tl, lv_color_hex(l < 0 ? 0x94a3ad : LAMPU[l]), p, true); /* kapsul lampu */
            garis(k, px - hx * u * 0.55, py - hy * u * 0.55, px, py, t, putih, pa, false);
            if(b & LURUS) cabang(k, px, py, hx, hy, u * 0.55, u * 0.24, t, putih, pa);
            if(b & BELOK_KIRI) cabang(k, px, py, sx, sy, u * 0.3, u * 0.18, t, putih, pa);
            if(b & BELOK_KANAN) cabang(k, px, py, -sx, -sy, u * 0.3, u * 0.18, t, putih, pa);
            double m0 = henti + u * 2.2; /* kendaraan di detektor, atau titik bila kosong */
            if(d->terisi[i] >> j & 1) {
                double x0 = cx + a[0] * (m0 + u * 0.28) - a[1] * q, y0 = cy + a[1] * (m0 + u * 0.28) + a[0] * q;
                garis(k, x0, y0, x0 + a[0] * u * 0.62, y0 + a[1] * u * 0.62, u * 0.56 < 2 ? 2 : (int)(u * 0.56), isi, p, true);
                kotak_arah(k, cx, cy, a, m0 + u * 0.32, m0 + u * 0.5, q - u * 0.19, q + u * 0.19, lv_color_hex(0x1d2a33), p);
                kotak_arah(k, cx, cy, a, m0 + u * 0.86, m0 + u * 0.96, q - u * 0.17, q + u * 0.17, lv_color_hex(0x1d2a33), p);
            }
            else bulatan(k, cx + a[0] * (m0 + u * 0.6) - a[1] * q, cy + a[1] * (m0 + u * 0.6) + a[0] * q, u * 0.1 < 1 ? 1 : u * 0.1, putih, p / 2);
        }
    }
}

static void tata_denah(simpul_t * s)
{
    int f = tinggi_huruf(s->o), n = (int)s->nilai, t = f * 2;
    if(n >= 1 && n <= 26) {
        lv_label_set_text_fmt(s->a, "Fase %c", 'A' + n - 1);
        lv_obj_clear_flag(s->b, LV_OBJ_FLAG_HIDDEN);
    }
    else lv_obj_add_flag(s->b, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(s->b, 12, 12);
    lv_obj_set_size(s->b, f * 5, t);
    lv_obj_set_style_radius(s->b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s->b, warna_isi(s->o), 0);
    lv_obj_set_style_bg_opa(s->b, 255, 0);
    lv_obj_set_style_text_color(s->a, teks_di(warna_isi(s->o)), 0);
    taruh(s->a, 0, (t - f) / 2, f * 5, LV_TEXT_ALIGN_CENTER);
}

static void gambar(lv_event_t * e)
{
    simpul_t * s = cari(lv_event_get_target(e));
    kanvas_t * k = KANVAS(e);
    if(!s || !k) return;
    lv_area_t a;
    lv_obj_get_coords(s->o, &a);
    switch(s->i.jenis) {
        case UI_JARUM: gambar_jarum(s, k, a.x1, a.y1); break;
        case UI_GARIS: gambar_garis(s, k, a.x1, a.y1); break;
        case UI_TABEL: gambar_tabel(s, k, a.x1, a.y1); break;
        case UI_SINYAL:
        case UI_PEJALAN: gambar_sinyal(s, k, a.x1, a.y1); break;
        case UI_MUNDUR: gambar_mundur(s, k, a.x1, a.y1); break;
        case UI_SIMPANG: gambar_simpang(s, k, a.x1, a.y1); break;
        case UI_FASE: gambar_fase(s, k, a.x1, a.y1); break;
        case UI_DENAH: gambar_denah(s, k, a.x1, a.y1); break;
        default: break;
    }
}

/* ---------- menata isi ---------- */
static void tata_jarum(simpul_t * s)
{
    const jarum_t j = ukur_jarum(s->o);
    int32_t f = tinggi_huruf(s->o), b = tepi(s->o);
    char t[48];
    /* Bila angkanya akan bertumpuk, tampilkan tiap beberapa bagian saja, atau tidak sama sekali. */
    double r = j.dalam - f * 0.8, n = 0;
    for(int i = 0; i < 2; i++) {
        tulis_angka(t, sizeof(t), i ? s->i.max : s->i.min, s->i.des, NULL);
        if(strlen(t) * f * 0.6 > n) n = strlen(t) * f * 0.6;
    }
    int tiap = 1;
    while(tiap <= s->i.bagi && (r < f || (tiap * 135.0 / s->i.bagi < 90 && 2 * r * sin(RAD(tiap * 135.0 / s->i.bagi)) < n))) tiap++;
    for(int i = 0; i <= s->i.bagi; i++) {
        double a = RAD(135 + 270.0 * i / s->i.bagi);
        bool muat = tiap <= s->i.bagi && i % tiap == 0;
        if(muat) lv_obj_clear_flag(s->sel[i], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s->sel[i], LV_OBJ_FLAG_HIDDEN);
        tulis_angka(t, sizeof(t), s->i.min + (s->i.max - s->i.min) * i / s->i.bagi, s->i.des, NULL);
        lv_label_set_text(s->sel[i], t);
        taruh(s->sel[i], (int32_t)floor(j.cx + r * cos(a) + 0.5) - f * 2 - b, (int32_t)floor(j.cy + r * sin(a) + 0.5) - f / 2 - b, f * 4, LV_TEXT_ALIGN_CENTER);
    }
    tulis_angka(t, sizeof(t), s->nilai, s->i.des, s->satuan);
    lv_label_set_text(s->a, t);
    taruh(s->a, -b, (int32_t)(j.cy + j.r * 0.74) - f / 2 - b, lebar(s->o), LV_TEXT_ALIGN_CENTER);
}

static void tata_tabel(simpul_t * s)
{
    int32_t b = tepi(s->o), w = lebar(s->o) - 2 * b, h = tinggi(s->o) - 2 * b, f = tinggi_huruf(s->o);
    int bobot[MAKS_KOLOM], jumlah = 0;
    const char * q = s->lebar;
    for(int k = 0; k < s->kolom; k++) {
        bobot[k] = 1;
        if(q && *q) {
            int v = atoi(q);
            bobot[k] = v < 1 ? 1 : v > 100 ? 100 : v;
            q = strchr(q, ',');
            if(q) q++;
        }
        jumlah += bobot[k];
    }
    for(int r = 0; r < s->baris; r++) {
        int kiri = 0;
        int32_t y0 = h * r / s->baris, y1 = h * (r + 1) / s->baris;
        for(int k = 0; k < s->kolom; k++) {
            lv_obj_t * l = s->sel[r * s->kolom + k];
            int32_t x0 = w * kiri / jumlah, x1 = w * (kiri += bobot[k]) / jumlah;
            if(!l) continue;
            lv_obj_set_pos(l, x0 + 8, y0 + (y1 - y0 - f) / 2);
            lv_obj_set_size(l, x1 - x0 > 17 ? x1 - x0 - 16 : 1, f);
            if(r == 0 && s->i.kepala) lv_obj_set_style_text_color(l, teks_di(warna_isi(s->o)), 0);
        }
    }
}

static void tata_angka(simpul_t * s)
{
    int32_t b = tepi(s->o), w = lebar(s->o) - 2 * b, h = tinggi(s->o) - 2 * b, t = h < w / 3 ? h : w / 3, r = lv_obj_get_style_radius(s->o, 0) - b;
    lv_obj_t * o[2] = {s->a, s->b};
    for(int i = 0; i < 2; i++) {
        lv_obj_set_pos(o[i], i ? w - t : 0, 0);
        lv_obj_set_size(o[i], t < 1 ? 1 : t, h < 1 ? 1 : h);
        lv_obj_set_style_radius(o[i], r < 0 ? 0 : r, 0);
        lv_obj_set_style_bg_color(o[i], warna_isi(s->o), 0);
        lv_obj_set_style_bg_opa(o[i], 255, 0);
        lv_obj_set_style_text_color(o[i], teks_di(warna_isi(s->o)), 0);
    }
    char c[64];
    tulis_angka(c, sizeof(c), s->nilai, s->i.des, s->satuan);
    lv_label_set_text(s->c, c);
    taruh(s->c, t, (h - tinggi_huruf(s->o)) / 2, w - 2 * t, LV_TEXT_ALIGN_CENTER);
}

/* Gaya tombol di dalam lv_btnmatrix. */
static void gaya_tombol(lv_obj_t * o, lv_color_t isi, int32_t rad)
{
    lv_obj_set_style_radius(o, rad, TOMBOL);
    lv_obj_set_style_bg_color(o, isi, DICENTANG);
    lv_obj_set_style_bg_opa(o, 255, DICENTANG);
    lv_obj_set_style_text_color(o, teks_di(isi), DICENTANG);
    lv_obj_set_style_bg_color(o, lv_color_hex(0x808080), DITEKAN);
    lv_obj_set_style_bg_opa(o, 120, DITEKAN);
}

static int hari_bulan(int t, int b)
{
    static const uint8_t H[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return b == 2 && (t % 4 == 0 && (t % 100 != 0 || t % 400 == 0)) ? 29 : H[b - 1];
}
/* 0 = Senin */
static int hari_ke(int t, int b, int h)
{
    static const uint8_t K[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if(b < 3) t--;
    return (t + t / 4 - t / 100 + t / 400 + K[b - 1] + h + 6) % 7;
}
static bool tanggal_sah(int v)
{
    int t = v / 10000, b = v / 100 % 100, h = v % 100;
    return t >= 1900 && t <= 2999 && b >= 1 && b <= 12 && h >= 1 && h <= hari_bulan(t, b);
}

static void isi_kalender(simpul_t * s)
{
    static const char * const BULAN[] = {"Januari", "Februari", "Maret", "April", "Mei", "Juni", "Juli", "Agustus", "September", "Oktober", "November", "Desember"};
    static const char * const HARI[] = {"Sen", "Sel", "Rab", "Kam", "Jum", "Sab", "Min"};
    static const char * const ANGKA[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25", "26", "27", "28", "29", "30", "31"};
    char t[32];
    snprintf(t, sizeof(t), "%s %d", BULAN[s->bulan - 1], s->tahun);
    lv_label_set_text(s->c, t);
    int awal = hari_ke(s->tahun, s->bulan, 1), n = hari_bulan(s->tahun, s->bulan), p = 0;
    for(int i = 0; i < 49; i++) {
        int h = i - 7 - awal;
        if(i && i % 7 == 0) s->peta[p++] = "\n";
        s->peta[p++] = i < 7 ? HARI[i] : h >= 0 && h < n ? ANGKA[h] : " ";
    }
    s->peta[p] = "";
    lv_btnmatrix_set_map(s->d, PETA(s->peta));
    lv_btnmatrix_clear_btn_ctrl_all(s->d, CTRL(CHECKED) | CTRL(DISABLED) | CTRL(HIDDEN));
    lv_btnmatrix_set_btn_ctrl_all(s->d, CTRL(CLICK_TRIG) | CTRL(NO_REPEAT));
    for(int i = 0; i < 49; i++) {
        int h = i - 7 - awal;
        if(i < 7) lv_btnmatrix_set_btn_ctrl(s->d, i, CTRL(DISABLED));
        else if(h < 0 || h >= n) lv_btnmatrix_set_btn_ctrl(s->d, i, CTRL(HIDDEN));
        else if((int)s->nilai == (s->tahun * 100 + s->bulan) * 100 + h + 1) lv_btnmatrix_set_btn_ctrl(s->d, i, CTRL(CHECKED));
    }
}

static void tata_kalender(simpul_t * s)
{
    int32_t b = tepi(s->o), w = lebar(s->o) - 2 * b, h = tinggi(s->o) - 2 * b, f = tinggi_huruf(s->o), t = f + 16;
    if(t > h / 3) t = h / 3;
    if(t < 1) t = 1;
    lv_obj_set_pos(s->a, 0, 0);
    lv_obj_set_pos(s->b, w - w / 7, 0);
    lv_obj_set_size(s->a, w / 7 + 1, t);
    lv_obj_set_size(s->b, w / 7 + 1, t);
    int32_t r = lv_obj_get_style_radius(s->o, 0) - b;
    r = r < 0 ? 0 : r > 8 ? 8 : r;
    lv_obj_set_style_radius(s->a, r, 0);
    lv_obj_set_style_radius(s->b, r, 0);
    taruh(s->c, w / 7, (t - f) / 2, w - 2 * (w / 7), LV_TEXT_ALIGN_CENTER);
    lv_obj_set_pos(s->d, 0, t);
    lv_obj_set_size(s->d, w < 1 ? 1 : w, h - t < 1 ? 1 : h - t);
    lv_obj_set_style_pad_all(s->d, 3, 0);
    gaya_tombol(s->d, warna_isi(s->o), r);
}

static void tata_grup(simpul_t * s)
{
    int32_t r = lv_obj_get_style_radius(s->o, 0);
    lv_obj_set_style_bg_color(s->o, lv_obj_get_style_line_color(s->o, 0), TOMBOL);
    lv_obj_set_style_bg_opa(s->o, lv_obj_get_style_line_opa(s->o, 0), TOMBOL);
    gaya_tombol(s->o, warna_isi(s->o), r > 4 && r < 999 ? r - 4 : r);
}

/* Kodenya dibuat ulang hanya bila teks, ukuran, atau warnanya berubah. */
static void tata_qr(simpul_t * s)
{
    int w = lebar(s->o) - 2 * tepi(s->o), h = tinggi(s->o) - 2 * tepi(s->o), sisi = (w < h ? w : h) * 9 / 10; /* sisanya tepi kosong yang dibutuhkan pembaca QR */
    lv_color_t gelap = lv_obj_get_style_text_color(s->o, 0), terang = lv_obj_get_style_bg_color(s->o, 0);
    uint32_t c[2] = {W32(gelap), W32(terang)};
    if(sisi > 600) sisi = 600;
    if(!s->qr_baru && sisi == s->qr_sisi && memcmp(c, s->qr_warna, sizeof(c)) == 0) return;
    s->qr_baru = false;
    s->qr_sisi = sisi;
    memcpy(s->qr_warna, c, sizeof(c));
    if(s->a) lv_obj_del(s->a);
    s->a = NULL;
#if LV_USE_QRCODE
    if(sisi < 21 || !s->teks || !s->teks[0]) return;
#if LVGL_VERSION_MAJOR >= 9
    s->a = lv_qrcode_create(s->o);
    lv_qrcode_set_size(s->a, sisi);
    lv_qrcode_set_dark_color(s->a, gelap);
    lv_qrcode_set_light_color(s->a, terang);
#else
    s->a = lv_qrcode_create(s->o, sisi, gelap, terang);
#endif
    lv_obj_set_pos(s->a, (w - sisi) / 2, (h - sisi) / 2);
    lv_qrcode_update(s->a, s->teks, strlen(s->teks));
#endif
}

static void tata_fase(simpul_t * s);
static void tata(simpul_t * s)
{
    if(s->sibuk) return; /* mengubah gaya di sini bisa mengirim kejadian "gaya berubah" lagi */
    s->sibuk = true;
    switch(s->i.jenis) {
        case UI_JARUM: tata_jarum(s); break;
        case UI_TABEL: tata_tabel(s); break;
        case UI_QR: tata_qr(s); break;
        case UI_ANGKA: tata_angka(s); break;
        case UI_KALENDER: tata_kalender(s); break;
        case UI_GRUP: tata_grup(s); break;
        case UI_FASE: tata_fase(s); break;
        case UI_DENAH: tata_denah(s); break;
        default: break;
    }
    s->sibuk = false;
}

/* ---------- isi ---------- */
static void isi_sel(simpul_t * s, int i, const char * t, size_t n)
{
    char * b = malloc(n + 1);
    if(!b) return;
    memcpy(b, t, n);
    b[n] = 0;
    if(!s->sel[i]) {
        s->sel[i] = tulisan(s->o);
        lv_label_set_long_mode(s->sel[i], LV_LABEL_LONG_DOT);
    }
    lv_label_set_text(s->sel[i], b);
    free(b);
}

static void isi_tabel(simpul_t * s, const char * t)
{
    if(!t) t = "";
    int baris = 1, kolom = 1, k = 1;
    for(const char * q = t; *q; q++) {
        if(*q == '\n') { baris++; k = 1; }
        else if(*q == '|' && ++k > kolom) kolom = k;
    }
    if(kolom > MAKS_KOLOM) kolom = MAKS_KOLOM;
    if(baris > MAKS_BARIS) baris = MAKS_BARIS;
    if(baris * kolom > MAKS_SEL) baris = MAKS_SEL / kolom;
    if(baris != s->baris || kolom != s->kolom) {
        lv_obj_t ** b = calloc(baris * kolom, sizeof(*b));
        if(!b) return;
        for(int i = 0; i < s->baris * s->kolom; i++) if(s->sel[i]) lv_obj_del(s->sel[i]);
        free(s->sel);
        s->sel = b; s->baris = baris; s->kolom = kolom;
    }
    for(int r = 0; r < baris; r++) {
        for(k = 0; k < kolom; k++) {
            size_t n = strcspn(t, "|\n");
            if(n || s->sel[r * kolom + k]) isi_sel(s, r * kolom + k, t, n);
            t += n;
            if(*t == '|') t++; /* di akhir baris, sel sisanya tetap kosong */
        }
        t += strcspn(t, "\n");
        if(*t) t++;
    }
}

#define MAKS_FASE 16
/* Nama tiap baris menjadi tulisan; garis waktunya digambar gambar_fase(). */
static void isi_fase(simpul_t * s)
{
    const char * q = s->teks;
    for(int i = 0; i < s->baris; i++) if(s->sel[i]) lv_obj_del(s->sel[i]);
    memset(s->sel, 0, MAKS_FASE * sizeof(*s->sel));
    s->baris = s->kolom = 0;
    s->total = 0;
    while(s->baris < MAKS_FASE && *q) {
        size_t n = strcspn(q, "|\n");
        int l, d, t = 0;
        isi_sel(s, s->baris++, q, n);
        if((int)n > s->kolom) s->kolom = n;
        q += n;
        if(*q == '|') q++;
        while(potong(&q, &l, &d)) t += d;
        if(t > s->total) s->total = t;
        q += strcspn(q, "\n");
        if(*q) q++;
    }
    char t[16];
    snprintf(t, sizeof(t), "%d", s->total);
    lv_label_set_text(s->b, t);
}

static void tata_fase(simpul_t * s)
{
    const fase_t u = ukur_fase(s);
    int32_t f = tinggi_huruf(s->o), y = u.atas + u.baris * s->baris + 2;
    for(int i = 0; i < s->baris; i++) if(s->sel[i]) taruh(s->sel[i], 8, u.atas + u.baris * i + (u.baris - f) / 2, u.nama - 8, LV_TEXT_ALIGN_LEFT);
    taruh(s->a, u.kiri, y, u.lebar / 2, LV_TEXT_ALIGN_LEFT);
    taruh(s->b, u.kiri + u.lebar / 2, y, u.lebar - u.lebar / 2, LV_TEXT_ALIGN_RIGHT);
}

static void isi_grup(simpul_t * s)
{
    int n = 1, p = 0;
    for(char * q = s->teks; *q; q++) n += *q == '\n';
    if(n > 60) n = 60;
    s->kolom = n;
    s->peta = calloc(n * 2 + 1, sizeof(*s->peta));
    if(!s->peta) return;
    char * q = s->teks;
    for(int i = 0; i < n; i++) {
        size_t k = strcspn(q, "\n");
        bool habis = !q[k];
        q[k] = 0;
        if(i && s->i.kolom > 0 && i % s->i.kolom == 0) s->peta[p++] = "\n";
        s->peta[p++] = k ? q : " "; /* teks kosong berarti akhir daftar bagi LVGL */
        q += k + !habis;
    }
    s->peta[p] = "";
    lv_btnmatrix_set_map(s->o, PETA(s->peta));
    lv_btnmatrix_set_btn_ctrl_all(s->o, CTRL(CLICK_TRIG) | CTRL(NO_REPEAT));
}

static void pilih(simpul_t * s, int n)
{
    if(!s->peta) return;
    s->nilai = n < 0 ? 0 : n >= s->kolom ? s->kolom - 1 : n;
    lv_btnmatrix_clear_btn_ctrl_all(s->o, CTRL(CHECKED));
    lv_btnmatrix_set_btn_ctrl(s->o, (uint16_t)s->nilai, CTRL(CHECKED));
    lv_btnmatrix_set_selected_btn(s->o, TANPA);
}

/* ---------- sentuhan ---------- */
static void ubah(simpul_t * s, double v)
{
    double lama = s->nilai;
    ui_widget_atur(s->o, v);
    if(s->nilai != lama) KIRIM(s->o, LV_EVENT_VALUE_CHANGED);
}

static void sentuh(lv_event_t * e)
{
    simpul_t * s = lv_event_get_user_data(e);
    lv_obj_t * o = lv_event_get_target(e);
    if(s->i.jenis == UI_ANGKA) { ubah(s, s->nilai + (o == s->a ? -s->i.langkah : s->i.langkah)); return; }
    int b = s->tahun * 12 + s->bulan - 1 + (o == s->a ? -1 : 1);
    if(b < 1900 * 12 || b >= 3000 * 12) return;
    s->tahun = b / 12; s->bulan = b % 12 + 1;
    isi_kalender(s);
}

static void sentuh_hari(lv_event_t * e)
{
    simpul_t * s = lv_event_get_user_data(e);
    int i = lv_btnmatrix_get_selected_btn(s->d), h = i - 7 - hari_ke(s->tahun, s->bulan, 1) + 1;
    lv_btnmatrix_set_selected_btn(s->d, TANPA);
    if(i >= 7 && i < 49 && h >= 1 && h <= hari_bulan(s->tahun, s->bulan)) ubah(s, (s->tahun * 100 + s->bulan) * 100 + h);
}

static void sentuh_grup(lv_event_t * e)
{
    simpul_t * s = lv_event_get_user_data(e);
    uint32_t i = lv_btnmatrix_get_selected_btn(s->o);
    if(i < (uint32_t)s->kolom) pilih(s, i);
}

static void umum(lv_event_t * e)
{
    lv_obj_t * o = lv_event_get_target(e);
    simpul_t * s = cari(o);
    if(!s) return;
    if(lv_event_get_code(e) == LV_EVENT_STYLE_CHANGED) { tata(s); return; }
    simpul_t ** p = &daftar;
    while(*p != s) p = &(*p)->lanjut;
    *p = s->lanjut;
    simpul_t * l = daftar;
    while(l && !berlampu(l)) l = l->lanjut;
    if(!l && jam_kedip) { lv_timer_del(jam_kedip); jam_kedip = NULL; }
    free(s->teks); free(s->satuan); free(s->lebar); free(s->sel); free(s->peta); free(s->denah); free(s);
}

/* ---------- API ---------- */
static int baca_tanggal(const char * t)
{
    int y = 0, b = 0, h = 0;
    if(!t || sscanf(t, "%4d-%2d-%2d", &y, &b, &h) != 3) return 0;
    int v = (y * 100 + b) * 100 + h;
    return y > 0 && b > 0 && h > 0 && tanggal_sah(v) ? v : 0;
}

lv_obj_t * ui_widget_buat(lv_obj_t * induk, const ui_widget_t * isi)
{
    simpul_t * s = calloc(1, sizeof(*s));
    if(!s) return NULL;
    s->i = *isi;
    s->teks = salin(isi->teks); s->satuan = salin(isi->satuan); s->lebar = salin(isi->lebar);
    s->i.teks = s->i.satuan = s->i.lebar = NULL;
    if(!s->teks || !s->satuan || !s->lebar) { free(s->teks); free(s->satuan); free(s->lebar); free(s); return NULL; }
    if(!(s->i.max > s->i.min)) s->i.max = s->i.min + 1;
    if(!(s->i.langkah > 0)) s->i.langkah = 1;
    s->i.des = isi->des < 0 ? 0 : isi->des > 3 ? 3 : isi->des;
    s->i.bagi = isi->bagi < 1 ? 1 : isi->bagi > MAKS_BAGI ? MAKS_BAGI : isi->bagi;
    s->i.tebal = isi->tebal < 1 ? 1 : isi->tebal > 60 ? 60 : isi->tebal;
    const int j = isi->jenis;
    lv_obj_t * o = s->o = j == UI_GRUP ? lv_btnmatrix_create(induk) : polos(induk);
    if(j == UI_GRUP) lv_obj_remove_style_all(o);
    s->lanjut = daftar;
    daftar = s;

    lv_obj_set_style_text_color(o, lv_color_hex(j == UI_QR ? 0x000000 : 0x212121), 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(j == UI_GARIS ? 0x455a64 : 0x2196f3), IND);
    lv_obj_set_style_line_color(o, lv_color_hex(0xe0e0e0), 0);
    lv_obj_set_style_line_opa(o, 255, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(0xffffff), 0);
    if(j != UI_JARUM && j != UI_GARIS && j != UI_SIMPANG) lv_obj_set_style_bg_opa(o, 255, 0);
    if(j == UI_TABEL || j == UI_ANGKA || j == UI_KALENDER || j == UI_GRUP || j == UI_FASE) {
        lv_obj_set_style_radius(o, 8, 0);
        lv_obj_set_style_border_color(o, lv_color_hex(0xe0e0e0), 0);
        lv_obj_set_style_border_width(o, j == UI_GRUP ? 0 : 2, 0);
    }
    if(j == UI_SINYAL || j == UI_PEJALAN || j == UI_MUNDUR) {
        lv_obj_set_style_bg_color(o, lv_color_hex(0x1b2126), 0);
        lv_obj_set_style_radius(o, 10, 0);
    }
    if(j == UI_MUNDUR) {
        lv_obj_set_style_bg_color(o, lv_color_hex(0xff3b30), IND);
        lv_obj_set_style_line_color(o, lv_color_hex(0xffffff), 0);
        lv_obj_set_style_line_opa(o, 20, 0);
    }
    if(j == UI_DENAH) {
        s->denah = calloc(1, sizeof(*s->denah));
        if(!s->denah) s->i.jenis = UI_GARIS;
        lv_obj_set_style_bg_color(o, lv_color_hex(0xe3e9e6), 0);
        lv_obj_set_style_bg_color(o, lv_color_hex(0x3b82f6), IND);
        lv_obj_set_style_line_color(o, lv_color_hex(0x4a5660), 0);
        lv_obj_set_style_radius(o, 20, 0);
    }
    if(j == UI_SIMPANG) lv_obj_set_style_line_color(o, lv_color_hex(0x3b444b), 0);
    if(berlampu(s) && !jam_kedip) jam_kedip = lv_timer_create(kedip, 100, NULL);
    if(j == UI_JARUM || j == UI_GARIS || j == UI_TABEL || j >= UI_SINYAL) lv_obj_add_event_cb(o, gambar, LV_EVENT_DRAW_MAIN, NULL);

    switch(j) {
        case UI_JARUM:
            s->nilai = bulatkan(isi->nilai, s->i.des);
            s->sel = calloc(s->i.bagi + 1, sizeof(*s->sel));
            if(!s->sel) { s->i.jenis = UI_GARIS; break; }
            for(int i = 0; i <= s->i.bagi; i++) s->sel[i] = tulisan(o);
            s->a = tulisan(o);
            break;
        case UI_TABEL: isi_tabel(s, s->teks); break;
        case UI_GARIS: lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE); break;
        case UI_QR: s->qr_baru = true; break;
        case UI_SINYAL:
        case UI_PEJALAN: ui_widget_atur(o, isi->nilai); break;
        case UI_MUNDUR:
            s->i.bagi = isi->bagi < 1 ? 1 : isi->bagi > 4 ? 4 : isi->bagi;
            ui_widget_atur(o, isi->nilai);
            break;
        case UI_SIMPANG: break;
        case UI_DENAH:
            if(!s->denah) break;
            isi_denah(s->denah, s->teks);
            lampu_denah(s->denah, s->lebar);
            s->b = polos(o);
            lv_obj_clear_flag(s->b, LV_OBJ_FLAG_CLICKABLE);
            s->a = tulisan(s->b);
            ui_widget_atur(o, isi->nilai);
            break;
        case UI_FASE:
            s->nilai = bulatkan(isi->nilai, 1);
            s->sel = calloc(MAKS_FASE, sizeof(*s->sel));
            if(!s->sel) { s->i.jenis = UI_GARIS; break; }
            s->a = tulisan(o); s->b = tulisan(o);
            lv_label_set_text(s->a, "0");
            isi_fase(s);
            break;
        case UI_ANGKA:
            s->a = tombol(o, LV_SYMBOL_MINUS);
            s->b = tombol(o, LV_SYMBOL_PLUS);
            s->c = tulisan(o);
            for(int i = 0; i < 2; i++) {
                static const lv_event_code_t K[] = {LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED, LV_EVENT_LONG_PRESSED_REPEAT};
                for(int k = 0; k < 3; k++) lv_obj_add_event_cb(i ? s->b : s->a, sentuh, K[k], s);
            }
            ui_widget_atur(o, isi->nilai);
            break;
        case UI_KALENDER: {
            s->peta = calloc(56, sizeof(*s->peta));
            s->a = tombol(o, LV_SYMBOL_LEFT);
            s->b = tombol(o, LV_SYMBOL_RIGHT);
            s->c = tulisan(o);
            s->d = lv_btnmatrix_create(o);
            lv_obj_remove_style_all(s->d);
            lv_obj_add_event_cb(s->a, sentuh, LV_EVENT_CLICKED, s);
            lv_obj_add_event_cb(s->b, sentuh, LV_EVENT_CLICKED, s);
            lv_obj_add_event_cb(s->d, sentuh_hari, LV_EVENT_VALUE_CHANGED, s);
            int v = baca_tanggal(s->teks);
            s->tahun = 2026; s->bulan = 1;
            if(s->peta) { if(v) ui_widget_atur(o, v); else isi_kalender(s); }
            break;
        }
        default:
            lv_obj_set_style_pad_all(o, 4, 0);
            lv_obj_set_style_pad_gap(o, 4, 0);
            isi_grup(s);
            pilih(s, (int)bulatkan(isi->nilai, 0));
            lv_obj_add_event_cb(o, sentuh_grup, LV_EVENT_VALUE_CHANGED, s);
    }
    lv_obj_add_event_cb(o, umum, LV_EVENT_STYLE_CHANGED, NULL);
    lv_obj_add_event_cb(o, umum, LV_EVENT_DELETE, NULL);
    return o;
}

void ui_widget_segarkan(lv_obj_t * o)
{
    simpul_t * s = cari(o);
    if(s) tata(s);
}

bool ui_widget_ada(lv_obj_t * o, ui_widget_jenis_t * jenis)
{
    simpul_t * s = cari(o);
    if(s && jenis) *jenis = s->i.jenis;
    return s != NULL;
}

bool ui_widget_nilai(lv_obj_t * o, double * v)
{
    simpul_t * s = cari(o);
    if(!s || s->i.jenis == UI_TABEL || s->i.jenis == UI_GARIS || s->i.jenis == UI_QR || s->i.jenis == UI_SIMPANG) return false;
    if(v) *v = s->nilai;
    return true;
}

bool ui_widget_rentang(lv_obj_t * o, double * min, double * max)
{
    simpul_t * s = cari(o);
    if(!s || (s->i.jenis != UI_JARUM && s->i.jenis != UI_ANGKA)) return false;
    *min = s->i.min; *max = s->i.max;
    return true;
}

bool ui_widget_atur(lv_obj_t * o, double v)
{
    simpul_t * s = cari(o);
    if(!s || !ui_widget_nilai(o, NULL)) return false;
    switch(s->i.jenis) {
        case UI_JARUM: /* di luar rentang jarumnya mentok, tetapi angkanya tetap yang sebenarnya */
            v = bulatkan(v, s->i.des);
            if(v == s->nilai) break;
            s->nilai = v;
            tata(s);
            lv_obj_invalidate(o);
            break;
        case UI_ANGKA:
            s->nilai = bulatkan(v < s->i.min ? s->i.min : v > s->i.max ? s->i.max : v, s->i.des);
            tata(s);
            break;
        case UI_KALENDER: {
            int n = v > 0 && v < 1e8 ? (int)v : 0;
            if(!tanggal_sah(n) || !s->peta) return true;
            s->nilai = n; s->tahun = n / 10000; s->bulan = n / 100 % 100;
            isi_kalender(s);
            break;
        }
        case UI_SINYAL:
        case UI_PEJALAN:
        case UI_MUNDUR:
        case UI_FASE:
        case UI_DENAH:
            v = bulatkan(v, s->i.jenis == UI_FASE ? 1 : 0);
            if((s->i.jenis == UI_SINYAL || s->i.jenis == UI_PEJALAN) && !(v >= 0 && v < STATUS_N)) v = 0;
            if(v == s->nilai) break;
            s->nilai = v;
            if(s->i.jenis == UI_DENAH) tata(s);
            lv_obj_invalidate(o);
            break;
        default: pilih(s, (int)bulatkan(v, 0));
    }
    return true;
}

const char * ui_widget_teks(lv_obj_t * o, char * b, uint32_t n)
{
    simpul_t * s = cari(o);
    if(!s) return NULL;
    switch(s->i.jenis) {
        case UI_QR:
        case UI_SIMPANG: return s->teks;
        case UI_SINYAL:
        case UI_PEJALAN: return STATUS[(int)s->nilai];
        case UI_DENAH: {
            uint32_t p = 0;
            for(int i = 0; i < 4; i++) {
                if(i && p + 1 < n) b[p++] = ',';
                for(int k = 0; k < s->denah->n[i]; k++) if(p + 1 < n) b[p++] = '0' + s->denah->lampu[i][k];
            }
            b[p] = 0;
            return b;
        }
        case UI_MUNDUR:
        case UI_FASE: tulis_angka(b, n, s->nilai, s->i.jenis == UI_FASE && s->nilai != floor(s->nilai), NULL); return b;
        case UI_JARUM:
        case UI_ANGKA: tulis_angka(b, n, s->nilai, s->i.des, NULL); return b;
        case UI_KALENDER: {
            int v = (int)s->nilai;
            if(v) snprintf(b, n, "%04d-%02d-%02d", v / 10000, v / 100 % 100, v % 100); else b[0] = 0;
            return b;
        }
        case UI_GRUP: return s->peta ? lv_btnmatrix_get_btn_text(o, (uint16_t)s->nilai) : "";
        default: return NULL;
    }
}

bool ui_widget_tulis(lv_obj_t * o, const char * t)
{
    simpul_t * s = cari(o);
    if(!s) return false;
    if(s->i.jenis == UI_DENAH) { lampu_denah(s->denah, t); lv_obj_invalidate(o); }
    else if(s->i.jenis == UI_TABEL) { isi_tabel(s, t); tata(s); lv_obj_invalidate(o); }
    else if(s->i.jenis == UI_SINYAL || s->i.jenis == UI_PEJALAN) { int v = baca_status(t); if(v >= 0) ui_widget_atur(o, v); }
    else if(s->i.jenis == UI_QR || s->i.jenis == UI_SIMPANG || s->i.jenis == UI_FASE) {
        if(strcmp(s->teks, t) == 0) return true;
        char * b = salin(t);
        if(!b) return true;
        free(s->teks);
        s->teks = b;
        s->qr_baru = true;
        if(s->i.jenis == UI_FASE) isi_fase(s);
        tata(s);
        lv_obj_invalidate(o);
    }
    else if(s->i.jenis == UI_KALENDER) { int v = baca_tanggal(t); if(v) ui_widget_atur(o, v); }
    return true;
}

bool ui_widget_sel(lv_obj_t * o, int baris, int kolom, const char * t)
{
    simpul_t * s = cari(o);
    if(s && s->i.jenis == UI_SIMPANG) { /* baris = lengan */
        int v = baca_status(t);
        if(baris < 0 || baris >= (int)strlen(s->teks) || kolom != 0 || v < 0) return false;
        s->teks[baris] = '0' + v;
        lv_obj_invalidate(o);
        return true;
    }
    if(s && s->i.jenis == UI_DENAH) { /* baris = lengan, kolom = lajur */
        struct denah * d = s->denah;
        int v = baca_status(t);
        if(baris < 0 || baris > 3 || !d->n[baris]) return false;
        if(strcmp(t, "jalan") == 0 || strcmp(t, "berhenti") == 0) d->jalan[baris] = t[0] == 'j';
        else if(kolom < 0 || kolom >= d->n[baris]) return false;
        else if(strcmp(t, "terisi") == 0) d->terisi[baris] |= 1 << kolom;
        else if(strcmp(t, "kosong") == 0) d->terisi[baris] &= ~(1 << kolom);
        else if(v >= 0) d->lampu[baris][kolom] = v;
        else return false;
        lv_obj_invalidate(o);
        return true;
    }
    if(!s || s->i.jenis != UI_TABEL || baris < 0 || kolom < 0 || baris >= s->baris || kolom >= s->kolom) return false;
    lv_obj_t * l = s->sel[baris * s->kolom + kolom];
    isi_sel(s, baris * s->kolom + kolom, t, strlen(t));
    if(!l) tata(s);
    return true;
}
