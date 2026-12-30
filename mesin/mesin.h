/* Mesin tampilan: membangun UI LVGL langsung dari JSON proyek designer,
 * tanpa mengompilasi ui.c. Dipakai simulator (WebAssembly) dan firmware board.
 * Hasilnya harus sama persis dengan gen() di index.html; lihat uji.py. */
#ifndef MESIN_H
#define MESIN_H
#include <stdint.h>
#include "lvgl.h"
#ifdef __cplusplus
extern "C" {
#endif

/* paket: gambar dari Gambar.paket() di aset/gambar.js, atau NULL. Mesin memakai
 * pikselnya langsung, jadi memorinya (rata 4 byte) harus tetap ada sampai
 * mesin_muat() berikutnya berhasil. Gambar yang tidak ada di paket tampil
 * sebagai papan catur.
 *
 * Baca proyek ({"w","h","screens":[...]}), bangun semua layar, tampilkan layar
 * pertama. Boleh dipanggil berulang; UI sebelumnya dihapus bila berhasil dan
 * dipertahankan bila gagal. NULL = berhasil, selain itu pesan galat. */
const char * mesin_muat(const char * json, const uint8_t * paket, uint32_t panjang);
int mesin_jumlah_layar(void);
lv_obj_t * mesin_layar(int i);

#ifdef __cplusplus
}
#endif
#endif
