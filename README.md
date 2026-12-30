<img src="aset/logo.svg" width="72" alt="Logo Bastronika">

# Bastronika LVGL Designer

Perancang antarmuka LVGL dalam satu berkas: `index.html`. Buka di peramban,
seret widget ke layar, lalu ambil kode C-nya lewat **Logika** > *Simpan kode C*
(untuk LVGL 8 atau 9). `ui.c` berisi `ui_init()`, tiap layar punya berkas sendiri
(`ui_layar_<nama>.c`), dan hubungan serta animasi ada di `ui_tabel.c`. Proyek tersimpan otomatis di `localStorage`.

Pemakaian kode di perangkat:

```c
lv_init();
/* ... inisialisasi display & input driver ... */
ui_init();
while(1) { lv_timer_handler(); usleep(5000); }
```

Font Montserrat yang dipakai harus diaktifkan di `lv_conf.h`; `ui.c` menolak
dikompilasi (`#error`) bila belum.

## Aplikasi desktop (Windows, macOS, Linux)

`aplikasi/` membungkus designer, simulator, dan firmware siap pakai dengan
Tauri 2. Pengguna tidak perlu Python, Node, Emscripten, atau PlatformIO; upload
ditangani Rust lewat pustaka `espflash`.

```bash
python web/siapkan.py          # atau web/siapkan.sh; simulator siap pakai
python aplikasi/siapkan.py     # kumpulkan halaman + bangun firmware
cd aplikasi/src-tauri
cargo test
cargo tauri build              # hasil di target/release/bundle/
```

Jalankan `aplikasi/siapkan.py` lagi setiap kali `index.html`, `mesin/`, atau
`firmware/` berubah. Installer ketiga sistem dibangun GitHub Actions
(`.github/workflows/aplikasi.yml`) lewat tombol *Run workflow* atau tag `v*`.

Di Linux pengguna perlu izin port serial: `sudo usermod -aG dialout $USER`,
lalu masuk ulang. Installer belum ditandatangani, jadi Windows dan macOS akan
menampilkan peringatan.

## Dipakai dari Claude Code (MCP)

Aplikasi desktop sekaligus menjadi server MCP. Tekan **Claude Code** di kanan
bawah kanvas, centang izinnya, lalu jalankan perintah yang ditampilkan, misalnya:

```bash
claude mcp add --scope user lvgl-designer "<lokasi aplikasi>" mcp
```

Claude lalu bisa membaca dan mengubah desain yang sedang terbuka, melihat
hasilnya sebagai gambar dari LVGL asli, menulis dan mencoba logika Lua, menyimpan kode C dan proyek, dan
mengunggah ke board. Tiap perubahan tampil di kanvas dan bisa dibatalkan dengan
Ctrl+Z. Aplikasi dibuka otomatis bila belum berjalan.

Aksesnya mati sampai diizinkan. Sambungannya hanya lewat 127.0.0.1 dan memakai
token acak yang berganti setiap aplikasi dibuka. Kodenya di
`aplikasi/src-tauri/src/mcp.rs`; uji dengan `node aplikasi/uji_mcp.mjs` setelah
`cargo tauri build`.

## Hubungan dan hardware

Tiap hubungan berbunyi "saat *sumber* berubah, lakukan *aksi* pada *tujuan*".
Sumber dan tujuannya boleh widget, hardware, atau layar, dan perubahan
diteruskan berantai. Atur di panel *Properti* (dari widget) atau *Hardware*
(dari pin). Hardware yang tersedia: output digital, PWM, servo, kecerahan layar,
input digital, input analog, dan data serial.

Data serial memakai baris `nama=nilai` lewat USB, 115200 baud, dua arah:
mengirim `suhu=25.5` mengisi data bernama `suhu`.

Simulator menampilkan hardware tiruan di bawah layar. Untuk proyek sendiri,
*Simpan kode* menyertakan `ui_hubungan.c/.h` (tanpa ketergantungan chip) dan
`ui_io.cpp` (Arduino ESP32); panggil `ui_io_baca()` terus dari `loop()`.
Pin yang bebas di tiap board dicatat di `aset/papan.json`.

## Logika (Lua)

Untuk perilaku yang tidak cukup dengan hubungan, seperti urutan waktu, mode, dan
pengaman, tekan **Logika** (Ctrl+E). Logika ditulis dalam Lua, dipecah menjadi
beberapa berkas, disimpan di dalam proyek, dan langsung berjalan di simulator
maupun di board tanpa kompilasi.

```lua
-- fase.lua
FASE = { {'Hijau', 5000}, {'Kuning', 2000}, {'Merah', 5000} }

jalankan(function()
  while true do
    for _, f in ipairs(FASE) do
      tulis('LabelFase', f[1])
      tunggu(f[2])
    end
  end
end)

saat('TombolStop', 'klik', function() atur('relay', false) end)
```

Widget, layar, dan hardware disebut dengan namanya. Semua perintah ada di panel
**Perintah** editor. Editornya punya saran ketik, pemeriksaan kesalahan sambil
mengetik, pencarian di semua berkas, serta simulator dan catatan di sampingnya.

* Berkas dijalankan berurutan sekali saat mulai dan berbagi variabel global.
* Kesalahan menghentikan **seluruh** logika setelah `saat_galat()` dijalankan.
  Di board, pesannya tampil di bawah layar dan di serial.
* Satu panggilan yang berjalan terlalu lama tanpa `tunggu()` dihentikan; memori
  logika paling banyak 1 MB. `io`, `os`, `require`, dan `pcall` tidak tersedia.
* Untuk alat yang menyangkut keselamatan, pengaman utamanya tetap harus ada di
  perangkat keras atau pengendali terpisah, bukan hanya di skrip ini.
