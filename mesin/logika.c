/* Lihat logika.h.
 *
 * Fungsi pengguna tidak pernah berjalan di dalam fungsi pengguna lain: perubahan
 * yang terjadi saat Lua sedang bekerja masuk antrean dan diproses sesudahnya.
 * Galat apa pun menghentikan seluruh logika setelah memanggil saat_galat(),
 * supaya tidak ada bagian yang terus berjalan dengan keadaan setengah jadi. */
#include "logika.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lua/lua.h"
#include "lua/lauxlib.h"
#include "lua/lualib.h"
#include "ui_hubungan.h"
#include "ui_widget.h"

#include "gaya_c_lua.h"

#if LVGL_VERSION_MAJOR >= 9
#define lv_obj_set_style_bg_img_opa lv_obj_set_style_bg_image_opa
#endif

#define MAKS_MEMORI (1024 * 1024)
#define MAKS_LANGKAH 100       /* x LANGKAH instruksi per panggilan */
#define LANGKAH 10000
#define MAKS_TUGAS 32
#define MAKS_DENGAR 128
#define MAKS_ANTRE 256
#define MAKS_BERUNTUN 500
#define MAKS_CATAT 40          /* baris per detik */

typedef struct { char * nama; lv_obj_t * o; int io; } nama_t;
typedef struct { char * nama, * isi; } berkas_t;
typedef enum { KOSONG, SEKALI, ULANG, JALUR } jenis_tugas_t;
typedef struct {
    jenis_tugas_t jenis;
    uint16_t seri;             /* agar id lama tidak menghentikan tugas baru */
    bool henti;
    int ref;
    lua_State * co;
    uint32_t kapan, periode;
} tugas_t;
typedef struct { lv_obj_t * o; int io; uint8_t saat; int ref; } dengar_t;
typedef struct { int ke; double v; } antre_t;

static nama_t * nama; static int n_nama;
static berkas_t * berkas; static int n_berkas;
static lua_State * L;
static size_t terpakai;
static tugas_t tugas[MAKS_TUGAS];
static dengar_t dengar[MAKS_DENGAR]; static int n_dengar;
static antre_t antre[MAKS_ANTRE]; static int n_antre;
static int sisa, ref_galat, sedang = -1;
static int ref_serial[LOGIKA_SERIAL];
static bool sibuk, mati, penuh;
static uint32_t awal, detik_catat; static int n_catat;
static lv_timer_t * pewaktu;

__attribute__((weak)) void logika_lapor(bool galat, const char * t) { (void)galat; (void)t; }
#define MAKS_SIMPAN 32
static struct { char nama[16]; double v; } simpanan[MAKS_SIMPAN]; static int n_simpan;
__attribute__((weak)) bool logika_ingat(const char * nm, double * v)
{
    for(int i = 0; i < n_simpan; i++) if(strcmp(simpanan[i].nama, nm) == 0) { *v = simpanan[i].v; return true; }
    return false;
}
__attribute__((weak)) bool logika_simpan(const char * nm, double v)
{
    int i = 0;
    while(i < n_simpan && strcmp(simpanan[i].nama, nm) != 0) i++;
    if(i == MAKS_SIMPAN) return false;
    if(i == n_simpan) { snprintf(simpanan[i].nama, sizeof(simpanan[i].nama), "%s", nm); n_simpan++; }
    simpanan[i].v = v;
    return true;
}
__attribute__((weak)) bool logika_serial_buka(int p, int baud, int rx, int tx) { (void)p; (void)baud; (void)rx; (void)tx; return true; }
__attribute__((weak)) void logika_serial_kirim(int p, const uint8_t * d, size_t n) { (void)p; (void)d; (void)n; }
__attribute__((weak)) void * logika_realloc(void * p, size_t n) { return realloc(p, n); }

static void * alokasi(void * ud, void * p, size_t lama, size_t baru)
{
    size_t * pakai = ud;
    if(!p) lama = 0;
    if(!baru) { *pakai -= lama; if(p) free(p); return NULL; }
    if(baru > lama && *pakai - lama + baru > MAKS_MEMORI) return NULL;
    void * q = logika_realloc(p, baru);
    if(q) *pakai = *pakai - lama + baru;
    return q;
}

/* ---------- menjalankan ---------- */
/* Galat di baris milik pengguna, bukan di dalam pembantu gaya_c.lua. */
static int salah_di(lua_State * K, const char * p)
{
    lua_Debug d;
    luaL_checkstack(K, 4, NULL);
    lua_pushliteral(K, "");
    for(int i = 0; lua_getstack(K, i, &d); i++) {
        lua_getinfo(K, "Sl", &d);
        if(d.source[0] != '@' || d.currentline < 1) continue;
        lua_pushfstring(K, "%s:%d: ", d.short_src, d.currentline);
        break;
    }
    lua_pushstring(K, p);
    lua_concat(K, 2);
    return lua_error(K);
}
static int l_salah(lua_State * K) { return salah_di(K, lua_tostring(K, 1)); }

