/* Logika buatan pengguna, dijalankan bersama desain di simulator dan board.
 * Berkas .c memakai gaya C (lihat gaya_c.h), berkas .lua memakai Lua. Semua berkas dijalankan berurutan dalam satu lingkungan yang sama;
 * daftar perintahnya ada di logika.c dan di panel Bantuan editor. */
#ifndef LOGIKA_H
#define LOGIKA_H
#include <stddef.h>
#include "lvgl.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Urutan: logika_lepas(), logika_nama() dan logika_berkas() berulang, logika_mulai(). */
void logika_lepas(void);
void logika_nama(const char * nama, lv_obj_t * o, int io); /* o NULL = nomor io */
void logika_berkas(const char * nama, const char * isi);   /* isinya disalin */
void logika_mulai(void);
bool logika_jalan(void); /* false bila tidak ada logika atau sudah berhenti karena galat */

/* Periksa tulisannya saja, tanpa menjalankan. NULL bila benar, selain itu "berkas:baris: sebab". */
const char * logika_periksa(const char * nama, const char * isi);

/* Bisa diganti: catatan (galat = false) dan galat; dan pengelola memorinya. */
void logika_lapor(bool galat, const char * teks);
void * logika_realloc(void * p, size_t n);

/* Simpanan simpan() dan ingat(). Bawaannya hanya di memori; ui_io.cpp menaruhnya di
 * flash ESP32. Nama paling panjang 15 huruf. false = gagal atau belum ada. */
bool logika_simpan(const char * nama, double v);
bool logika_ingat(const char * nama, double * v);

/* serial_buka() dan serial_kirim(): byte mentah. 0 = USB, 1 = pasangan pin. Disediakan
 * ui_io.cpp, yang lalu meneruskan byte masuk ke logika_serial_masuk(). */
#define LOGIKA_SERIAL 2
bool logika_serial_buka(int port, int baud, int rx, int tx);
void logika_serial_kirim(int port, const uint8_t * data, size_t n);
void logika_serial_masuk(int port, const uint8_t * data, size_t n);

#ifdef __cplusplus
}
#endif
#endif
