/* Driver panel: layar RGB 800x480, sentuh GT911, backlight. */
#pragma once

#include "papan.h"
#define TERANG_AWAL 150 /* 0..255 */

/* false = layar tidak dibuat; ui_init() tidak boleh dipanggil. */
bool layar_siapkan();
void sentuh_siapkan(); /* setelah layar_siapkan() */
void sentuh_baca();    /* panggil tiap ~10 ms */
void backlight_nyalakan();