static void hook(lua_State * K, lua_Debug * d)
{
    (void)d;
    if(--sisa <= 0) salah_di(K, "terlalu lama tanpa jeda; perulangan panjang perlu tunggu() di dalam jalankan()");
}

static void lepas_tugas(tugas_t * t)
{
    if(t->jenis != KOSONG) luaL_unref(L, LUA_REGISTRYINDEX, t->ref);
    t->jenis = KOSONG;
    t->co = NULL;
    t->seri++;
}

static void gagal(lua_State * K)
{
    const char * p = lua_tostring(K, -1);
    mati = true;
    n_antre = 0;
    logika_lapor(true, !p ? "galat tidak dikenal" : strcmp(p, "not enough memory") ? p : "memori logika habis (maksimum 1 MB)");
    if(ref_galat == LUA_NOREF) return;
    int r = ref_galat;
    ref_galat = LUA_NOREF;
    lua_settop(L, 0);
    lua_rawgeti(L, LUA_REGISTRYINDEX, r);
    sisa = MAKS_LANGKAH;
    if(lua_pcall(L, 0, 0, 0) != LUA_OK) logika_lapor(true, lua_tostring(L, -1) ? lua_tostring(L, -1) : "saat_galat gagal");
    n_antre = 0;
}

static void dorong_angka(lua_State * K, double v)
{
    if(v == floor(v) && fabs(v) < 1e15) lua_pushinteger(K, (lua_Integer)v);
    else lua_pushnumber(K, v);
}

static void panggil(int ref, bool isi, double v)
{
    if(mati) return;
    lua_settop(L, 0);
    lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
    if(isi) dorong_angka(L, v);
    sisa = MAKS_LANGKAH;
    if(lua_pcall(L, isi, 0, 0) != LUA_OK) gagal(L);
}

/* Dipanggil hanya dari luar Lua. */
static void habiskan(void)
{
    int n = 0;
    while(n_antre && !mati) {
        antre_t a = antre[0];
        memmove(antre, antre + 1, --n_antre * sizeof(*antre));
        if(++n > MAKS_BERUNTUN) penuh = true;
        else panggil(dengar[a.ke].ref, dengar[a.ke].saat == UI_SAAT_UBAH, a.v);
        if(penuh && !mati) { lua_settop(L, 0); lua_pushliteral(L, "perubahan saling memicu tanpa henti; periksa fungsi saat()"); gagal(L); }
    }
    penuh = false;
}

static void masuk_antrean(int ke, double v)
{
    if(mati) return;
    for(int i = 0; i < n_antre; i++) if(antre[i].ke == ke && antre[i].v == v) return;
    if(n_antre == MAKS_ANTRE) { penuh = true; return; }
    antre[n_antre].ke = ke;
    antre[n_antre++].v = v;
}

static void selesai_menerima(void)
{
    if(sibuk || !L) return;
    sibuk = true;
    habiskan();
    sibuk = false;
}

/* Nilai widget atau IO berubah lewat hubungan, masukan, atau logika sendiri. */
static void pemantau(lv_obj_t * o, int i)
{
    if(!L || mati) return;
    double v = ui_hub_nilai(o, i);
    for(int k = 0; k < n_dengar; k++) {
        const dengar_t * d = &dengar[k];
        if(o ? d->o != o : d->o || d->io != i) continue;
        if(d->saat == UI_SAAT_UBAH || (!o && d->saat == (v != 0 ? UI_SAAT_TEKAN : UI_SAAT_LEPAS))) masuk_antrean(k, v);
    }
    selesai_menerima();
}

static void peristiwa(lv_event_t * e)
{
    int k = (int)(intptr_t)lv_event_get_user_data(e);
    if(!L || mati || k >= n_dengar) return;
    masuk_antrean(k, dengar[k].saat == UI_SAAT_UBAH ? ui_hub_nilai(dengar[k].o, -1) : 1);
    selesai_menerima();
}

void logika_serial_masuk(int p, const uint8_t * d, size_t n)
{
    if(!L || mati || sibuk || p < 0 || p >= LOGIKA_SERIAL || ref_serial[p] == LUA_NOREF) return;
    sibuk = true;
    lua_settop(L, 0);
    lua_rawgeti(L, LUA_REGISTRYINDEX, ref_serial[p]);
    lua_pushlstring(L, (const char *)d, n);
    sisa = MAKS_LANGKAH;
    if(lua_pcall(L, 1, 0, 0) != LUA_OK) gagal(L);
    habiskan();
    sibuk = false;
}

static void lanjutkan(tugas_t * t)
{
    int n = 0;
    sisa = MAKS_LANGKAH;
    int r = lua_resume(t->co, L, 0, &n);
    if(r == LUA_YIELD) {
        lua_Integer ms = lua_tointeger(t->co, -1);
        lua_pop(t->co, n);
        t->kapan += (uint32_t)ms;
    }
    else if(r == LUA_OK) t->henti = true;
    else gagal(t->co);
}

