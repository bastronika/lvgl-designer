/* Logika buatan pengguna dalam Lua, dijalankan bersama desain di simulator dan
 * board. Semua berkas dijalankan berurutan dalam satu lingkungan yang sama;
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

#ifdef __cplusplus
}
#endif
#endif
