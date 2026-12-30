/* Gambar pengganti untuk widget Image. Designer hanya menyimpan NAMA
 * variabel gambar (mis. img_logo); di simulator setiap nama itu diisi papan
 * catur 32x32 agar program tetap bisa di-link dan dijalankan.
 *
 *   #include "gambar_pengganti.h"
 *   GAMBAR(img_logo)
 *   GAMBAR(img_ikon)
 *   ...
 *   (panggil gambar_isi() sekali sebelum ui_init())
 */
#ifndef GAMBAR_PENGGANTI_H
#define GAMBAR_PENGGANTI_H
#include "lvgl.h"

#define GP_SISI 32
static uint32_t gp_piksel[GP_SISI * GP_SISI];

void gambar_isi(void)
{
    for(int y = 0; y < GP_SISI; y++)
        for(int x = 0; x < GP_SISI; x++)
            gp_piksel[y * GP_SISI + x] = ((x / 8 + y / 8) & 1) ? 0xFF1E3A5F : 0xFF2196F3;
}

#if LVGL_VERSION_MAJOR >= 9
#define GAMBAR(nama) lv_image_dsc_t nama = { \
        .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_ARGB8888, \
                    .w = GP_SISI, .h = GP_SISI, .stride = GP_SISI * 4 }, \
        .data_size = sizeof(gp_piksel), .data = (const uint8_t *)gp_piksel };
#else
#define GAMBAR(nama) lv_img_dsc_t nama = { \
        .header = { .cf = LV_IMG_CF_TRUE_COLOR_ALPHA, .w = GP_SISI, .h = GP_SISI }, \
        .data_size = sizeof(gp_piksel), .data = (const uint8_t *)gp_piksel };
#endif

#endif
