/* Mesin tampilan: membangun UI LVGL langsung dari JSON proyek designer,
 * tanpa mengompilasi ui.c. Dipakai simulator (WebAssembly) dan firmware board.
 * Hasilnya harus sama persis dengan gen() di index.html; lihat uji.py. */
#ifndef MESIN_H
#define MESIN_H
#include "lvgl.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Baca proyek ({"w","h","screens":[...]}), bangun semua layar, tampilkan layar
 * pertama. Boleh dipanggil berulang; UI sebelumnya dihapus bila berhasil dan
 * dipertahankan bila gagal. NULL = berhasil, selain itu pesan galat. */
const char * mesin_muat(const char * json);
int mesin_jumlah_layar(void);
lv_obj_t * mesin_layar(int i);

#ifdef __cplusplus
}
#endif
#endif