static void putar(lv_timer_t * p)
{
    (void)p;
    if(!L || mati || sibuk) return;
    sibuk = true;
    for(int i = 0; i < MAKS_TUGAS && !mati; i++) {
        tugas_t * t = &tugas[i];
        uint32_t kini = lv_tick_get();
        if(t->jenis == KOSONG || (int32_t)(kini - t->kapan) < 0) continue;
        if(kini - t->kapan > 1000) t->kapan = kini; /* tertinggal jauh: jangan mengejar */
        sedang = i;
        if(t->jenis == JALUR) lanjutkan(t);
        else {
            if(t->jenis == ULANG) t->kapan += t->periode; else t->henti = true;
            panggil(t->ref, false, 0);
        }
        sedang = -1;
        if(t->henti) lepas_tugas(t);
        habiskan();
    }
    sibuk = false;
}

/* ---------- perintah untuk pengguna ---------- */
static const nama_t * cari(lua_State * K, int i)
{
    const char * s = luaL_checkstring(K, i);
    lua_getfield(K, LUA_REGISTRYINDEX, "nama");
    lua_pushvalue(K, i);
    int k = lua_rawget(K, -2) == LUA_TNUMBER ? (int)lua_tointeger(K, -1) : -1;
    lua_pop(K, 2);
    if(k < 0) luaL_error(K, "tidak ada widget, hardware, atau layar bernama '%s'", s);
    return &nama[k];
}

static const nama_t * cari_widget(lua_State * K, int i)
{
    const nama_t * n = cari(K, i);
    if(!n->o) luaL_error(K, "'%s' adalah hardware, bukan widget", n->nama);
    return n;
}

static double angka(lua_State * K, int i)
{
    double v = lua_isboolean(K, i) ? lua_toboolean(K, i) : luaL_checknumber(K, i);
    if(v != v || fabs(v) > 1e9) luaL_error(K, "nilai di luar batas");
    return v;
}

static int l_nilai(lua_State * K) { const nama_t * n = cari(K, 1); dorong_angka(K, ui_hub_nilai(n->o, n->io)); return 1; }
static int l_nyala(lua_State * K) { const nama_t * n = cari(K, 1); lua_pushboolean(K, ui_hub_nilai(n->o, n->io) != 0); return 1; }

static int l_atur(lua_State * K)
{
    const nama_t * n = cari(K, 1);
    double v = angka(K, 2);
    if(!n->o) {
        uint8_t j = ui_hub_io(n->io)->jenis;
        if(j == UI_IO_IN || j == UI_IO_ADC) return luaL_error(K, "'%s' adalah masukan, tidak bisa diatur", n->nama);
    }
    ui_hub_atur(n->o, n->io, v);
    return 0;
}

static int l_tulis(lua_State * K)
{
    const nama_t * n = cari(K, 1);
    ui_hub_teks(n->o, n->io, luaL_tolstring(K, 2, NULL));
    return 0;
}

static int l_isi_sel(lua_State * K)
{
    const nama_t * n = cari_widget(K, 1);
    int b = (int)angka(K, 2), k = (int)angka(K, 3);
    ui_widget_jenis_t j;
    if(!ui_widget_ada(n->o, &j) || (j != UI_TABEL && j != UI_SIMPANG && j != UI_DENAH)) return luaL_error(K, "'%s' bukan tabel, peta simpang, atau denah", n->nama);
    if(!ui_widget_sel(n->o, b, k, luaL_tolstring(K, 4, NULL))) return luaL_error(K, "sel %d, %d tidak bisa diisi di '%s'", b, k, n->nama);
    return 0;
}

static int l_teks(lua_State * K)
{
    char b[128];
    const char * t = ui_hub_baca_teks(cari_widget(K, 1)->o, b, sizeof(b));
    lua_pushstring(K, t ? t : "");
    return 1;
}

static int l_tampil(lua_State * K)
{
    lv_obj_t * o = cari_widget(K, 1)->o;
    luaL_checkany(K, 2);
    if(lua_toboolean(K, 2)) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    return 0;
}

static int l_warna(lua_State * K)
{
    lv_obj_t * o = cari_widget(K, 1)->o;
    const char * s = luaL_checkstring(K, 2);
    char * akhir;
    unsigned long c = s[0] == '#' && strlen(s) == 7 ? strtoul(s + 1, &akhir, 16) : 0;
    if(s[0] != '#' || strlen(s) != 7 || *akhir) return luaL_error(K, "warna harus seperti '#ff8800'");
    if(lv_obj_check_type(o, &lv_led_class)) lv_led_set_color(o, lv_color_hex(c));
    else if(lv_obj_check_type(o, &lv_label_class)) lv_obj_set_style_text_color(o, lv_color_hex(c), 0);
    else lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    return 0;
}

