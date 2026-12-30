/* Gambar proyek: proj.img = {nama: {w, h, data: 'data:image/…'}}.
 * Setiap pemakaian dibuatkan "varian" tepat seukuran pemakaiannya, supaya board
 * tidak perlu menskalakan. Dipakai designer, simulator (mesin/web.html), dan
 * uji (node); jangan menyentuh DOM di luar piksel(). */
const Gambar = (() => {
  /* isi = true: penuhi bidang dan potong lebihnya; false: regangkan. */
  const namaVar = (nama, w, h, isi) => `${nama}_${isi ? 'isi' : ''}${w}x${h}`;
  const MAKS = 2047;  /* batas ukuran gambar LVGL 8 */
  const ada = (proj, nama, w, h) => !!nama && Object.hasOwn(proj.img || {}, nama) && w <= MAKS && h <= MAKS;
  const latar = (proj, s) => ada(proj, s.gbr, proj.w, proj.h) ? { nama: s.gbr, w: proj.w, h: proj.h, isi: s.gbrm !== 'regang' } : null;

  function varian(proj) {
    const m = new Map(), tambah = (nama, w, h, isi) => {
      if (ada(proj, nama, w, h)) { const v = namaVar(nama, w, h, isi); m.set(v, { v, nama, w, h, isi: !!isi }); }
    };
    const telusur = l => l.forEach(w => { if (w.type === 'img') tambah(w.p.src, w.w, w.h, false); if (w.kids) telusur(w.kids); });
    for (const s of proj.screens) { const g = latar(proj, s); if (g) tambah(g.nama, g.w, g.h, g.isi); telusur(s.kids); }
    return [...m.values()];
  }

  /* Hanya gambar yang masih dipakai. */
  function terpakai(proj) {
    const o = {};
    for (const x of varian(proj)) o[x.nama] = proj.img[x.nama];
    return o;
  }

  const terbuka = new Map();
  function buka(data) {
    if (!terbuka.has(data)) terbuka.set(data, new Promise((ya, tidak) => {
      const i = new Image(); i.onload = () => ya(i); i.onerror = () => tidak(Error('gambar rusak')); i.src = data;
    }));
    return terbuka.get(data);
  }

  async function piksel(proj) {
    const hasil = [];
    for (const x of varian(proj)) {
      const i = await buka(proj.img[x.nama].data), c = document.createElement('canvas');
      c.width = x.w; c.height = x.h;
      const g = c.getContext('2d', { willReadFrequently: true }), iw = i.naturalWidth, ih = i.naturalHeight;
      g.imageSmoothingQuality = 'high';
      if (x.isi) { const k = Math.max(x.w / iw, x.h / ih), sw = x.w / k, sh = x.h / k; g.drawImage(i, (iw - sw) / 2, (ih - sh) / 2, sw, sh, 0, 0, x.w, x.h); }
      else g.drawImage(i, 0, 0, x.w, x.h);
      hasil.push({ v: x.v, w: x.w, h: x.h, rgba: g.getImageData(0, 0, x.w, x.h).data });
    }
    return hasil;
  }

  const tembus = d => { for (let i = 3; i < d.length; i += 4) if (d[i] < 255) return true; return false; };
  const k565 = (r, g, b) => Math.round(r * 31 / 255) << 11 | Math.round(g * 63 / 255) << 5 | Math.round(b * 31 / 255);

  /* bit 32: B,G,R,A. bit 16: RGB565, diikuti bidang alfa 8 bit bila tembus pandang. */
  function mentah({ w, h, rgba: d }, bit) {
    const n = w * h, a = tembus(d);
    if (bit === 32) {
      const o = new Uint8Array(n * 4);
      for (let i = 0; i < n * 4; i += 4) { o[i] = d[i + 2]; o[i + 1] = d[i + 1]; o[i + 2] = d[i]; o[i + 3] = d[i + 3]; }
      return { fmt: 0, o };
    }
    const o = new Uint8Array(n * (a ? 3 : 2));
    for (let i = 0; i < n; i++) {
      const p = k565(d[i * 4], d[i * 4 + 1], d[i * 4 + 2]);
      o[i * 2] = p & 255; o[i * 2 + 1] = p >> 8;
      if (a) o[n * 2 + i] = d[i * 4 + 3];
    }
    return { fmt: a ? 2 : 1, o };
  }

  let tabel;
  function crc32(b) {
    tabel ??= Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? n >>> 1 ^ 0xEDB88320 : n >>> 1; return n; });
    let c = -1;
    for (let i = 0; i < b.length; i++) c = tabel[(c ^ b[i]) & 255] ^ c >>> 8;
    return ~c >>> 0;
  }

  /* Paket biner yang dibaca mesin_muat(): kepala 16 byte ("DSMG", versi, panjang
   * isi, crc isi), lalu isi: jumlah + 12 byte kosong, tabel @64 byte, piksel. */
  function paket(daftar, bit) {
    const isi = daftar.map(x => mentah(x, bit)), rata = n => n + 3 & ~3;
    let letak = 16 + daftar.length * 64;
    const b = new Uint8Array(16 + letak + isi.reduce((n, x) => n + rata(x.o.length), 0)), u = b.subarray(16);
    const vi = new DataView(u.buffer, 16), k = new DataView(b.buffer);
    vi.setUint32(0, daftar.length, true);
    daftar.forEach((x, i) => {
      const t = 16 + i * 64, { fmt, o } = isi[i];
      for (let j = 0; j < x.v.length && j < 47; j++) u[t + j] = x.v.charCodeAt(j);
      vi.setUint16(t + 48, x.w, true); vi.setUint16(t + 50, x.h, true); vi.setUint32(t + 52, fmt, true);
      vi.setUint32(t + 56, letak, true); vi.setUint32(t + 60, o.length, true);
      u.set(o, letak); letak += rata(o.length);
    });
    b.set([68, 83, 77, 71]); k.setUint32(4, 1, true); k.setUint32(8, u.length, true); k.setUint32(12, crc32(u), true);
    return b;
  }

  function larik(nama, o) {
    let s = `static const LV_ATTRIBUTE_MEM_ALIGN uint8_t ${nama}[] = {`;
    const p = [];
    for (let i = 0; i < o.length; i += 24) p.push('\n    ' + Array.from(o.subarray(i, i + 24)).join(',') + ',');
    return s + p.join('') + '\n};\n';
  }

  /* ui_gambar.c: definisi semua varian untuk dipakai bersama ui.c. */
  function kodeC(daftar, v9) {
    let s = '/* ui_gambar.c — dibuat oleh DSM LVGL Designer. Kompilasi bersama ui.c. */\n#include "ui.h"\n';
    for (const x of daftar) {
      const { fmt, o } = mentah(x, 16), a = fmt === 2, n = x.w * x.h;
      if (v9) s += `\n${larik(x.v + '_data', o)}const lv_image_dsc_t ${x.v} = {\n    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = ${a ? 'LV_COLOR_FORMAT_RGB565A8' : 'LV_COLOR_FORMAT_RGB565'}, .w = ${x.w}, .h = ${x.h}, .stride = ${x.w * 2} },\n    .data_size = sizeof(${x.v}_data), .data = ${x.v}_data\n};\n`;
      else {
        /* LVGL 8 memakai format warna layar: 565 lalu alfa per piksel, atau 32 bit. */
        let q = o;
        if (a) { q = new Uint8Array(n * 3); for (let i = 0; i < n; i++) { q[i * 3] = o[i * 2]; q[i * 3 + 1] = o[i * 2 + 1]; q[i * 3 + 2] = o[n * 2 + i]; } }
        s += `\n#if LV_COLOR_DEPTH == 32\n${larik(x.v + '_data', mentah(x, 32).o)}#elif LV_COLOR_DEPTH == 16 && LV_COLOR_16_SWAP == 0\n${larik(x.v + '_data', q)}#else\n#error "ui_gambar.c butuh LV_COLOR_DEPTH 32, atau 16 tanpa LV_COLOR_16_SWAP"\n#endif\nconst lv_img_dsc_t ${x.v} = {\n    .header = { .cf = ${a ? 'LV_IMG_CF_TRUE_COLOR_ALPHA' : 'LV_IMG_CF_TRUE_COLOR'}, .w = ${x.w}, .h = ${x.h} },\n    .data_size = sizeof(${x.v}_data), .data = ${x.v}_data\n};\n`;
      }
    }
    return s;
  }

  return { namaVar, ada, latar, varian, terpakai, piksel, paket, kodeC };
})();
if (typeof module !== 'undefined') module.exports = Gambar;
