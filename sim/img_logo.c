/* Gambar pengganti `img_logo` (dipakai widget Image di mode "semua"):
 * papan catur 32x32, dibuat saat program mulai. */
#include "lvgl.h"

#define S 32
static uint32_t piksel[S * S];

#if LVGL_VERSION_MAJOR >= 9
lv_image_dsc_t img_logo = {
    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_ARGB8888, .w = S, .h = S, .stride = S * 4 },
    .data_size = sizeof(piksel),
    .data = (const uint8_t *)piksel,
};
#else
lv_img_dsc_t img_logo = {
    .header = { .cf = LV_IMG_CF_TRUE_COLOR_ALPHA, .w = S, .h = S },
    .data_size = sizeof(piksel),
    .data = (const uint8_t *)piksel,
};
#endif

void img_logo_isi(void)
{
    for(int y = 0; y < S; y++)
        for(int x = 0; x < S; x++)
            piksel[y * S + x] = ((x / 8 + y / 8) & 1) ? 0xFF1E3A5F : 0xFF2196F3;
}