/* Ganti gaya saat berjalan. Kuncinya sama dengan gaya di designer. */
static const lv_font_t * huruf(int n)
{
    switch(n) {
#if LV_FONT_MONTSERRAT_8
        case 8: return &lv_font_montserrat_8;
#endif
#if LV_FONT_MONTSERRAT_10
        case 10: return &lv_font_montserrat_10;
#endif
#if LV_FONT_MONTSERRAT_12
        case 12: return &lv_font_montserrat_12;
#endif
#if LV_FONT_MONTSERRAT_14
        case 14: return &lv_font_montserrat_14;
#endif
#if LV_FONT_MONTSERRAT_16
        case 16: return &lv_font_montserrat_16;
#endif
#if LV_FONT_MONTSERRAT_18
        case 18: return &lv_font_montserrat_18;
#endif
#if LV_FONT_MONTSERRAT_20
        case 20: return &lv_font_montserrat_20;
#endif
#if LV_FONT_MONTSERRAT_22
        case 22: return &lv_font_montserrat_22;
#endif
#if LV_FONT_MONTSERRAT_24
        case 24: return &lv_font_montserrat_24;
#endif
#if LV_FONT_MONTSERRAT_26
        case 26: return &lv_font_montserrat_26;
#endif
#if LV_FONT_MONTSERRAT_28
        case 28: return &lv_font_montserrat_28;
#endif
#if LV_FONT_MONTSERRAT_30
        case 30: return &lv_font_montserrat_30;
#endif
#if LV_FONT_MONTSERRAT_32
        case 32: return &lv_font_montserrat_32;
#endif
#if LV_FONT_MONTSERRAT_36
        case 36: return &lv_font_montserrat_36;
#endif
#if LV_FONT_MONTSERRAT_40
        case 40: return &lv_font_montserrat_40;
#endif
#if LV_FONT_MONTSERRAT_48
        case 48: return &lv_font_montserrat_48;
#endif
        default: return NULL;
    }
}

static bool isi_warna(lua_State * K, const char * k, lv_color_t * c)
{
    char * akhir = NULL;
    if(lua_getfield(K, 2, k) == LUA_TNIL) { lua_pop(K, 1); return false; }
    const char * s = lua_tostring(K, -1);
    unsigned long v = s && s[0] == '#' && strlen(s) == 7 ? strtoul(s + 1, &akhir, 16) : 0;
    if(!akhir || *akhir) luaL_error(K, "%s harus warna seperti '#ff8800'", k);
    *c = lv_color_hex(v);
    lua_pop(K, 1);
    return true;
}

static bool isi_angka(lua_State * K, const char * k, int * v)
{
    if(lua_getfield(K, 2, k) == LUA_TNIL) { lua_pop(K, 1); return false; }
    if(!lua_isnumber(K, -1)) luaL_error(K, "%s harus angka", k);
    *v = (int)lua_tonumber(K, -1);
    lua_pop(K, 1);
    return true;
}

