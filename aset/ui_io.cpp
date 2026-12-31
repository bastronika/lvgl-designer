/* Akses pin untuk ui_hubungan.c di ESP32 (Arduino core 2.x dan 3.x).
 * Panggil ui_io_baca() terus dari loop(). */
#include <Arduino.h>
#include <nvs.h>
#include "ui_hubungan.h"

/* Ganti di proyek Anda bila perlu. */
extern "C" __attribute__((weak)) void ui_backlight(float persen) { (void)persen; }
/* Baris serial "@nama=nilai": perintah untuk firmware, bukan data desain. */
extern "C" __attribute__((weak)) void ui_perintah(const char *nama, double nilai) { (void)nama; (void)nilai; }
extern "C" __attribute__((weak)) bool ui_io_pin_boleh(int pin, bool keluaran) { (void)pin; (void)keluaran; return true; }

/* Simpanan simpan() dan ingat() pada logika: di flash, tetap ada setelah listrik mati. */
extern "C" bool logika_ingat(const char *nama, double *v)
{
    nvs_handle_t h;
    size_t n = sizeof(*v);
    if (nvs_open("logika", NVS_READONLY, &h) != ESP_OK) return false;
    bool ok = nvs_get_blob(h, nama, v, &n) == ESP_OK && n == sizeof(*v);
    nvs_close(h);
    return ok;
}
extern "C" bool logika_simpan(const char *nama, double v)
{
    nvs_handle_t h;
    if (nvs_open("logika", NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = nvs_set_blob(h, nama, &v, sizeof(v)) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

/* serial_buka() pada logika: byte mentah untuk protokol sendiri. Selama serial USB
 * dipakai begitu, baris "nama=nilai" tidak dikirim; perintah "@nama=nilai" tetap dibaca. */
extern "C" __attribute__((weak)) void logika_serial_masuk(int port, const uint8_t *d, size_t n) { (void)port; (void)d; (void)n; }
static bool mentah_usb, mentah_pin;
extern "C" bool logika_serial_buka(int port, int baud, int rx, int tx)
{
    if (port == 0) {
        if (baud != 115200) Serial.updateBaudRate(baud);
        return mentah_usb = true;
    }
    if (rx == tx || !ui_io_pin_boleh(rx, false) || !ui_io_pin_boleh(tx, true)) return false;
    if (mentah_pin) Serial1.end();
    Serial1.setRxBufferSize(4096);
    Serial1.begin(baud, SERIAL_8N1, rx, tx);
    return mentah_pin = true;
}
extern "C" void logika_serial_kirim(int port, const uint8_t *d, size_t n)
{
    if (port == 0) Serial.write(d, n);
    else if (mentah_pin) Serial1.write(d, n);
}

static bool aktif[UI_MAKS_IO];
static int8_t kanal[UI_MAKS_IO];
static float halus[UI_MAKS_IO], lapor[UI_MAKS_IO];
static bool stabil[UI_MAKS_IO], mentah[UI_MAKS_IO], pertama[UI_MAKS_IO];
static uint32_t sejak[UI_MAKS_IO];

static int bit_pwm(int frek) { return frek <= 1000 ? 14 : 12; }

static bool pasang_pwm(int i, int pin, int frek)
{
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    return ledcAttach(pin, frek, bit_pwm(frek));
#else
    /* Dua kanal bersebelahan berbagi timer, jadi frekuensinya harus sama.
     * Kanal 0-1 dibiarkan untuk backlight. */
    static int frek_timer[4];
    static uint8_t isi[4];
    if (i < 0) { memset(frek_timer, 0, sizeof(frek_timer)); memset(isi, 0, sizeof(isi)); return true; }
    for (int t = 1; t < 4; t++) {
        if (isi[t] >= 2 || (isi[t] && frek_timer[t] != frek)) continue;
        kanal[i] = t * 2 + isi[t]++;
        frek_timer[t] = frek;
        ledcSetup(kanal[i], frek, bit_pwm(frek));
        ledcAttachPin(pin, kanal[i]);
        return true;
    }
    return false;
#endif
}

static void tulis_pwm(int i, int pin, int frek, float bagian)
{
    uint32_t v = (uint32_t)(bagian * ((1 << bit_pwm(frek)) - 1) + 0.5f);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(pin, v);
#else
    ledcWrite(kanal[i], v);
#endif
}

extern "C" void ui_io_siapkan(const ui_io_t *io, int n)
{
#if ESP_ARDUINO_VERSION_MAJOR < 3
    pasang_pwm(-1, 0, 0);
#endif
    for (int i = 0; i < n; i++) {
        const ui_io_t &p = io[i];
        aktif[i] = false;
        pertama[i] = true;
        if (p.jenis == UI_IO_BL || p.jenis == UI_IO_SER) { aktif[i] = true; continue; }
        bool keluar = p.jenis <= UI_IO_SERVO;
        if (p.pin < 0 || !ui_io_pin_boleh(p.pin, keluar)) {
            Serial.printf("IO %s: GPIO %d tidak boleh dipakai\n", p.nama, p.pin);
            continue;
        }
        aktif[i] = true;
        switch (p.jenis) {
            case UI_IO_OUT:
                digitalWrite(p.pin, (p.awal != 0) != p.balik);
                pinMode(p.pin, OUTPUT);
                digitalWrite(p.pin, (p.awal != 0) != p.balik);
                break;
            case UI_IO_PWM: aktif[i] = pasang_pwm(i, p.pin, constrain(p.frek, 50, 19000)); break;
            case UI_IO_SERVO: aktif[i] = pasang_pwm(i, p.pin, 50); break;
            case UI_IO_IN: pinMode(p.pin, p.tarik == 1 ? INPUT_PULLUP : p.tarik == 2 ? INPUT_PULLDOWN : INPUT); break;
            default: pinMode(p.pin, INPUT); break;
        }
        if (!aktif[i]) Serial.printf("IO %s: kanal PWM habis\n", p.nama);
    }
}

extern "C" void ui_io_tulis(int i, const ui_io_t *p, double v, const char *teks)
{
    if (!aktif[i]) return;
    switch (p->jenis) {
        case UI_IO_OUT: digitalWrite(p->pin, (v != 0) != p->balik); break;
        case UI_IO_PWM: tulis_pwm(i, p->pin, constrain(p->frek, 50, 19000), p->balik ? 1 - v / 100 : v / 100); break;
        case UI_IO_SERVO: tulis_pwm(i, p->pin, 50, (500 + v * 2000 / 180) / 20000); break;
        case UI_IO_BL: ui_backlight(v); break;
        case UI_IO_SER:
            if (mentah_usb) break;
            if (teks) Serial.printf("%s=%s\n", p->nama, teks);
            else Serial.printf("%s=%g\n", p->nama, v);
            break;
        default: break;
    }
}

static void baca_serial()
{
    static char b[80];
    static size_t n;
    uint8_t d[128];
    size_t isi = 0;
    for (int k; mentah_pin && (k = Serial1.available()) > 0;)
        logika_serial_masuk(1, d, Serial1.read(d, min(k, (int)sizeof(d))));
    while (Serial.available()) {
        char c = Serial.read();
        if (mentah_usb) {
            d[isi++] = c;
            if (isi == sizeof(d) || !Serial.available()) { logika_serial_masuk(0, d, isi); isi = 0; }
        }
        if (c != '\n' && c != '\r') {
            if (n < sizeof(b)) b[n++] = c; /* baris kepanjangan diabaikan di bawah */
            continue;
        }
        size_t p = n;
        n = 0;
        if (!p || p >= sizeof(b)) continue;
        b[p] = 0;
        char *s = strchr(b, '='), *akhir;
        if (!s) continue;
        *s++ = 0;
        double v = strtod(s, &akhir);
        if (akhir == s || v != v) continue;
        if (b[0] == '@') { ui_perintah(b + 1, v); continue; }
        if (mentah_usb) continue;
        for (int i = 0; i < ui_hub_jumlah_io(); i++) {
            const ui_io_t *q = ui_hub_io(i);
            if (q->jenis == UI_IO_SER && strcmp(q->nama, b) == 0) ui_hub_masuk(i, v);
        }
    }
}

extern "C" void ui_io_baca(void)
{
    static uint32_t terakhir;
    uint32_t t = millis();
    baca_serial();
    if (t - terakhir < 5) return;
    terakhir = t;
    for (int i = 0; i < ui_hub_jumlah_io(); i++) {
        const ui_io_t *p = ui_hub_io(i);
        if (!aktif[i]) continue;
        if (p->jenis == UI_IO_IN) {
            bool v = (digitalRead(p->pin) != 0) != p->balik;
            if (v != mentah[i] || pertama[i]) { mentah[i] = v; sejak[i] = t; }
            if (pertama[i] || (v != stabil[i] && t - sejak[i] >= 20)) { stabil[i] = v; ui_hub_masuk(i, v); }
        } else if (p->jenis == UI_IO_ADC) {
            /* ADC jenuh sedikit di bawah 3,3 V: anggap itu nilai penuh. */
            float v = analogRead(p->pin) >= 4090 ? 1 : analogReadMilliVolts(p->pin) / 3300.0f;
            halus[i] = pertama[i] ? v : halus[i] + (v - halus[i]) * 0.1f;
            if (pertama[i] || (t - sejak[i] >= 50 && fabsf(halus[i] - lapor[i]) > 0.004f)) {
                sejak[i] = t;
                lapor[i] = halus[i];
                ui_hub_masuk(i, p->min + (p->max - p->min) * constrain(halus[i], 0.0f, 1.0f));
            }
        } else continue;
        pertama[i] = false;
    }
}
