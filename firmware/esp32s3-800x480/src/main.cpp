/* Menjalankan ui.c keluaran Bastronika LVGL Designer di panel ESP32-S3 800x480. */
#include <Arduino.h>
#include <lvgl.h>
#include "panel.h"
#include "ui_hubungan.h"
#include "ui/ui.h"

extern "C" void gambar_isi(void);

static uint32_t detak() { return millis(); }

void setup()
{
    Serial.setRxBufferSize(4096); /* data tetap utuh walau satu bingkai lama digambar */
    Serial.begin(115200);
    delay(200);
    Serial.printf("\nBastronika LVGL Designer - LVGL %d.%d.%d\n",
                  LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);
    lv_init();
    lv_tick_set_cb(detak);
    if (!layar_siapkan()) {
        while (true) delay(1000);
    }
    sentuh_siapkan();
    gambar_isi();
    ui_init();
    lv_timer_handler(); /* gambar dulu, baru nyalakan backlight */
    backlight_nyalakan();
    Serial.printf("UI siap. SRAM bebas %u B, PSRAM bebas %u B\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram());
}

void loop()
{
    static uint32_t terakhir = 0;
    if (millis() - terakhir >= 10) {
        terakhir = millis();
        sentuh_baca();
    }
    ui_io_baca();
    lv_timer_handler();
    delay(2);
}