static int l_gaya(lua_State * K)
{
    static const char * const KUNCI[] = {"bg", "bg2", "gd", "gbr", "opa", "rad", "bw", "bc", "bo", "tc", "font", "ic", "ic2", "kn", "tr", "tro", NULL};
    const lv_style_selector_t ind = LV_PART_INDICATOR;
    lv_obj_t * o = cari_widget(K, 1)->o;
    luaL_checktype(K, 2, LUA_TTABLE);
    for(lua_pushnil(K); lua_next(K, 2); lua_pop(K, 1)) {
        int i = 0;
        const char * s = lua_type(K, -2) == LUA_TSTRING ? lua_tostring(K, -2) : "?";
        while(KUNCI[i] && strcmp(KUNCI[i], s) != 0) i++;
        if(!KUNCI[i]) return luaL_error(K, "gaya '%s' tidak dikenal", s);
    }
    bool slider = lv_obj_check_type(o, &lv_slider_class), bar = lv_obj_check_type(o, &lv_bar_class), arc = lv_obj_check_type(o, &lv_arc_class),
         sakelar = lv_obj_check_type(o, &lv_switch_class), grafik = lv_obj_check_type(o, &lv_chart_class), tambahan = ui_widget_ada(o, NULL);
    lv_color_t c;
    int v;
    if(isi_warna(K, "bg", &c)) {
        /* Warna polos menutupi gradasi dan gambar latar; gbr = true menampilkan gambarnya lagi. */
        lv_obj_set_style_bg_color(o, c, 0);
        lv_obj_set_style_bg_opa(o, 255, 0);
        lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_NONE, 0);
        lv_obj_set_style_bg_img_opa(o, 0, 0);
    }
    if(isi_warna(K, "bg2", &c)) {
        lua_getfield(K, 2, "gd");
        const char * s = lua_tostring(K, -1);
        lv_obj_set_style_bg_grad_color(o, c, 0);
        lv_obj_set_style_bg_grad_dir(o, s && strcmp(s, "hor") == 0 ? LV_GRAD_DIR_HOR : LV_GRAD_DIR_VER, 0);
        lua_pop(K, 1);
    }
    if(lua_getfield(K, 2, "gbr") != LUA_TNIL) lv_obj_set_style_bg_img_opa(o, lua_toboolean(K, -1) ? 255 : 0, 0);
    lua_pop(K, 1);
    if(isi_angka(K, "opa", &v)) lv_obj_set_style_bg_opa(o, v, 0);
    if(isi_angka(K, "rad", &v)) {
        lv_obj_set_style_radius(o, v, 0);
        if(slider || bar || sakelar) lv_obj_set_style_radius(o, v, ind);
    }
    if(isi_angka(K, "bw", &v)) lv_obj_set_style_border_width(o, v, 0);
    if(isi_warna(K, "bc", &c)) lv_obj_set_style_border_color(o, c, 0);
    if(isi_angka(K, "bo", &v)) lv_obj_set_style_border_opa(o, v, 0);
    if(isi_warna(K, "tc", &c)) lv_obj_set_style_text_color(o, c, 0);
    if(isi_angka(K, "font", &v)) {
        const lv_font_t * f = huruf(v);
        if(!f) return luaL_error(K, "font %d tidak tersedia", v);
        lv_obj_set_style_text_font(o, f, 0);
    }
    if(isi_warna(K, "ic", &c)) {
        if(slider || bar) { lv_obj_set_style_bg_color(o, c, ind); lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_NONE, ind); }
        if(slider || arc) lv_obj_set_style_bg_color(o, c, LV_PART_KNOB);
        if(arc) lv_obj_set_style_arc_color(o, c, ind);
        if(tambahan) lv_obj_set_style_bg_color(o, c, ind);
        if(sakelar) lv_obj_set_style_bg_color(o, c, ind | (lv_style_selector_t)LV_STATE_CHECKED);
        lv_chart_series_t * s = grafik ? lv_chart_get_series_next(o, NULL) : NULL;
        if(s) lv_chart_set_series_color(o, s, c);
    }
    if(isi_warna(K, "ic2", &c) && (slider || bar)) {
        lv_obj_set_style_bg_grad_color(o, c, ind);
        lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_HOR, ind);
    }
    if(isi_warna(K, "kn", &c)) lv_obj_set_style_bg_color(o, c, LV_PART_KNOB);
    if(isi_warna(K, "tr", &c)) { if(arc) lv_obj_set_style_arc_color(o, c, 0); else if(grafik || tambahan) lv_obj_set_style_line_color(o, c, 0); }
    if(isi_angka(K, "tro", &v)) { if(arc) lv_obj_set_style_arc_opa(o, v, 0); else if(grafik || tambahan) lv_obj_set_style_line_opa(o, v, 0); }
    ui_widget_segarkan(o);
    return 0;
}

static int l_letak(lua_State * K)
{
    const nama_t * n = cari_widget(K, 1);
    if(!lv_obj_get_parent(n->o)) return luaL_error(K, "'%s' adalah layar, tidak bisa dipindah", n->nama);
    lv_obj_set_pos(n->o, (int)angka(K, 2), (int)angka(K, 3));
    if(!lua_isnoneornil(K, 4)) lv_obj_set_width(n->o, (int)angka(K, 4));
    if(!lua_isnoneornil(K, 5)) lv_obj_set_height(n->o, (int)angka(K, 5));
    return 0;
}

static int l_buka(lua_State * K)
{
    const nama_t * n = cari_widget(K, 1);
    if(lv_obj_get_parent(n->o)) return luaL_error(K, "'%s' bukan layar", n->nama);
    if(lv_scr_act() != n->o) lv_scr_load(n->o);
    return 0;
}

static int l_saat(lua_State * K)
{
    static const char * const SAAT[] = {"ubah", "klik", "tekan", "lepas", NULL};
    static const lv_event_code_t KODE[] = {LV_EVENT_VALUE_CHANGED, LV_EVENT_CLICKED, LV_EVENT_PRESSED, LV_EVENT_RELEASED};
    const nama_t * n = cari(K, 1);
    int s = luaL_checkoption(K, 2, NULL, SAAT);
    luaL_checktype(K, 3, LUA_TFUNCTION);
    if(n_dengar == MAKS_DENGAR) return luaL_error(K, "saat() dipakai lebih dari %d kali", MAKS_DENGAR);
    if(!n->o && s == UI_SAAT_KLIK) return luaL_error(K, "hardware '%s' memakai 'tekan', 'lepas', atau 'ubah'", n->nama);
    lua_settop(K, 3);
    dengar_t * d = &dengar[n_dengar];
    d->o = n->o; d->io = n->io; d->saat = s; d->ref = luaL_ref(K, LUA_REGISTRYINDEX);
    if(n->o) {
        lv_obj_add_event_cb(n->o, peristiwa, KODE[s], (void *)(intptr_t)n_dengar);
        if(s != UI_SAAT_UBAH) lv_obj_add_flag(n->o, LV_OBJ_FLAG_CLICKABLE);
        if(s == UI_SAAT_LEPAS) lv_obj_add_event_cb(n->o, peristiwa, LV_EVENT_PRESS_LOST, (void *)(intptr_t)n_dengar);
    }
    n_dengar++;
    return 0;
}

