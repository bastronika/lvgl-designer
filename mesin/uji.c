/* Render setiap layar lewat ui.c dan lewat mesin, bandingkan pikselnya, lalu
 * bandingkan perpindahan layar tiap event. Dijalankan uji.py di node. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl.h"
#include "ui.h"
#include "mesin.h"
#include "ui_hubungan.h"
#include "ui_efek.h"
#include "ui_widget.h"
#include "logika.h"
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

/* Catatan tulisan ke hardware: [0] mesin, [1] ui.c. */
static char catat[2][200000];
static size_t n_catat[2];
static void tulis(int c, int i, double v, const char * t)
{
    n_catat[c] += snprintf(catat[c] + n_catat[c], sizeof(catat[c]) - n_catat[c], "%d=%g%s;", i, v, t ? t : "");
    if(n_catat[c] > sizeof(catat[c]) - 300) n_catat[c] = 0;
}
void ui_io_tulis(int i, const ui_io_t * io, double v, const char * t) { (void)io; tulis(0, i, v, t); }
void ui_io_tulis_c(int i, const ui_io_t * io, double v, const char * t) { (void)io; tulis(1, i, v, t); }
void ui_hub_masuk_c(int i, double v);

static int samakan(const char * apa)
{
    static lv_obj_t ** const L[] = LAYAR_C;
    if(strcmp(catat[0], catat[1])) { printf("  %s: tulisan hardware beda\n   mesin %.200s\n   ui.c  %.200s\n", apa, catat[0], catat[1]); gagal++; return 0; }
    n_catat[0] = n_catat[1] = 0; catat[0][0] = catat[1][0] = 0;
    for(int i = 0; i < N_LAYAR; i++) {
        gambar_layar(*L[i]); memcpy(a, fb, sizeof(fb));
        gambar_layar(mesin_layar(i));
        for(int k = 0; k < LEBAR * TINGGI; k++) if((a[k] ^ fb[k]) & 0xffffff) { printf("  %s: layar %d beda di (%d,%d)\n", apa, i, k % LEBAR, k / LEBAR); gagal++; return 0; }
    }
    return 1;
}

/* Gerakkan tiap widget bernilai di kedua sisi dengan cara yang sama. */
static int n_gerak;
bool ui_widget_atur_c(lv_obj_t * o, double v);
static void gerak(lv_obj_t * x, lv_obj_t * y, int v)
{
    lv_obj_t * o[2] = {y, x};
    int kena = 1;
    for(int c = 0; c < 2; c++) {
        lv_obj_t * p = o[c];
        if(c ? ui_widget_atur_c(p, v % 9) : ui_widget_atur(p, v % 9)) { }
        else if(lv_obj_check_type(p, &lv_slider_class)) lv_slider_set_value(p, v, LV_ANIM_OFF);
        else if(lv_obj_check_type(p, &lv_arc_class)) lv_arc_set_value(p, v);
        else if(lv_obj_check_type(p, &lv_dropdown_class)) lv_dropdown_set_selected(p, v % 3);
        else if(lv_obj_check_type(p, &lv_roller_class)) lv_roller_set_selected(p, v % 3, LV_ANIM_OFF);
        else if(lv_obj_check_type(p, &lv_switch_class) || lv_obj_check_type(p, &lv_checkbox_class)) {
            if(v & 1) lv_obj_add_state(p, LV_STATE_CHECKED); else lv_obj_clear_state(p, LV_STATE_CHECKED); }
        else { kena = 0; break; }
        kirim(p, LV_EVENT_VALUE_CHANGED);
    }
    if(kena) n_gerak++;
    for(uint32_t i = 0; i < lv_obj_get_child_cnt(x) && i < lv_obj_get_child_cnt(y); i++) gerak(lv_obj_get_child(x, i), lv_obj_get_child(y, i), v * 7 % 101);
}

