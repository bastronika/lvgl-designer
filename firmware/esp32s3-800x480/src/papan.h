/* Perbedaan antar board: pin, waktu sinyal layar, dan backlight. Dipilih lewat build_flags
 * di platformio.ini. "pin" dan "pin_masuk" di aset/papan.json harus sama dengan PIN_BOLEH. */
#pragma once

#if defined(PAPAN_WAVESHARE)
/* ESP32-S3-Touch-LCD-4.3, 4.3B, 5, dan 7 (800x480). Reset layar, reset sentuh, dan backlight
 * ada di chip tambahan CH422G pada bus I2C sentuh; backlight hanya nyala atau mati. */
#define PIN_RGB 5, 3, 46, 7, /* R */ 1, 2, 42, 41, 40, /* G */ 39, 0, 45, 48, 47, 21, /* B */ 14, 38, 18, 17, 10
#define DATAR_RGB 0, 8, 4, 8  /* polaritas, depan, pulsa, belakang */
#define TEGAK_RGB 0, 8, 4, 8
#define PCLK_TURUN 1
#define PAKAI_CH422G 1
#define PIN_SENTUH_SDA 8
#define PIN_SENTUH_SCL 9
#define PIN_SENTUH_INT 4
#define PIN_SENTUH_RST -1
#define PIN_BOLEH(p, keluar) ((p) == 6 || ((p) >= 11 && (p) <= 13) || (p) == 15 || (p) == 16)

#elif defined(PAPAN_PANLEE)
/* ZX7D00CE01S, 7 inci 800x480. */
#define PIN_RGB 39, 38, 5, 9, /* R */ 10, 11, 12, 13, 14, /* G */ 21, 0, 46, 3, 8, 18, /* B */ 17, 16, 15, 7, 6
#define DATAR_RGB 1, 20, 1, 87
#define TEGAK_RGB 1, 5, 1, 31
#define PCLK_TURUN 0
#define PIN_BACKLIGHT 45
#define FREK_BACKLIGHT 20000
#define PIN_SENTUH_SDA 48
#define PIN_SENTUH_SCL 47
#define PIN_SENTUH_RST -1
#define PIN_BOLEH(p, keluar) ((p) == 1 || (p) == 2 || (p) == 4 || ((p) >= 40 && (p) <= 42))

#else
#define PIN_RGB 41, 40, 39, 42, /* R */ 14, 21, 47, 48, 45, /* G */ 9, 46, 3, 8, 16, 1, /* B */ 15, 7, 6, 5, 4
#define DATAR_RGB 0, 210, 30, 16
#define TEGAK_RGB 0, 22, 13, 10
#define PCLK_TURUN 1
#define PIN_BACKLIGHT 2
#define FREK_BACKLIGHT 300
#define PIN_SENTUH_SDA 19
#define PIN_SENTUH_SCL 20
#define PIN_SENTUH_RST 38
#define PIN_BOLEH(p, keluar) (((p) >= 10 && (p) <= 13) || (p) == 17 || (p) == 18 || ((p) == 0 && !(keluar)))
#endif
/* Urutan PIN_RGB: DE, VSYNC, HSYNC, PCLK, R0-R4, G0-G5, B0-B4. */
