/* Hubungan antar-widget dan hardware untuk UI buatan Bastronika LVGL Designer.
 *
 * Tiap hubungan berbunyi: saat SUMBER berubah (atau diklik), lakukan AKSI pada
 * TUJUAN. Sumber dan tujuan boleh widget atau IO. Perubahan diteruskan: bila A
 * mengubah B, hubungan milik B ikut berjalan.
 *
 * Kode ini tidak bergantung pada jenis chip. Akses pin ada di ui_io.cpp
 * (Arduino ESP32); untuk platform lain, buat sendiri ui_io_siapkan(),
 * ui_io_tulis(), dan panggil ui_hub_masuk() saat nilai masukan berubah. */
#ifndef UI_HUBUNGAN_H
#define UI_HUBUNGAN_H
#include "lvgl.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    UI_IO_OUT,   /* keluaran digital, 0/1 */
    UI_IO_PWM,   /* 0..100 % */
    UI_IO_SERVO, /* 0..180 derajat */
    UI_IO_BL,    /* kecerahan layar, 0..100 % */
    UI_IO_IN,    /* masukan digital, 0/1 */
    UI_IO_ADC,   /* masukan analog, min..max untuk 0..3,3 V */
    UI_IO_SER    /* baris "nama=nilai" lewat serial, dua arah */
} ui_io_jenis_t;

typedef struct {
    const char * nama;
    uint8_t jenis;
    int8_t pin;
    bool balik;    /* aktif saat LOW */
    uint8_t tarik; /* masukan: 0 tanpa, 1 pull-up, 2 pull-down */
    double min, max, awal;
    int32_t frek;  /* PWM, Hz */
} ui_io_t;

typedef enum { UI_SAAT_UBAH, UI_SAAT_KLIK, UI_SAAT_TEKAN, UI_SAAT_LEPAS } ui_saat_t;

typedef enum {
    /* mengikuti nilai sumber */
    UI_NILAI, UI_IKUT, UI_TEKS, UI_TAMPIL,
    /* tindakan tetap */
    UI_ISI_NILAI, UI_TAMBAH, UI_NYALAKAN, UI_MATIKAN, UI_TUKAR,
    UI_ISI_TEKS, UI_TAMPILKAN, UI_SEMBUNYIKAN, UI_TUKAR_TAMPIL, UI_LAYAR
} ui_aksi_t;

typedef struct {
    lv_obj_t ** dari; /* NULL bila sumbernya IO */
    int8_t dari_io;
    uint8_t saat;
    lv_obj_t ** ke;   /* NULL bila tujuannya IO */
    int8_t ke_io;
    uint8_t aksi;
    char op;          /* syarat: 0 (selalu), '>', '<', '=' */
    double ambang;
    double nilai;     /* UI_ISI_NILAI, UI_TAMBAH */
    const char * fmt; /* UI_TEKS: "{}" diganti nilai; UI_ISI_TEKS: teksnya */
    uint8_t des;      /* angka di belakang koma */
    bool skala;       /* UI_NILAI: petakan rentang sumber ke rentang tujuan */
    bool tadi;        /* dipakai di dalam */
} ui_hub_t;

#define UI_MAKS_IO 32

/* Dipanggil ui_init(). Kedua tabel harus tetap ada selama UI dipakai. */
void ui_hub_mulai(const ui_io_t * io, int n_io, ui_hub_t * hub, int n_hub);
void ui_hub_lepas(void);
/* Nilai masukan berubah; panggil dari utas yang sama dengan LVGL. */
void ui_hub_masuk(int io, double nilai);
/* Untuk kode sendiri: baca dan ubah widget atau IO dengan aturan yang sama seperti
 * hubungan, jadi hubungan milik tujuannya ikut berjalan. o NULL = pakai nomor io. */
double ui_hub_nilai(lv_obj_t * o, int io);
void ui_hub_atur(lv_obj_t * o, int io, double nilai);
void ui_hub_teks(lv_obj_t * o, int io, const char * teks);
/* Teks label, tombol, isian, atau pilihan; NULL bila tidak punya. b dipakai bila perlu. */
const char * ui_hub_baca_teks(lv_obj_t * o, char * b, uint32_t n);
extern void (*ui_hub_pemantau)(lv_obj_t * o, int io); /* dipanggil setiap ada nilai yang berubah */
int ui_hub_jumlah_io(void);
const ui_io_t * ui_hub_io(int i);

/* Disediakan ui_io.cpp. teks tidak NULL bila sumbernya berupa teks. */
void ui_io_siapkan(const ui_io_t * io, int n);
void ui_io_tulis(int i, const ui_io_t * io, double nilai, const char * teks);
void ui_io_baca(void); /* panggil terus dari loop() */

#ifdef __cplusplus
}
#endif
#endif
