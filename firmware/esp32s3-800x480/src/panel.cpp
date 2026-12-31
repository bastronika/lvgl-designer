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

#ifdef PAKAI_CH422G
/* CH422G: alamat 0x24 mengatur arah, 0x38 mengisi keluaran EXIO0-EXIO7. EXIO5 dibiarkan 0:
 * 1 memindahkan jalur USB ke CAN. EXIO4 (pilih kartu SD) 1 = kartu tidak dipakai. */
enum { EX_SENTUH = 1 << 1, EX_BACKLIGHT = 1 << 2, EX_LAYAR = 1 << 3, EX_SD = 1 << 4 };
static uint8_t ex_isi = EX_SENTUH | EX_LAYAR | EX_SD;

static bool ex_kirim(uint8_t alamat, uint8_t isi)
{
    Wire.beginTransmission(alamat);
    Wire.write(isi);
    return Wire.endTransmission() == 0;
}
static bool ex_tulis(uint8_t bit, bool nyala)
{
    ex_isi = nyala ? ex_isi | bit : ex_isi & ~bit;
    return ex_kirim(0x38, ex_isi);
}
#endif

bool layar_siapkan()
{
#ifdef PAKAI_CH422G
    Wire.begin(PIN_SENTUH_SDA, PIN_SENTUH_SCL);
    if (!ex_kirim(0x24, 0x01) || !ex_tulis(EX_LAYAR, false))
        Serial.println("GALAT: chip CH422G tidak menjawab; periksa jenis board yang dipilih saat upload");
    delay(10);
    ex_tulis(EX_LAYAR, true);
    delay(100);
#endif
    auto *bus = new Arduino_ESP32RGBPanel(
        GFX_NOT_DEFINED, GFX_NOT_DEFINED, GFX_NOT_DEFINED,
        PIN_RGB);
    auto *gfx = new Arduino_RPi_DPI_RGBPanel(
        bus,
        LEBAR, DATAR_RGB,
        TINGGI, TEGAK_RGB,
        PCLK_TURUN, 16000000, true /* auto_flush */);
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
#if PIN_SENTUH_RST >= 0
    pinMode(PIN_SENTUH_RST, OUTPUT);
    digitalWrite(PIN_SENTUH_RST, LOW);
    delay(10);
    digitalWrite(PIN_SENTUH_RST, HIGH);
    delay(10);
#endif
#ifdef PAKAI_CH422G
    /* Pin INT rendah selama reset memilih alamat 0x5D. */
    pinMode(PIN_SENTUH_INT, OUTPUT);
    digitalWrite(PIN_SENTUH_INT, LOW);
    delay(10);
    ex_tulis(EX_SENTUH, false);
    delay(100);
    ex_tulis(EX_SENTUH, true);
    delay(200);
    pinMode(PIN_SENTUH_INT, INPUT);
#endif
    Wire.begin(PIN_SENTUH_SDA, PIN_SENTUH_SCL);
    uint8_t alamat = GT911_ADDR1;
#if PIN_SENTUH_RST < 0
    /* Tanpa pin reset, alamatnya ditentukan board. */
    Wire.beginTransmission(GT911_ADDR1);
    if (Wire.endTransmission() != 0) {
        Wire.beginTransmission(GT911_ADDR2);
        if (Wire.endTransmission() == 0) alamat = GT911_ADDR2;
        else Serial.println("GALAT: chip sentuh GT911 tidak menjawab");
    }
#endif
    gt.begin(alamat);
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

static void backlight_atur()
{
    if (!backlight_siap) return;
#ifdef PIN_BACKLIGHT
    ledcWrite(0, terang);
#else
    ex_tulis(EX_BACKLIGHT, terang > 0);
#endif
}

void backlight_nyalakan()
{
#ifdef PIN_BACKLIGHT
    ledcSetup(0, FREK_BACKLIGHT, 8);
    ledcAttachPin(PIN_BACKLIGHT, 0);
#endif
    backlight_siap = true;
    backlight_atur();
}

/* ---------- dipakai ui_io.cpp ---------- */
extern "C" void ui_backlight(float persen)
{
    terang = (uint32_t)(persen * 255 / 100 + 0.5f);
    backlight_atur();
}

/* Sama dengan "pin" dan "pin_masuk" di aset/papan.json. Pin lain dipakai layar,
 * sentuh, flash, PSRAM, atau USB serial. */
extern "C" bool ui_io_pin_boleh(int pin, bool keluaran)
{
    (void)keluaran;
    return PIN_BOLEH(pin, keluaran);
}
