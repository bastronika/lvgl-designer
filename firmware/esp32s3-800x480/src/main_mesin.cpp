/* Firmware siap pakai: menampilkan desain JSON dari partisi "desain" dan "gambar".
 * Mengganti desain cukup menulis ulang partisi itu (web/flash.py). */
#include <Arduino.h>
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include <lvgl.h>
#include "mesin.h"
#include "panel.h"
#include "ui_hubungan.h"
#include "logika.h"

SET_LOOP_TASK_STACK_SIZE(48 * 1024); /* setup() ikut memakai tumpukan ini; mesin membaca JSON secara rekursif */

static uint32_t detak() { return millis(); }

/* Logika Lua: memorinya di PSRAM, catatannya ke serial, galatnya juga ke layar. */
extern "C" void *logika_realloc(void *p, size_t n) { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }

extern "C" void logika_lapor(bool galat, const char *teks)
{
    Serial.printf("# %s%s\n", galat ? "GALAT LOGIKA " : "", teks);
    if (!galat) return;
    static lv_obj_t *l;
    if (!l) {
        l = lv_label_create(lv_layer_top());
        lv_obj_set_width(l, lv_pct(100));
        lv_obj_set_style_bg_color(l, lv_color_hex(0x8a1c1c), 0);
        lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(l, lv_color_white(), 0);
        lv_obj_set_style_pad_all(l, 8, 0);
        lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, 0);
    }
    lv_label_set_text_fmt(l, "Logika berhenti. %s", teks);
}

/* Kepala 16 byte: tanda, versi, panjang, crc32; lalu isi. Desain: "BTRD" + JSON.
 * Gambar: "BTRG" + isi dari Gambar.paket() di aset/gambar.js. */
struct kepala_t { char tanda[4]; uint32_t versi, panjang, crc; };

/* Baca kepala + isi ke PSRAM, ditutup nol. NULL bila gagal; sebabnya di *galat. */
static uint8_t *baca_partisi(const char *nama, const char *tanda, uint32_t *panjang, const char **galat)
{
    kepala_t k;
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, nama);
    *galat = "partisi tidak ada";
    if (!p || esp_partition_read(p, 0, &k, sizeof(k)) != ESP_OK) return NULL;
    *galat = "belum ada desain";
    if (memcmp(k.tanda, tanda, 4) != 0) return NULL;
    *galat = "versi desain tidak dikenal";
    if (k.versi != 1) return NULL;
    *galat = "ukuran desain salah";
    if (k.panjang == 0 || k.panjang > p->size - sizeof(k)) return NULL;
    *galat = "memori habis";
    uint8_t *b = (uint8_t *)ps_malloc(sizeof(k) + k.panjang + 1);
    if (!b) return NULL;
    memcpy(b, &k, sizeof(k));
    if (esp_partition_read(p, sizeof(k), b + sizeof(k), k.panjang) != ESP_OK
        || esp_rom_crc32_le(0, b + sizeof(k), k.panjang) != k.crc) {
        *galat = "desain rusak";
        free(b);
        return NULL;
    }
    b[sizeof(k) + k.panjang] = 0;
    *panjang = sizeof(k) + k.panjang;
    return b;
}

static const char *muat_desain()
{
    const char *galat, *galat_gambar;
    uint32_t n = 0, ng = 0;
    uint8_t *d = baca_partisi("desain", "BTRD", &n, &galat);
    if (!d) return galat;
    uint8_t *g = baca_partisi("gambar", "BTRG", &ng, &galat_gambar);
    if (!g) Serial.printf("Gambar tidak dimuat: %s\n", galat_gambar);
    galat = mesin_muat((const char *)d + sizeof(kepala_t), g, ng);
    free(d);
    if (galat) free(g); /* bila berhasil, mesin terus memakai piksel di g */
    else if (g) Serial.printf("Gambar: %u B\n", (unsigned)ng);
    return galat;
}

void setup()
{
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
    uint32_t t = millis();
    const char *galat = muat_desain();
    if (galat) {
        lv_obj_t *l = lv_label_create(lv_screen_active());
        lv_label_set_text_fmt(l, "Bastronika LVGL Designer\n\n%s", galat);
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
    ui_io_baca();
    lv_timer_handler();
    delay(2);
}