* Kode C yang disimpan menyertakan `ui_logika.c`, `ui_lua.c`, dan `logika.h`.
  Buat fungsi `logika_lapor()` sendiri untuk melihat catatan dan galatnya.

Penjalannya `mesin/logika.c`, di atas Lua 5.4.9 (`mesin/lua/`, lisensi MIT).

## Gaya modern

Panel *Properti* menyediakan gradasi, opasitas, bayangan dan cahaya berwarna,
border tembus pandang, warna knob dan jalur, tebal busur, dan efek tekan. *Tema
desain* (tanpa widget terpilih) memasang satu gaya ke semua layar; *Gaya siap
pakai* memasangnya ke satu widget.

*Kaca buram* berlaku untuk Panel dan Button yang langsung berada di layar
bergambar latar. Hasil buramnya dihitung oleh designer dan disimpan sebagai
gambar (3 byte per piksel), jadi board tidak menghitung apa pun. Karena itu yang
terlihat buram hanya gambar latar, bukan widget lain di belakangnya.

Di panel RGB565, gradasi latar layar di-dither supaya halus; gradasi di dalam
widget digambar LVGL langsung dan bisa sedikit bertingkat pada bidang besar.

## Animasi dan gimmick

Kelompok *Animasi dan gimmick* di panel *Properti* berisi animasi masuk, gerakan
terus-menerus, nilai yang mengisi, teks yang mengetik, dan efek tekan. Partikel
latar (salju, bintang, gelembung) dan animasi masuk beruntun diatur dari
properti layar. Kanvas menampilkan keadaan akhirnya; tekan *Jalankan* untuk
melihat gerakannya.

Semuanya dijalankan `ui_efek.c/.h`, yang ikut tersimpan lewat *Simpan kode* dan
tidak memerlukan panggilan apa pun dari `loop()`. Gerakan berhenti selama
layarnya tidak tampil.

## Latar dan gambar

Latar layar bisa berupa warna, gradasi dua warna, atau gambar (PNG, JPG, WebP,
BMP, GIF tanpa animasi); widget Image memakai gambar yang sama. Gambar ikut
tersimpan di berkas proyek dan diubah ke RGB565 tepat seukuran pemakaiannya.
*Simpan kode* menghasilkan `ui_gambar.c` untuk dikompilasi bersama `ui.c`.

Di board, gambar punya partisi sendiri sebesar 6 MB. Satu latar 800x480
memakai 750 KB. Tema aplikasi dan latar area kerja ada di tombol *Tampilan*.

## Simulator web (WebAssembly)

Tombol **Jalankan** menampilkan desain dengan LVGL asli di dialog (atau tab
baru, yang ikut berubah saat desain diedit), bisa diklik dan disentuh seperti
di perangkat. Butuh designer dibuka dari server, bukan sebagai berkas lokal.

Yang berjalan adalah **mesin** di `mesin/`: satu program LVGL yang membangun UI
langsung dari JSON proyek, tanpa kompilasi per desain. Mesin yang sama dipakai
firmware board. `mesin/mesin.c` dan `gen()` di `index.html` harus menghasilkan
tampilan yang sama; setiap mengubah salah satunya, jalankan:

```bash
python mesin/uji.py      # bandingkan kode C dan mesin piksel demi piksel, dan uji logika Lua, LVGL 8 dan 9
python mesin/uji_kode.py # kompilasi tiap berkas kode C sendiri-sendiri, jalankan ekspor berlogika
node web/uji_editor.mjs  # uji editor logika di Edge atau Chrome
```

```bash
./web/siapkan.sh            # sekali: Emscripten 3.1.74 + LVGL 8/9 versi wasm
python3 web/server.py       # http://0.0.0.0:8850
```

Di Jetson ini server berjalan sebagai layanan `lvgl-designer`
(`web/lvgl-designer.service`, disalin ke `~/.config/systemd/user/`):

```bash
systemctl --user restart lvgl-designer   # setelah mengubah index.html / sim/
```

Bila mesin belum dibangun, designer memakai cara lama: peramban mengirim **JSON proyek** (bukan kode C) ke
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

### Windows

Klik dua kali `jalankan.bat`. Pertama kali ia menjalankan `web/siapkan.py`
(Emscripten 3.1.74 + LVGL 8/9, tanpa make/WSL), lalu menyalakan server di
`http://localhost:8850` dan membuka peramban. Butuh Python 3, Node.js, dan git.
Di Windows server hanya mendengarkan di localhost; ubah lewat `LVGL_HOST`.

## Upload ke board ESP32

Tombol **Upload** menulis firmware siap pakai dan JSON desain lewat
USB. Bagian yang sudah sama di board dilewati, jadi setelah upload pertama
hanya desainnya yang ditulis. Firmware lama di board ditimpa. Firmware dibangun
dengan PlatformIO pada upload pertama atau setelah sumbernya berubah.

Board yang didukung ada di `aset/papan.json`:

| Board | LVGL | Ukuran desain |
| --- | --- | --- |
| ESP32-S3 RGB 800x480 + GT911 (flash 16 MB, PSRAM OPI 8 MB) | 9 (9.5.0) | 800x480 |

Menambah board: buat proyek PlatformIO di `firmware/<id>/` dengan env `mesin`
dan tabel partisi yang sama, sesuaikan `panel.cpp`, lalu daftarkan di
`papan.json`. `web/flash.py` saat ini khusus ESP32-S3 dengan flash 16 MB.

Upload hanya diterima dari komputer tempat server berjalan, walaupun designer
dibuka untuk jaringan. Widget Image tampil sebagai papan catur, dan event
hanya bisa pindah layar. Untuk logika alat, ambil `ui.c`/`ui.h` lewat *Simpan kode C*
(contohnya env `esp32s3` di proyek firmware yang sama).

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
