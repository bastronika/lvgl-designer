#include "panel.h"
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <TAMC_GT911.h>
#include <Wire.h>
#include <lvgl.h>
#include <string.h>

static const int LEBAR = 800, TINGGI = 480;

/* ---------- layar ---------- */
static uint16_t *fb = nullptr;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    const uint32_t w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
    uint16_t *baris = fb + (uint32_t)a->y1 * LEBAR;
    const uint16_t *src = (const uint16_t *)px;
    uint16_t *dst = baris + a->x1;
    for (uint32_t y = 0; y < h; y++, dst += LEBAR, src += w)
        memcpy(dst, src, w * sizeof(uint16_t));
    /* Framebuffer ada di PSRAM: dorong isi cache agar terbaca DMA LCD. */
    Cache_WriteBack_Addr((uint32_t)baris, LEBAR * h * sizeof(uint16_t));
    lv_display_flush_ready(d);
}

bool layar_siapkan()
{
    auto *bus = new Arduino_ESP32RGBPanel(
        GFX_NOT_DEFINED, GFX_NOT_DEFINED, GFX_NOT_DEFINED,
        41 /* DE */, 40 /* VSYNC */, 39 /* HSYNC */, 42 /* PCLK */,
        14, 21, 47, 48, 45 /* R0..R4 */,
        9, 46, 3, 8, 16, 1 /* G0..G5 */,
        15, 7, 6, 5, 4 /* B0..B4 */);
    auto *gfx = new Arduino_RPi_DPI_RGBPanel(
        bus,
        LEBAR, 0 /* hsync_polarity */, 210 /* front */, 30 /* pulse */, 16 /* back */,
        TINGGI, 0 /* vsync_polarity */, 22 /* front */, 13 /* pulse */, 10 /* back */,
        1 /* pclk_active_neg */, 16000000, true /* auto_flush */);
    gfx->begin();
    fb = gfx->getFramebuffer();
    if (!fb) {
        Serial.println("GALAT: framebuffer gagal dialokasikan (PSRAM tidak aktif?)");
        return false;
    }
    memset(fb, 0, LEBAR * TINGGI * 2);
    Cache_WriteBack_Addr((uint32_t)fb, LEBAR * TINGGI * 2);

    /* Buffer gambar sengaja di SRAM internal supaya tidak berebut bus PSRAM
     * dengan DMA LCD. Dicoba dari besar ke kecil sampai muat. */
    void *buf = nullptr;
    uint32_t ukuran = 0;
    for (int bagi : {6, 8, 12, 16, 24}) {
        ukuran = LEBAR * TINGGI / bagi * 2;
        buf = heap_caps_malloc(ukuran, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (buf) break;
    }
    if (!buf) {
        Serial.println("GALAT: buffer gambar tidak muat di SRAM internal");
        return false;
    }

    lv_display_t *d = lv_display_create(LEBAR, TINGGI);
    if (!d) return false;
    lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(d, flush);
    lv_display_set_buffers(d, buf, NULL, ukuran, LV_DISPLAY_RENDER_MODE_PARTIAL);
    return true;
}

/* ---------- sentuh ---------- */
static TAMC_GT911 gt(PIN_SENTUH_SDA, PIN_SENTUH_SCL, -1, PIN_SENTUH_RST, LEBAR, TINGGI);
static int sentuh_x, sentuh_y;
static bool ditekan;

static void sentuh_ke_lvgl(lv_indev_t *, lv_indev_data_t *data)
{
    data->point.x = sentuh_x;
    data->point.y = sentuh_y;
    data->state = ditekan ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void sentuh_siapkan()
{
    pinMode(PIN_SENTUH_RST, OUTPUT);
    digitalWrite(PIN_SENTUH_RST, LOW);
    delay(10);
    digitalWrite(PIN_SENTUH_RST, HIGH);
    delay(10);
    Wire.begin(PIN_SENTUH_SDA, PIN_SENTUH_SCL);
    gt.begin();
    gt.setRotation(ROTATION_NORMAL);
    Wire.setTimeOut(10); /* bus macet tidak boleh menahan render */

    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, sentuh_ke_lvgl);
}

void sentuh_baca()
{
    /* GT911 sesekali melaporkan "kosong" walau jari masih menempel. Lepasan
     * baru diakui setelah 3 kali kosong, supaya satu ketukan tidak jadi dua. */
    static uint8_t kosong = 0;
    gt.read();
    if (gt.isTouched) {
        kosong = 0;
        sentuh_x = constrain(map(gt.points[0].x, LEBAR, 0, 0, LEBAR - 1), 0, LEBAR - 1);
        sentuh_y = constrain(map(gt.points[0].y, TINGGI, 0, 0, TINGGI - 1), 0, TINGGI - 1);
        ditekan = true;
    } else if (kosong < 3) {
        kosong++;
    } else {
        ditekan = false; /* koordinat terakhir dibiarkan: dipakai dropdown saat lepas */
    }
}

/* ---------- backlight ---------- */
static uint32_t terang = TERANG_AWAL;
static bool backlight_siap;

void backlight_nyalakan()
{
    ledcSetup(0, 300, 8);
    ledcAttachPin(PIN_BACKLIGHT, 0);
    ledcWrite(0, terang);
    backlight_siap = true;
}

/* ---------- dipakai ui_io.cpp ---------- */
extern "C" void ui_backlight(float persen)
{
    terang = (uint32_t)(persen * 255 / 100 + 0.5f);
    if (backlight_siap) ledcWrite(0, terang);
}

/* Sama dengan "pin" dan "pin_masuk" di aset/papan.json. Pin lain dipakai layar,
 * sentuh, flash, PSRAM, atau USB serial. */
extern "C" bool ui_io_pin_boleh(int pin, bool keluaran)
{
    return (pin >= 10 && pin <= 13) || pin == 17 || pin == 18 || (pin == 0 && !keluaran);
}
