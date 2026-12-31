"""Membuat src/pembuka.h: layar pembuka DSM 800x480, dipadatkan per deret piksel sewarna.

python buat_pembuka.py <dsm-logo-color.png> <SpaceGrotesk.ttf> <Inter.ttf> [pratinjau.png]
Logo dari DSM Design System; huruf dari Google Fonts."""
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

L, T, K = 800, 480, 3  # K: digambar 3x lebih besar lalu diperkecil agar tepinya halus
INK_900, PUTIH, NEUTRAL_300 = "#0A1122", "#FFFFFF", "#A9B3C7"


def huruf(berkas, ukuran, tebal):
    f = ImageFont.truetype(berkas, ukuran * K)
    f.set_variation_by_axes([tebal] if len(f.get_variation_axes()) == 1 else [14, tebal])
    return f


def teks(g, x, y, isi, f, warna, rapat=0.0):
    """Tulis per huruf supaya jarak hurufnya bisa diatur; kembalikan lebarnya."""
    awal = x
    for i, h in enumerate(isi):
        g.text((x * K, y * K), h, font=f, fill=warna, anchor="ls")
        x += (f.getlength(isi[i:i + 2]) - f.getlength(isi[i + 1:i + 2])) / K + rapat
    return x - awal - rapat


def gambar(logo, grotesk, inter):
    im = Image.new("RGB", (L * K, T * K), INK_900)
    g = ImageDraw.Draw(im)
    besar, kecil, muat = huruf(grotesk, 104, 700), huruf(grotesk, 26, 500), huruf(inter, 18, 500)
    lebar = lambda s, f, r: teks(ImageDraw.Draw(Image.new("RGB", (1, 1))), 0, 0, s, f, PUTIH, r)
    m = Image.open(logo).convert("RGBA")
    # Chip (hitam setengah tembus) dan sian (sedikit tembus) hanya tepat di atas putih.
    # Jadikan warna resminya yang padat supaya benar juga di latar gelap.
    def padat(r, g, b, a):
        if max(r, g, b) < 40:
            return 128, 128, 128, min(255, a * 2)
        if r < 40 and g > 120:
            return 11, 184, 237, min(255, a * 255 // 244)
        return r, g, b, a
    m.putdata([padat(*p) for p in m.get_flattened_data()])
    tl = 208
    ll = round(tl * m.width / m.height)
    jarak = 40
    lt = max(lebar("DSM", besar, -3), lebar("PT Dawuan Slamet Mulyo", kecil, -.5))
    x, y = (L - ll - jarak - lt) / 2, 116
    m = m.resize((ll * K, tl * K), Image.LANCZOS)
    im.paste(m, (round(x * K), y * K), m)
    x += ll + jarak
    teks(g, x - 5, 238, "DSM", besar, PUTIH, -3)
    teks(g, x, 284, "PT Dawuan Slamet Mulyo", kecil, NEUTRAL_300, -.5)
    teks(g, (L - lebar("Memuat", muat, 0)) / 2, 410, "Memuat", muat, NEUTRAL_300)
    return im.resize((L, T), Image.BOX)


def padatkan(im):
    """Palet RGB565 + pasangan (panjang 1..255, nomor warna)."""
    p = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3 for r, g, b in im.get_flattened_data()]
    sering = {}
    for v in p:
        sering[v] = sering.get(v, 0) + 1
    palet = sorted(sering, key=sering.get, reverse=True)[:256]
    urai = lambda v: (v >> 11 << 1, v >> 5 & 63, (v & 31) << 1)
    dekat = {v: min(range(len(palet)), key=lambda i: sum((a - b) ** 2 for a, b in zip(urai(v), urai(palet[i])))) for v in sering}
    o, i = [], 0
    while i < len(p):
        n = dekat[p[i]]
        j = i
        while j < len(p) and j - i < 255 and dekat[p[j]] == n:
            j += 1
        o += [j - i, n]
        i = j
    return palet, o


def larik(jenis, nama, isi, per):
    baris = [",".join(map(str, isi[i:i + per])) for i in range(0, len(isi), per)]
    return f"static const {jenis} {nama}[] = {{\n" + ",\n".join(baris) + "\n};\n"


if __name__ == "__main__":
    im = gambar(*sys.argv[1:4])
    if len(sys.argv) > 4:
        im.save(sys.argv[4])
    palet, isi = padatkan(im)
    kode = ("/* Dibuat oleh buat_pembuka.py; jangan disunting. */\n#pragma once\n#include <stdint.h>\n\n"
            f"#define PEMBUKA_LEBAR {L}\n#define PEMBUKA_TINGGI {T}\n"
            + larik("uint16_t", "pembuka_palet", palet, 16) + larik("uint8_t", "pembuka_isi", isi, 40))
    pathlib.Path(__file__).with_name("src").joinpath("pembuka.h").write_text(kode, encoding="utf-8", newline="\n")
    print(len(palet), "warna,", len(isi), "byte")