static void tekan(lv_obj_t * o)
{
    lv_obj_add_state(o, LV_STATE_PRESSED);
    for(uint32_t i = 0; i < lv_obj_get_child_cnt(o); i++) tekan(lv_obj_get_child(o, i));
}

/* Animasi: hasil pada waktu tertentu sudah diketahui. */
extern bool ui_efek_diam_c;
const ui_efek_t * ui_efek_ambil_c(int i);
static void samakan_efek(void)
{
    for(int i = 0;; i++) {
        const ui_efek_t * x = ui_efek_ambil(i), * y = ui_efek_ambil_c(i);
        if(!x && !y) { printf("  %d animasi\n", i); return; }
        if(!x || !y || x->masuk != y->masuk || x->gerak != y->gerak || x->tekan != y->tekan || x->hias != y->hias || x->isi != y->isi || x->tunda != y->tunda
           || x->tempo != y->tempo || x->jumlah != y->jumlah || x->warna != y->warna) { printf("  animasi %d beda\n", i); gagal++; return; }
    }
}
#define OPA(i) lv_obj_get_style_opa(lv_obj_get_child(mesin_layar(0), i), LV_PART_MAIN)
#define GY(i) lv_obj_get_style_translate_y(lv_obj_get_child(mesin_layar(0), i), LV_PART_MAIN)
#define ANAK(i) lv_obj_get_child(mesin_layar(0), i)
static void pasti(bool ya, const char * apa) { if(!ya) { printf("  animasi: %s\n", apa); gagal++; } }
static void uji_efek(void)
{
#define E(t, p, s) "{\"type\":\"" t "\",\"id\":\"\",\"w\":80,\"h\":20,\"p\":{" p "},\"s\":{" s "}}"
    static const char J[] = "{\"w\":480,\"h\":320,\"screens\":[{\"id\":\"s1\",\"kids\":["
        E("obj", "\"pad\":0", "\"an\":\"naik\",\"and\":200,\"opv\":200") "," E("bar", "\"val\":80,\"min\":0,\"max\":100", "\"ni\":\"isi\"") ","
        E("label", "\"text\":\"26\302\260C ok\"", "\"kt\":\"ketik\"") "," E("btn", "\"text\":\"x\"", "\"tk\":\"riak\",\"gl\":\"apung\",\"gt\":1000") ","
        E("slider", "\"val\":50,\"min\":0,\"max\":100", "\"ni\":\"isi\"") "," E("btn", "\"text\":\"y\"", "\"tk\":\"getar\",\"gl\":\"denyut\"")
        "," E("kb", "", "") "]},{\"id\":\"s2\",\"gim\":\"salju\",\"gimn\":20,\"kids\":[]}]}";
    ui_efek_diam = false;
    const char * g = mesin_muat(J, NULL, 0);
    if(g) { printf("  animasi ditolak: %s\n", g); gagal++; return; }
    pasti(OPA(0) == 0 && GY(0) == 40 && lv_bar_get_value(ANAK(1)) == 0 && !lv_label_get_text(ANAK(2))[0], "keadaan awal");
    lv_obj_update_layout(mesin_layar(0)); pasti(lv_obj_get_x(ANAK(6)) == 0 && lv_obj_get_y(ANAK(6)) == 0, "keyboard di posisi yang diminta");
    maju(160); pasti(OPA(0) == 0, "tunda dihormati");
    maju(240); pasti(OPA(0) > 0 && OPA(0) < 200 && lv_bar_get_value(ANAK(1)) > 0 && lv_bar_get_value(ANAK(1)) < 80, "sedang berjalan");
    lv_slider_set_value(ANAK(4), 7, LV_ANIM_OFF);
    int32_t a = GY(3); maju(260); pasti(GY(3) != a, "mengapung");
    maju(1200);
    pasti(OPA(0) == 200 && GY(0) == 0 && lv_bar_get_value(ANAK(1)) == 80 && !strcmp(lv_label_get_text(ANAK(2)), "26\302\260C ok"), "keadaan akhir");
    pasti(lv_slider_get_value(ANAK(4)) == 7, "nilai yang diubah di tengah jalan tidak ditimpa");
    kirim(ANAK(3), LV_EVENT_PRESSED); maju(100); pasti(lv_obj_get_style_outline_opa(ANAK(3), LV_PART_MAIN) > 0, "riak");
    kirim(ANAK(5), LV_EVENT_CLICKED); maju(60); pasti(lv_obj_get_style_translate_x(ANAK(5), LV_PART_MAIN) != 0, "getar");
    maju(600); pasti(lv_obj_get_style_outline_opa(ANAK(3), LV_PART_MAIN) == 0 && lv_obj_get_style_translate_x(ANAK(5), LV_PART_MAIN) == 0, "riak dan getar selesai");
    lv_scr_load_anim(mesin_layar(1), LV_SCR_LOAD_ANIM_MOVE_LEFT, 300, 0, false); maju(500);
    a = GY(3); maju(300); pasti(GY(3) == a && a == 0, "diam saat layar tidak tampil");
    lv_obj_t * p = lv_obj_get_child(mesin_layar(1), 3); int32_t y = lv_obj_get_style_y(p, LV_PART_MAIN); maju(600);
    pasti(lv_obj_get_child_cnt(mesin_layar(1)) == 20 && lv_obj_get_style_y(p, LV_PART_MAIN) != y, "salju bergerak");
    lv_scr_load(mesin_layar(0)); pasti(OPA(0) == 0 && lv_bar_get_value(ANAK(1)) == 0, "diputar lagi saat dibuka");
    maju(100); lv_scr_load(mesin_layar(1)); maju(60);
    pasti(OPA(0) == 200 && lv_bar_get_value(ANAK(1)) == 80 && !strcmp(lv_label_get_text(ANAK(2)), "26\302\260C ok"), "tuntas saat ditinggal di tengah jalan");
    for(int i = 0; i < 12; i++) { if(mesin_muat(J, NULL, 0)) gagal++; maju(i * 40); }
    lv_obj_del(ANAK(3)); maju(300); /* widget dihapus kode lain saat animasinya berjalan */
    if(mesin_muat(J, NULL, 0)) gagal++;
    ui_efek_diam = true;
}

