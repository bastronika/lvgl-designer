/* Animasi dan gimmick untuk UI buatan Bastronika LVGL Designer.
 * Berjalan di LVGL 8 dan 9, tidak bergantung pada chip. ui_init() memanggil
 * ui_efek_mulai(); tidak ada yang perlu dipanggil dari loop().
 * Animasi masuk diputar setiap kali layarnya dibuka, dan semua gerakan
 * berhenti selama layarnya tidak tampil. */
#ifndef UI_EFEK_H
#define UI_EFEK_H
#ifdef __cplusplus
extern "C" {
#endif
#include "lvgl.h"
#include <stdbool.h>

/* Urutan harus sama dengan daftar di baca_efek() pada mesin.c. */
typedef enum { UI_MASUK_TIDAK, UI_MASUK_PUDAR, UI_MASUK_NAIK, UI_MASUK_TURUN, UI_MASUK_KIRI, UI_MASUK_KANAN, UI_MASUK_PANTUL } ui_masuk_t;
typedef enum { UI_GERAK_TIDAK, UI_GERAK_DENYUT, UI_GERAK_KEDIP, UI_GERAK_NAPAS, UI_GERAK_APUNG, UI_GERAK_GOYANG } ui_gerak_t;
typedef enum { UI_TEKAN_TIDAK, UI_TEKAN_RIAK, UI_TEKAN_GETAR } ui_tekan_t;
typedef enum { UI_HIAS_TIDAK, UI_HIAS_SALJU, UI_HIAS_BINTANG, UI_HIAS_GELEMBUNG } ui_hias_t;

typedef struct {
    lv_obj_t ** o;       /* widget, atau layar bila .hias diisi */
    uint8_t masuk, gerak, tekan, hias;
    bool isi;            /* slider/bar/busur mengisi dari minimum; label mengetik */
    uint16_t tunda;      /* ms sebelum animasi masuk */
    uint16_t tempo;      /* ms per putaran .gerak */
    uint8_t jumlah;      /* partikel .hias */
    uint32_t warna;      /* 0xRRGGBB, partikel .hias */
} ui_efek_t;

/* Tabel harus tetap ada sampai ui_efek_lepas(). */
void ui_efek_mulai(const ui_efek_t * tabel, int n);
void ui_efek_lepas(void);
const ui_efek_t * ui_efek_ambil(int i); /* baris tabel yang sedang dipakai; NULL bila habis */
extern bool ui_efek_diam; /* true: langsung tampil keadaan akhirnya */

#ifdef __cplusplus
}
#endif
#endif
