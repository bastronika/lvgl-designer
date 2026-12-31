/* ui.c dengan salinan ui_hubungan.c dan ui_efek.c sendiri, supaya bisa berjalan berdampingan
 * dengan milik mesin di dalam satu program uji. */
#define ui_hub_mulai ui_hub_mulai_c
#define ui_hub_lepas ui_hub_lepas_c
#define ui_hub_masuk ui_hub_masuk_c
#define ui_hub_jumlah_io ui_hub_jumlah_io_c
#define ui_hub_io ui_hub_io_c
#define ui_io_siapkan ui_io_siapkan_c
#define ui_io_tulis ui_io_tulis_c
#define ui_hub_nilai ui_hub_nilai_c
#define ui_hub_atur ui_hub_atur_c
#define ui_hub_teks ui_hub_teks_c
#define ui_hub_baca_teks ui_hub_baca_teks_c
#define ui_hub_pemantau ui_hub_pemantau_c
#define ui_widget_buat ui_widget_buat_c
#define ui_widget_segarkan ui_widget_segarkan_c
#define ui_widget_nilai ui_widget_nilai_c
#define ui_widget_rentang ui_widget_rentang_c
#define ui_widget_atur ui_widget_atur_c
#define ui_widget_teks ui_widget_teks_c
#define ui_widget_tulis ui_widget_tulis_c
#define ui_widget_sel ui_widget_sel_c
#define ui_widget_ada ui_widget_ada_c
#include "ui_hubungan.c"
#define ui_efek_mulai ui_efek_mulai_c
#define ui_efek_lepas ui_efek_lepas_c
#define ui_efek_ambil ui_efek_ambil_c
#define ui_efek_diam ui_efek_diam_c
#include "ui_efek.c"
#include "ui_semua.c"