static int tambah_tugas(lua_State * K, jenis_tugas_t j, lua_Integer ms, int f)
{
    luaL_checktype(K, f, LUA_TFUNCTION);
    int i = 0;
    while(i < MAKS_TUGAS && tugas[i].jenis != KOSONG) i++;
    if(i == MAKS_TUGAS) return luaL_error(K, "tugas lebih dari %d; hentikan yang tidak dipakai dengan henti()", MAKS_TUGAS);
    tugas_t * t = &tugas[i];
    lua_State * co = NULL;
    if(j == JALUR) { co = lua_newthread(K); lua_pushvalue(K, f); lua_xmove(K, co, 1); }
    else lua_pushvalue(K, f);
    t->ref = luaL_ref(K, LUA_REGISTRYINDEX);
    t->co = co;
    t->henti = false;
    t->periode = (uint32_t)ms;
    t->kapan = lv_tick_get() + (uint32_t)ms;
    t->jenis = j;
    lua_pushinteger(K, (lua_Integer)t->seri * MAKS_TUGAS + i);
    return 1;
}

static lua_Integer lama(lua_State * K, int i, int min)
{
    lua_Number v = luaL_checknumber(K, i);
    if(!(v >= min && v <= 86400000.0)) luaL_error(K, "lama waktu harus %d sampai 86400000 ms", min);
    return (lua_Integer)v;
}
static int l_setiap(lua_State * K) { return tambah_tugas(K, ULANG, lama(K, 1, 10), 2); }
static int l_nanti(lua_State * K) { return tambah_tugas(K, SEKALI, lama(K, 1, 0), 2); }
static int l_jalankan(lua_State * K) { return tambah_tugas(K, JALUR, 0, 1); }

static int l_tunggu(lua_State * K)
{
    lua_Integer ms = lama(K, 1, 0);
    if(!lua_isyieldable(K)) return luaL_error(K, "tunggu() hanya bisa dipakai di dalam jalankan()");
    lua_pushinteger(K, ms < 1 ? 1 : ms);
    return lua_yield(K, 1);
}

static int l_henti(lua_State * K)
{
    if(lua_isnoneornil(K, 1)) return 0;
    lua_Integer id = luaL_checkinteger(K, 1);
    int i = (int)(id % MAKS_TUGAS);
    if(id < 0 || tugas[i].jenis == KOSONG || tugas[i].seri != (uint16_t)(id / MAKS_TUGAS)) return 0;
    if(i == sedang) tugas[i].henti = true; /* sedang berjalan: dilepas sesudahnya */
    else lepas_tugas(&tugas[i]);
    return 0;
}

static int l_waktu(lua_State * K) { lua_pushinteger(K, lv_tick_get() - awal); return 1; }

/* Nilai yang tetap ada setelah alat dimatikan. */
static const char * nama_simpan(lua_State * K)
{
    size_t n;
    const char * s = luaL_checklstring(K, 1, &n);
    if(n < 1 || n > 15 || strlen(s) != n) luaL_error(K, "nama simpanan harus 1 sampai 15 huruf");
    return s;
}
static int l_simpan(lua_State * K)
{
    const char * s = nama_simpan(K);
    double v = angka(K, 2), lama;
    if(logika_ingat(s, &lama) && lama == v) return 0; /* flash tidak ditulis percuma */
    if(!logika_simpan(s, v)) return luaL_error(K, "'%s' tidak bisa disimpan", s);
    return 0;
}
static int l_ingat(lua_State * K)
{
    double v;
    const char * s = nama_simpan(K);
    if(logika_ingat(s, &v)) dorong_angka(K, v);
    else { lua_settop(K, 2); }
    return 1;
}

/* Byte mentah lewat serial, untuk protokol buatan sendiri. */
static int nomor_serial(lua_State * K)
{
    lua_Integer p = luaL_checkinteger(K, 1);
    if(p < 0 || p >= LOGIKA_SERIAL) luaL_error(K, "nomor serial harus 0 (USB) atau 1 (pin)");
    return (int)p;
}
static int l_serial_buka(lua_State * K)
{
    int p = nomor_serial(K);
    luaL_checktype(K, 2, LUA_TFUNCTION);
    lua_Integer baud = luaL_optinteger(K, 3, 115200), rx = luaL_optinteger(K, 4, -1), tx = luaL_optinteger(K, 5, -1);
    if(baud < 300 || baud > 2000000) return luaL_error(K, "kecepatan serial harus 300 sampai 2000000");
    if(p && (rx < 0 || rx > 48 || tx < 0 || tx > 48)) return luaL_error(K, "serial 1 perlu nomor pin terima dan pin kirim");
    if(!logika_serial_buka(p, (int)baud, (int)rx, (int)tx)) return luaL_error(K, "serial %d tidak bisa dibuka; periksa pinnya", p);
    lua_settop(K, 2);
    luaL_unref(K, LUA_REGISTRYINDEX, ref_serial[p]);
    ref_serial[p] = luaL_ref(K, LUA_REGISTRYINDEX);
    return 0;
}
static int l_serial_kirim(lua_State * K)
{
    size_t n;
    int p = nomor_serial(K);
    const char * s = luaL_checklstring(K, 2, &n);
    if(ref_serial[p] == LUA_NOREF) return luaL_error(K, "serial %d belum dibuka dengan serial_buka()", p);
    if(n > 1024) return luaL_error(K, "sekali kirim paling banyak 1024 byte");
    logika_serial_kirim(p, (const uint8_t *)s, n);
    return 0;
}
/* Isi hardware serial seolah nilainya datang dari luar; tidak dikirim keluar. */
static int l_terima(lua_State * K)
{
    const nama_t * n = cari(K, 1);
    if(n->o || ui_hub_io(n->io)->jenis != UI_IO_SER) return luaL_error(K, "'%s' bukan hardware serial", n->nama);
    ui_hub_masuk(n->io, angka(K, 2));
    return 0;
}

