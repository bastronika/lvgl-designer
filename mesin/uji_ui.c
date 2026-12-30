/* ui.c dengan salinan ui_hubungan.c dan ui_efek.c sendiri, supaya bisa berjalan berdampingan
 * dengan milik mesin di dalam satu program uji. */
#define ui_hub_mulai ui_hub_mulai_c
#define ui_hub_lepas ui_hub_lepas_c
#define ui_hub_masuk ui_hub_masuk_c
#define ui_hub_jumlah_io ui_hub_jumlah_io_c
#define ui_hub_io ui_hub_io_c
#define ui_io_siapkan ui_io_siapkan_c
#define ui_io_tulis ui_io_tulis_c
#include "ui_hubungan.c"
#define ui_efek_mulai ui_efek_mulai_c
#define ui_efek_lepas ui_efek_lepas_c
#define ui_efek_ambil ui_efek_ambil_c
#define ui_efek_diam ui_efek_diam_c
#include "ui_efek.c"
#include "ui.c"
