/* Widget tambahan yang tidak ada, atau berbeda, di LVGL 8 dan 9: jarum ukur, tabel, garis,
 * kode QR, kotak angka, kalender, grup tombol, serta widget lalu lintas (kepala lampu, lampu
 * pejalan kaki, hitung mundur, peta simpang, diagram fase, denah simpang rinci). Tampilannya sama di kedua versi.
 *
 * Warna memakai gaya LVGL biasa pada objeknya:
 *   warna indikator = bg_color bagian LV_PART_INDICATOR, warna jalur = line_color dan line_opa,
 *   tebal busur = arc_width. Panggil ui_widget_segarkan() setelah menggantinya. */
#ifndef UI_WIDGET_H
#define UI_WIDGET_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include <stdbool.h>

typedef enum { UI_JARUM, UI_TABEL, UI_GARIS, UI_QR, UI_ANGKA, UI_KALENDER, UI_GRUP,
               UI_SINYAL, UI_PEJALAN, UI_MUNDUR, UI_SIMPANG, UI_FASE, UI_DENAH } ui_widget_jenis_t;
enum { UI_GARIS_DATAR, UI_GARIS_TEGAK, UI_GARIS_TURUN, UI_GARIS_NAIK };
enum { UI_SINYAL_BULAT, UI_SINYAL_LURUS, UI_SINYAL_KIRI, UI_SINYAL_KANAN };
/* Nilai lampu. Peta simpang memakai angka yang sama, satu per lengan searah jarum jam dari atas; - = tidak ada lengan. */
enum { UI_PADAM, UI_MERAH, UI_KUNING, UI_HIJAU, UI_KUNING_KEDIP, UI_MERAH_KEDIP, UI_HIJAU_KEDIP };

typedef struct {
    ui_widget_jenis_t jenis;
    double nilai, min, max, langkah; /* grup: nilai = nomor pilihan mulai 0; mundur: di bawah 0 = padam; fase: detik berjalan, di bawah 0 = tanpa penunjuk */
    double awas;                     /* jarum: mulai nilai ini busurnya merah */
    bool ada_awas;
    int des;                         /* angka di belakang koma, 0 sampai 3 */
    int bagi;                        /* jarum: banyak bagian yang diberi angka; mundur: banyak digit */
    int kolom;                       /* grup: tombol per baris, 0 = semuanya sebaris */
    int bentuk, tebal;               /* garis; sinyal: bentuk = lambangnya */
    bool datar;                      /* sinyal dan pejalan: lampunya berjajar mendatar */
    bool putus, panah;               /* garis */
    bool arus;                       /* denah: titik bergerak di jalur yang hijau */
    bool zebra;                      /* denah: gambar tempat penyeberangan */
    bool kepala;                     /* tabel: baris pertama adalah judul */
    const char * teks;               /* tabel: baris dipisah \n dan kolom dipisah |; QR; kalender: 2026-12-31; grup: pilihan dipisah \n;
                                        simpang: 3111; fase: nama|H20,K3,M37 per baris;
                                        denah: <^ ^ >|^|<^ >|^ = arah tiap lajur, lengan searah jarum jam dari atas */
    const char * satuan;
    const char * lebar;              /* tabel: perbandingan lebar kolom, misalnya 2,1,1; denah: lampu awal, misalnya 3,1,331,1 */
} ui_widget_t;

/* Semua teks disalin. */
lv_obj_t * ui_widget_buat(lv_obj_t * induk, const ui_widget_t * isi);
void ui_widget_segarkan(lv_obj_t * o); /* tidak berpengaruh pada widget lain */

/* false atau NULL bila objeknya tidak punya hal itu. Kalender memakai angka 20261231. */
bool ui_widget_nilai(lv_obj_t * o, double * v);
bool ui_widget_rentang(lv_obj_t * o, double * min, double * max);
bool ui_widget_atur(lv_obj_t * o, double v);
const char * ui_widget_teks(lv_obj_t * o, char * b, uint32_t n);
bool ui_widget_tulis(lv_obj_t * o, const char * t);
bool ui_widget_sel(lv_obj_t * o, int baris, int kolom, const char * t); /* isi satu sel tabel, mulai 0;
    simpang: lengan, 0, status; denah: lengan, lajur, status atau "terisi", "kosong", "jalan", "berhenti" */
bool ui_widget_ada(lv_obj_t * o, ui_widget_jenis_t * jenis);

#ifdef __cplusplus
}
#endif

#endif