static int l_catat(lua_State * K)
{
    int n = lua_gettop(K);
    uint32_t d = lv_tick_get() / 1000;
    if(d != detik_catat) { detik_catat = d; n_catat = 0; }
    if(++n_catat > MAKS_CATAT) { if(n_catat == MAKS_CATAT + 1) logika_lapor(false, "(catatan terlalu banyak, sebagian dilewati)"); return 0; }
    luaL_Buffer b;
    luaL_buffinit(K, &b);
    for(int i = 1; i <= n; i++) {
        if(i > 1) luaL_addchar(&b, ' ');
        luaL_tolstring(K, i, NULL);
        luaL_addvalue(&b);
    }
    luaL_pushresult(&b);
    logika_lapor(false, lua_tostring(K, -1));
    return 0;
}

static int l_saat_galat(lua_State * K)
{
    luaL_checktype(K, 1, LUA_TFUNCTION);
    lua_settop(K, 1);
    luaL_unref(K, LUA_REGISTRYINDEX, ref_galat);
    ref_galat = luaL_ref(K, LUA_REGISTRYINDEX);
    return 0;
}

/* Salah ketik nama variabel langsung ketahuan, bukan diam-diam menjadi nil. */
static int l_tak_dikenal(lua_State * K)
{
    /* Variabel gaya C yang memang sedang berisi NULL. */
    lua_pushliteral(K, "_C");
    if(lua_rawget(K, 1) == LUA_TTABLE) {
        lua_getfield(K, -1, "ada");
        lua_pushvalue(K, 2);
        if(lua_rawget(K, -2) != LUA_TNIL) return 0;
    }
    return luaL_error(K, "'%s' belum dibuat", luaL_tolstring(K, 2, NULL));
}

static int siapkan(lua_State * K)
{
    static const luaL_Reg PERINTAH[] = {
        {"nilai", l_nilai}, {"nyala", l_nyala}, {"atur", l_atur}, {"tulis", l_tulis}, {"teks", l_teks}, {"tampil", l_tampil},
        {"isi_sel", l_isi_sel}, {"warna", l_warna}, {"gaya", l_gaya}, {"letak", l_letak}, {"buka", l_buka}, {"saat", l_saat}, {"setiap", l_setiap}, {"nanti", l_nanti}, {"jalankan", l_jalankan},
        {"tunggu", l_tunggu}, {"henti", l_henti}, {"waktu", l_waktu}, {"simpan", l_simpan}, {"ingat", l_ingat}, {"serial_buka", l_serial_buka}, {"serial_kirim", l_serial_kirim}, {"terima", l_terima},
        {"catat", l_catat}, {"print", l_catat}, {"saat_galat", l_saat_galat}, {NULL, NULL}};
    /* pcall ikut dibuang: ia bisa menelan batas waktu dan menyembunyikan galat. */
    static const char * const BUANG[] = {"dofile", "loadfile", "load", "pcall", "xpcall", "collectgarbage"};
    luaL_requiref(K, LUA_GNAME, luaopen_base, 1);
    luaL_requiref(K, LUA_TABLIBNAME, luaopen_table, 1);
    luaL_requiref(K, LUA_STRLIBNAME, luaopen_string, 1);
    luaL_requiref(K, LUA_MATHLIBNAME, luaopen_math, 1);
    lua_settop(K, 0);
    lua_pushglobaltable(K);
    for(size_t i = 0; i < sizeof(BUANG) / sizeof(BUANG[0]); i++) { lua_pushnil(K); lua_setfield(K, 1, BUANG[i]); }
    luaL_setfuncs(K, PERINTAH, 0);
    lua_createtable(K, 0, 1);
    lua_pushcfunction(K, l_tak_dikenal);
    lua_setfield(K, -2, "__index");
    lua_setmetatable(K, 1);
    lua_createtable(K, 0, n_nama);
    for(int i = 0; i < n_nama; i++) { lua_pushinteger(K, i); lua_setfield(K, -2, nama[i].nama); }
    lua_setfield(K, LUA_REGISTRYINDEX, "nama");
    return 0;
}

