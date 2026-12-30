/* Driver panel: layar RGB 800x480, sentuh GT911, backlight. */
#pragma once

#define PIN_BACKLIGHT 2
#define PIN_SENTUH_SDA 19
#define PIN_SENTUH_SCL 20
#define PIN_SENTUH_RST 38
#define TERANG_AWAL 150 /* 0..255 */

/* false = layar tidak dibuat; ui_init() tidak boleh dipanggil. */
bool layar_siapkan();
void sentuh_siapkan(); /* setelah layar_siapkan() */
void sentuh_baca();    /* panggil tiap ~10 ms */
void backlight_nyalakan();