/* Logika: hasil pada waktu tertentu sudah diketahui. */
static char lapor[512];
static int n_galat;
void logika_lapor(bool galat, const char * t) { if(galat) n_galat++; snprintf(lapor, sizeof(lapor), "%s", t); }

static const char * ujung = "lua";
static const char * lua_coba(const char * isi, const char * isi2)
{
    static char j[6000], a[2500], b[2500];
    for(int k = 0; k < 2; k++) {
        char * p = k ? b : a;
        for(const char * s = k ? isi2 : isi; *s; s++) { if(*s == '\n') { *p++ = '\\'; *p++ = 'n'; } else { if(*s == '"' || *s == '\\') *p++ = '\\'; *p++ = *s; } }
        *p = 0;
    }
    snprintf(j, sizeof(j), "{\"w\":480,\"h\":320,\"screens\":[{\"id\":\"s1\",\"name\":\"Satu\",\"kids\":[%s,%s,%s,%s]},{\"id\":\"s2\",\"name\":\"Dua\",\"kids\":[]}],"
             "\"io\":[{\"id\":\"i1\",\"name\":\"mode\",\"t\":\"ser\",\"min\":0,\"max\":9},{\"id\":\"i2\",\"name\":\"pintu\",\"t\":\"in\",\"pin\":1}],"
             "\"hub\":[{\"id\":\"h1\",\"dari\":\"i1\",\"ev\":\"ubah\",\"ke\":\"t\",\"aksi\":\"teks\",\"fmt\":\"m{}\"}],\"logika\":[{\"nama\":\"a.%s\",\"isi\":\"%s\"},{\"nama\":\"b.lua\",\"isi\":\"%s\"}]}",
             "{\"type\":\"label\",\"id\":\"t\",\"name\":\"T\",\"p\":{\"text\":\"-\"}}", "{\"type\":\"led\",\"id\":\"l\",\"name\":\"Lampu\",\"w\":20,\"h\":20,\"p\":{\"color\":\"#ff0000\",\"on\":false}}",
             "{\"type\":\"btn\",\"id\":\"b\",\"name\":\"Tombol\",\"w\":80,\"h\":30,\"p\":{\"text\":\"x\"}}", "{\"type\":\"slider\",\"id\":\"g\",\"name\":\"Geser\",\"w\":80,\"h\":10,\"p\":{\"val\":10,\"min\":0,\"max\":100}}", ujung, a, b);
    lapor[0] = 0; n_galat = 0;
    const char * g = mesin_muat(j, NULL, 0);
    return g ? g : lapor;
}
#define TEKS_T lv_label_get_text(ANAK(0))
#define NYALA (lv_led_get_brightness(ANAK(1)) > 127)
static void galat_lua(const char * isi, const char * cari)
{
    lua_coba(isi, "");
    maju(100);
    if(!n_galat || !strstr(lapor, cari) || logika_jalan()) { printf("  logika: '%s' seharusnya gagal dengan '%s', hasil '%s'\n", isi, cari, lapor); gagal++; }
}
static void uji_logika(void)
{
    /* urutan bertahap, berkas saling memakai, dan hubungan ikut berjalan */
    lua_coba("function maju(n) atur('mode', n); atur('Lampu', n == 2) end\nlangkah = {1000, 500}",
             "jalankan(function() while true do for i, ms in ipairs(langkah) do maju(i); tunggu(ms) end end end)\nsaat('Tombol', 'klik', function() tulis('T', 'klik ' .. nilai('mode')) end)\nsaat('Geser', 'ubah', function(v) if v > 50 then buka('Dua') end end)");
    maju(40); pasti(!strcmp(TEKS_T, "m1") && !NYALA, "logika: langkah pertama");
    maju(900); pasti(!strcmp(TEKS_T, "m1"), "logika: menunggu");
    maju(100); pasti(!strcmp(TEKS_T, "m2") && NYALA, "logika: langkah kedua");
    kirim(ANAK(2), LV_EVENT_CLICKED); pasti(!strcmp(TEKS_T, "klik 2"), "logika: klik");
    maju(60000 - 1040); pasti(!strcmp(TEKS_T, "m1"), "logika: tidak bergeser setelah semenit");
    lv_slider_set_value(ANAK(3), 80, LV_ANIM_OFF); kirim(ANAK(3), LV_EVENT_VALUE_CHANGED);
    pasti(lv_scr_act() == mesin_layar(1) && logika_jalan() && !n_galat, "logika: buka layar");
    /* pewaktu, henti, masukan, dan rantai perubahan */
    lua_coba("n = 0\nid = setiap(100, function() n = n + 1; tulis('T', n); if n == 3 then henti(id) end end)\nnanti(1000, function() atur('Geser', 77) end)",
             "saat('pintu', 'tekan', function() atur('Lampu', true) end)\nsaat('pintu', 'lepas', function() atur('Lampu', false) end)\nsaat('Geser', 'ubah', function(v) atur('mode', v) end)\nsaat('mode', 'ubah', function(v) catat('mode', v, nyala('Lampu'), teks('Tombol')) end)");
    maju(900); pasti(!strcmp(TEKS_T, "3"), "logika: setiap dan henti");
    ui_hub_masuk(1, 0); ui_hub_masuk(1, 1); pasti(NYALA, "logika: masukan ditekan");
    maju(200); pasti(!strcmp(lapor, "mode 77 true x"), "logika: rantai perubahan");
    ui_hub_masuk(1, 0); pasti(!NYALA, "logika: masukan dilepas");
    pasti(!n_galat, lapor);
    /* galat berhenti total dan memanggil saat_galat */
    lua_coba("saat_galat(function() atur('Lampu', true) end)\nsetiap(100, function() tulis('T', waktu()) end)", "nanti(250, function()\n  atur('Tidak', 1)\nend)");
    maju(400); pasti(NYALA && n_galat == 1 && !logika_jalan() && strstr(lapor, "b.lua:2:") && strstr(lapor, "'Tidak'"), lapor);
    char t[32]; snprintf(t, sizeof(t), "%s", TEKS_T); maju(400); pasti(!strcmp(t, TEKS_T), "logika: berhenti setelah galat");
    galat_lua("x = ", "a.lua:1:"); galat_lua("while true do end", "terlalu lama"); galat_lua("jalankan(function() while true do end end)", "terlalu lama");
    galat_lua("catat(salahketik)", "'salahketik' belum dibuat"); galat_lua("tunggu(5)", "jalankan("); galat_lua("atur('pintu', 1)", "masukan");
    galat_lua("t = {} for i = 1, 1e9 do t[i] = ('x'):rep(1000) .. i end", "memori"); galat_lua("os.exit()", "'os'"); galat_lua("saat('mode', 'ubah', function(v) atur('mode', v + 1) end) atur('mode', 1)", "saling memicu");
    galat_lua("function f() return f() + 1 end f()", "overflow"); galat_lua("for i = 1, 99 do setiap(10, function() end) end", "tugas"); galat_lua("atur('Lampu', 0/0)", "batas");
    pasti(!logika_periksa("c.lua", "local a = 1") && logika_periksa("c.lua", "if a the") && strstr(logika_periksa("c.lua", "if a the"), "c.lua:1:"), "logika: periksa");
    for(int i = 0; i < 30; i++) { lua_coba("jalankan(function() while true do tunggu(7) end end) setiap(10, function() tulis('T', teks('T')) end)", "henti(jalankan(function() end))"); maju(60); if(n_galat) { gagal++; break; } }
    lua_coba("", ""); pasti(!n_galat, "logika: berkas kosong");
    /* gaya C, berbagi fungsi dan variabel dengan berkas Lua */
    ujung = "c";
    lua_coba("struct Fase { String nama; int lama; };\nFase FASE[] = {{\"satu\", 1000}, {\"dua\", 500}};\nint ke = 0;\nvoid warnai(int n) { gaya(\"T\", {.tc = \"#ff0000\", .font = 14}); atur(\"mode\", n); atur(\"Lampu\", n == 2); }\n"
             "void naik(float v) { if (v > 50) buka(\"Dua\"); }\nvoid setup() { saat(\"Tombol\", \"klik\", []() { tulis(\"T\", \"klik \" + String(nilai(\"mode\"))); }); saat(\"Geser\", \"ubah\", naik); }\n"
             "void loop() { warnai(ke + 1); tunggu(FASE[ke].lama); ke = (ke + 1) % panjang(FASE); }", "nanti(1200, function() catat(ke, FASE[ke].nama) end)");
    maju(40); pasti(!strcmp(TEKS_T, "m1") && !NYALA, "gaya C: langkah pertama");
    maju(1000); pasti(!strcmp(TEKS_T, "m2") && NYALA, "gaya C: langkah kedua");
    kirim(ANAK(2), LV_EVENT_CLICKED); pasti(!strcmp(TEKS_T, "klik 2"), "gaya C: klik");
    maju(300); pasti(!strcmp(lapor, "1 dua"), lapor);
    lv_slider_set_value(ANAK(3), 80, LV_ANIM_OFF); kirim(ANAK(3), LV_EVENT_VALUE_CHANGED);
    pasti(lv_scr_act() == mesin_layar(1) && logika_jalan() && !n_galat, "gaya C: buka layar");
    galat_lua("int a = 1\nint b;", "a.c:1:"); galat_lua("int a[2];\natur(\"mode\", a[2]);", "a.c:2:"); galat_lua("void setup() {\n  while (true) { }\n}", "terlalu lama");
    ujung = "lua";
    lua_coba("", "");
}