#include "gaya_c.h"

static bool gaya_c(const char * n) { size_t k = strlen(n); return k > 2 && n[k - 2] == '.' && (n[k - 1] | 32) == 'c'; }

static int muat(lua_State * K, const char * n, const char * isi)
{
    char b[64], * c = NULL;
    snprintf(b, sizeof(b), "@%s", n);
    if(gaya_c(n)) {
        char g[200];
        c = gaya_c_ke_lua(n, isi, g, sizeof(g));
        if(!c) { lua_pushstring(K, g); return LUA_ERRSYNTAX; }
        isi = c;
    }
    int r = luaL_loadbufferx(K, isi, strlen(isi), b, "t");
    free(c);
    return r;
}

static int siapkan_c(lua_State * K)
{
    if(luaL_loadbufferx(K, GAYA_C_LUA, sizeof(GAYA_C_LUA) - 1, "=gaya_c", "t") != LUA_OK) return lua_error(K);
    lua_pushcfunction(K, l_salah);
    lua_call(K, 1, 0);
    return 0;
}

/* ---------- API ---------- */
static char * salin(const char * s)
{
    size_t n = strlen(s) + 1;
    char * b = logika_realloc(NULL, n);
    if(b) memcpy(b, s, n);
    return b;
}

void logika_lepas(void)
{
    ui_hub_pemantau = NULL;
    lua_State * K = L;
    L = NULL;
    if(K) lua_close(K);
    for(int i = 0; i < n_nama; i++) free(nama[i].nama);
    for(int i = 0; i < n_berkas; i++) { free(berkas[i].nama); free(berkas[i].isi); }
    free(nama); free(berkas);
    nama = NULL; berkas = NULL;
    n_nama = n_berkas = n_dengar = n_antre = 0;
    memset(tugas, 0, sizeof(tugas));
    sedang = -1;
    sibuk = mati = penuh = false;
}

void logika_nama(const char * n, lv_obj_t * o, int io)
{
    nama_t * b = realloc(nama, (n_nama + 1) * sizeof(*b));
    if(b) nama = b;
    char * s = b ? salin(n) : NULL;
    if(!s) return;
    nama[n_nama].nama = s; nama[n_nama].o = o; nama[n_nama++].io = io;
}

void logika_berkas(const char * n, const char * isi)
{
    berkas_t * b = realloc(berkas, (n_berkas + 1) * sizeof(*b));
    if(b) berkas = b;
    char * s = b ? salin(n) : NULL, * t = s ? salin(isi) : NULL;
    if(!t) { free(s); return; }
    berkas[n_berkas].nama = s; berkas[n_berkas++].isi = t;
}

void logika_mulai(void)
{
    if(!n_berkas || L) return;
    terpakai = 0;
    L = lua_newstate(alokasi, &terpakai);
    if(!L) { logika_lapor(true, "memori habis"); return; }
    awal = lv_tick_get();
    detik_catat = 0; n_catat = 0;
    ref_galat = LUA_NOREF;
    for(int i = 0; i < LOGIKA_SERIAL; i++) ref_serial[i] = LUA_NOREF;
    sibuk = true;
    sisa = MAKS_LANGKAH;
    lua_sethook(L, hook, LUA_MASKCOUNT, LANGKAH);
    lua_pushcfunction(L, siapkan);
    if(lua_pcall(L, 0, 0, 0) != LUA_OK) gagal(L);
    bool ada_c = false;
    for(int i = 0; i < n_berkas; i++) ada_c = ada_c || gaya_c(berkas[i].nama);
    if(ada_c && !mati) { lua_settop(L, 0); lua_pushcfunction(L, siapkan_c); if(lua_pcall(L, 0, 0, 0) != LUA_OK) gagal(L); }
    ui_hub_pemantau = pemantau;
    for(int i = 0; i < n_berkas && !mati; i++) {
        sisa = MAKS_LANGKAH;
        lua_settop(L, 0);
        if(muat(L, berkas[i].nama, berkas[i].isi) != LUA_OK || lua_pcall(L, 0, 0, 0) != LUA_OK) gagal(L);
    }
    habiskan();
    sibuk = false;
    for(int i = 0; i < n_berkas; i++) { free(berkas[i].isi); berkas[i].isi = NULL; }
    if(!pewaktu) pewaktu = lv_timer_create(putar, 5, NULL);
}

bool logika_jalan(void) { return L && !mati; }

const char * logika_periksa(const char * n, const char * isi)
{
    static char b[256];
    size_t pakai = 0;
    lua_State * K = lua_newstate(alokasi, &pakai);
    if(!K) return "memori habis";
    int r = muat(K, n, isi);
    if(r != LUA_OK) snprintf(b, sizeof(b), "%s", lua_tostring(K, -1) ? lua_tostring(K, -1) : "tidak terbaca");
    lua_close(K);
    return r == LUA_OK ? NULL : b;
}
