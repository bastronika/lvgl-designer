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

## Simulator web (WebAssembly)

Tombol **Jalankan** di designer mengompilasi desain dengan LVGL asli ke
WebAssembly dan menjalankannya di dialog (atau tab baru), bisa diklik dan
disentuh seperti di perangkat. Butuh designer dibuka dari server, bukan
sebagai berkas lokal.

```bash
./web/siapkan.sh            # sekali: Emscripten 3.1.74 + LVGL 8/9 versi wasm
python3 web/server.py       # http://0.0.0.0:8850
```

Di Jetson ini server berjalan sebagai layanan `lvgl-designer`
(`web/lvgl-designer.service`, disalin ke `~/.config/systemd/user/`):

```bash
systemctl --user restart lvgl-designer   # setelah mengubah index.html / sim/
```

Cara kerja: peramban mengirim **JSON proyek** (bukan kode C) ke
`POST /api/jalankan`. Server memvalidasinya di `sim/gen.js` (setiap nilai yang
disalin mentah ke C, seperti warna, font, perataan, animasi, dan posisi,
diperiksa ketat), membangkitkan `ui.c` dengan generator yang sama, lalu
mengompilasinya dengan `emcc` dan me-link-nya ke `sim/build/wasm-v*/liblvgl.a`.
Satu build sekitar 5 detik; desain yang sama diambil dari cache
(`web/cache/`, 40 build terakhir). Kompilasi dijalankan satu per satu.
Gambar diganti papan catur karena designer hanya menyimpan nama variabelnya.

Emscripten dipatok ke 3.1.74 karena emsdk terbaru butuh Python 3.10,
sedangkan Ubuntu 20.04 membawa 3.8.

Server tidak memakai login. Siapa pun di jaringan yang bisa membuka port 8850
bisa memakai designer dan memicu kompilasi.

## Uji di simulator native (SDL)

```bash
./sim/uji.sh        # LVGL 8 dan 9
./sim/uji.sh 9      # satu versi saja
```

Skrip ini mengunduh LVGL (`release/v8.3`, `release/v9.2`) dan header SDL2
(paket `libsdl2-dev` diekstrak lokal, tanpa sudo) ke `sim/lib/` bila belum
ada, memeriksa bahwa validasi proyek menolak isian yang mencoba menyusupkan
kode, membangkitkan `ui.c` langsung dari `index.html` lewat `sim/gen.js`,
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