/* Perilaku hubungan dengan hasil yang sudah diketahui. */
static lv_obj_t * W(int i) { return lv_obj_get_child(mesin_layar(0), i); }
static void harus(bool ya, const char * apa) { if(!ya) { printf("  hubungan: %s\n", apa); gagal++; } }
static void geser(int i, int v) { lv_slider_set_value(W(i), v, LV_ANIM_OFF); kirim(W(i), LV_EVENT_VALUE_CHANGED); }
#define TEKS(i, t) (strcmp(lv_label_get_text(W(i)), t) == 0)
static void uji_hubungan(void)
{
#define G(t, id, p) "{\"type\":\"" t "\",\"id\":\"" id "\",\"w\":80,\"h\":20,\"p\":{" p "}},"
#define H(dari, ev, ke, aksi, lain) "{\"dari\":\"" dari "\",\"ev\":\"" ev "\",\"ke\":\"" ke "\",\"aksi\":\"" aksi "\"" lain "},"
    static const char J[] = "{\"w\":480,\"h\":320,\"screens\":[{\"id\":\"s1\",\"kids\":["
        G("slider", "a", "\"val\":40,\"min\":0,\"max\":100") G("slider", "b", "\"val\":0,\"min\":0,\"max\":200") G("label", "c", "\"text\":\"x\"")
        G("btn", "d", "\"text\":\"d\"") G("led", "e", "\"color\":\"#ff0000\",\"on\":false") G("label", "f", "\"text\":\"\"") G("btn", "g", "\"text\":\"g\"")
        "{\"type\":\"obj\",\"id\":\"z\",\"w\":9,\"h\":9}]},{\"id\":\"s2\",\"kids\":[]}],"
        "\"io\":[{\"id\":\"r\",\"name\":\"Relay\",\"t\":\"out\",\"pin\":10},{\"id\":\"p\",\"name\":\"Kipas\",\"t\":\"pwm\",\"pin\":11},"
        "{\"id\":\"n\",\"name\":\"suhu\",\"t\":\"adc\",\"pin\":12,\"min\":0,\"max\":50},{\"id\":\"t\",\"name\":\"Tombol\",\"t\":\"in\",\"pin\":13}],\"hub\":["
        H("a", "ubah", "b", "nilai", ",\"sk\":true") H("b", "ubah", "a", "nilai", ",\"sk\":true") H("b", "ubah", "c", "teks", ",\"fmt\":\"B {}%\"") H("a", "ubah", "p", "nilai", ",\"sk\":true")
        H("d", "klik", "r", "tukar", "") H("r", "ubah", "e", "ikut", "") H("n", "ubah", "f", "teks", ",\"fmt\":\"{} C\",\"des\":1") H("n", "ubah", "r", "nyalakan", ",\"op\":\">\",\"amb\":30")
        H("g", "klik", "a", "tambah", ",\"val\":-15") H("t", "tekan", "s2", "layar", "") H("n", "ubah", "z", "tampil", ",\"op\":\"<\",\"amb\":10")
        "{\"dari\":\"a\",\"ev\":\"ubah\",\"ke\":\"hilang\",\"aksi\":\"nilai\"}]}";
    n_catat[0] = 0; catat[0][0] = 0;
    const char * g = mesin_muat(J, NULL, 0);
    if(g) { printf("  hubungan ditolak: %s\n", g); gagal++; return; }
    harus(lv_slider_get_value(W(1)) == 80 && TEKS(2, "B 80%"), "awal: slider b dan label mengikuti slider a");
    harus(strstr(catat[0], "1=40;") != NULL, "awal: PWM 40%");
    geser(0, 75); harus(lv_slider_get_value(W(1)) == 150 && TEKS(2, "B 150%"), "a ke b ke label");
    geser(1, 20); harus(lv_slider_get_value(W(0)) == 10 && strstr(catat[0], "1=10;"), "b ke a ke PWM");
    kirim(W(3), LV_EVENT_CLICKED); harus(lv_led_get_brightness(W(4)) > 127 && strstr(catat[0], "0=1;"), "klik menyalakan relay dan LED");
    kirim(W(3), LV_EVENT_CLICKED); harus(lv_led_get_brightness(W(4)) < 128, "klik kedua mematikan");
    ui_hub_masuk(2, 5); harus(TEKS(5, "5.0 C") && !lv_obj_has_flag(W(7), LV_OBJ_FLAG_HIDDEN), "analog 5");
    ui_hub_masuk(2, 25.26); harus(TEKS(5, "25.3 C") && lv_obj_has_flag(W(7), LV_OBJ_FLAG_HIDDEN) && lv_led_get_brightness(W(4)) < 128, "analog 25,26");
    ui_hub_masuk(2, 31); harus(lv_led_get_brightness(W(4)) > 127, "syarat >30 menyalakan relay");
    kirim(W(3), LV_EVENT_CLICKED); ui_hub_masuk(2, 32); harus(lv_led_get_brightness(W(4)) < 128, "syarat yang tetap terpenuhi tidak menyala lagi");
    ui_hub_masuk(2, 20); ui_hub_masuk(2, 40); harus(lv_led_get_brightness(W(4)) > 127, "syarat terpenuhi lagi");
    ui_hub_masuk(2, -0.04); harus(TEKS(5, "0.0 C"), "nol negatif");
    geser(0, 20); kirim(W(6), LV_EVENT_CLICKED); harus(lv_slider_get_value(W(0)) == 5, "tambah -15");
    kirim(W(6), LV_EVENT_CLICKED); harus(lv_slider_get_value(W(0)) == 0, "tidak melewati batas bawah");
    ui_hub_masuk(3, 0); harus(indeks(0) == 0, "tombol belum ditekan");
    ui_hub_masuk(3, 1); harus(indeks(0) == 1, "tombol fisik membuka layar 2");
}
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
    ui_efek_diam = ui_efek_diam_c = true; /* piksel dibandingkan dalam keadaan akhirnya */
    ui_init();
    const char * g = mesin_muat(JSON, PAKET, sizeof(PAKET));
    if(g) { printf("  mesin menolak: %s\n", g); return 1; }
    samakan_efek();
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

    if(samakan("setelah event")) {
        for(int k = 0; k < 6; k++) {
            for(int i = 0; i < N_LAYAR; i++) gerak(*L[i], mesin_layar(i), k * 37 % 100);
            for(int i = 0; i < ui_hub_jumlah_io(); i++) { double v = (k * 13 + i * 5) % 40 - 3.5; if(k % 3 == 0) v = 0; ui_hub_masuk(i, v); ui_hub_masuk_c(i, v); }
            maju(400);
            if(!samakan("setelah digerakkan")) break;
        }
    }

    /* Gaya saat ditekan. */
    for(int i = 0; i < N_LAYAR; i++) { tekan(*L[i]); tekan(mesin_layar(i)); }
    maju(400);
    samakan("saat ditekan");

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
    static const char * const J[] = {"obj","btn","label","slider","sw","cb","bar","arc","spin","led","ta","dd","roller","img","chart","kb","jarum","tabel","garis","qr","angka","kal","grup","sinyal","pejalan","mundur","simpang","fase","denah"};
    for(unsigned i = 0; i < sizeof(J) / sizeof(J[0]); i++) {
        char t[128]; snprintf(t, sizeof(t), "{\"screens\":[{\"kids\":[{\"type\":\"%s\",\"w\":50,\"h\":50}]}]}", J[i]);
        if(mesin_muat(t, NULL, 0)) { printf("  %s tanpa properti ditolak\n", J[i]); gagal++; }
        lv_refr_now(NULL); maju(40);
    }
    uji_hubungan();
    uji_efek();
    uji_logika();
    printf("  %d layar, %d event (%d pindah layar), %d gerakan\n", N_LAYAR, n_event, n_pindah, n_gerak);
    return gagal ? 1 : 0;
}
