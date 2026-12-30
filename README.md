# LVGL UI designer

Perancang antarmuka LVGL dalam satu berkas: `index.html`. Buka di peramban,
seret widget ke layar, lalu ambil `ui.c` / `ui.h` dari tab **Kode C**
(untuk LVGL 8 atau 9). Proyek tersimpan otomatis di `localStorage`.

Pemakaian kode di perangkat:

```c
lv_init();
/* ... inisialisasi display & input driver ... */
ui_init();
while(1) { lv_timer_handler(); usleep(5000); }
```

Font Montserrat yang dipakai harus diaktifkan di `lv_conf.h`; `ui.c` menolak
dikompilasi (`#error`) bila belum.

## Uji di simulator

```bash
./sim/uji.sh        # LVGL 8 dan 9
./sim/uji.sh 9      # satu versi saja
```

Skrip ini mengunduh LVGL (`release/v8.3`, `release/v9.2`) dan header SDL2
(paket `libsdl2-dev` diekstrak lokal, tanpa sudo) ke `sim/lib/` bila belum
ada, membangkitkan `ui.c` langsung dari `index.html` lewat `sim/gen.js`,
lalu untuk setiap versi:

* **contoh**: proyek contoh designer. `ui.c` dikompilasi dengan
  `-Wall -Wextra -Werror`, lalu dijalankan di jendela SDL. Klik dikirim
  sebagai event mouse SDL sungguhan (slider, switch, tombol pindah layar,
  checkbox, dropdown) dan hasilnya diperiksa.
* **semua**: proyek contoh ditambah layar berisi setiap jenis widget dengan
  semua gaya dan event terisi. Setiap layar dibuka dan difoto.

Tanpa layar, simulator berjalan dengan `SDL_VIDEODRIVER=dummy`. Tangkapan
diambil dari isi jendela SDL dan disimpan di `sim/hasil/`.

Butuh: `gcc`, `make`, `node`, `git`, pustaka `libsdl2-2.0-0`, dan Pillow
(opsional, untuk mengubah PPM ke PNG).

Jendela interaktif (perlu layar):

```bash
cd sim && make V=9 MODE=contoh && DISPLAY=:0 ./build/v9/contoh/sim
```

LVGL 9 memakai driver SDL bawaannya. LVGL 8 tidak membawa driver SDL, jadi
`sim/port_sdl_v8.c` berisi driver minimal sendiri.
