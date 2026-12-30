/* Firmware siap pakai: menampilkan desain JSON dari partisi "desain".
 * Mengganti desain cukup menulis ulang partisi itu (web/flash.py). */
#include <Arduino.h>
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include <lvgl.h>
#include "mesin.h"
#include "panel.h"

SET_LOOP_TASK_STACK_SIZE(24 * 1024); /* setup() ikut memakai tumpukan ini; mesin membaca JSON secara rekursif */

static uint32_t detak() { return millis(); }

/* Kepala 16 byte: "DSMD", versi, panjang, crc32; lalu JSON. */
static const char *muat_desain()
{
    struct { char tanda[4]; uint32_t versi, panjang, crc; } k;
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "desain");
    if (!p || esp_partition_read(p, 0, &k, sizeof(k)) != ESP_OK) return "partisi desain tidak ada";
    if (memcmp(k.tanda, "DSMD", 4) != 0) return "belum ada desain";
    if (k.versi != 1) return "versi desain tidak dikenal";
    if (k.panjang == 0 || k.panjang > p->size - sizeof(k)) return "ukuran desain salah";
    char *json = (char *)ps_malloc(k.panjang + 1);
    if (!json) return "memori habis";
    const char *galat = "desain rusak";
    if (esp_partition_read(p, sizeof(k), json, k.panjang) == ESP_OK
        && esp_rom_crc32_le(0, (const uint8_t *)json, k.panjang) == k.crc) {
        json[k.panjang] = 0;
        galat = mesin_muat(json);
    }
    free(json);
    return galat;
}

void setup()
{
    Serial.begin(115200);
    delay(200);
    Serial.printf("\nDSM LVGL UI designer - LVGL %d.%d.%d\n",
                  LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);
    lv_init();
    lv_tick_set_cb(detak);
    if (!layar_siapkan()) {
        while (true) delay(1000);
    }
    sentuh_siapkan();
    uint32_t t = millis();
    const char *galat = muat_desain();
    if (galat) {
        lv_obj_t *l = lv_label_create(lv_screen_active());
        lv_label_set_text_fmt(l, "DSM LVGL UI designer\n\n%s", galat);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
    }
    Serial.printf("Desain: %s (%u ms)\n", galat ? galat : "OK", (unsigned)(millis() - t));
    lv_timer_handler(); /* gambar dulu, baru nyalakan backlight */
    backlight_nyalakan();
    Serial.printf("UI siap. SRAM bebas %u B, PSRAM bebas %u B, sisa tumpukan %u B\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram(),
                  (unsigned)uxTaskGetStackHighWaterMark(NULL));
}

void loop()
{
    static uint32_t terakhir = 0;
    if (millis() - terakhir >= 10) {
        terakhir = millis();
        sentuh_baca();
    }
    lv_timer_handler();
    delay(2);
}
