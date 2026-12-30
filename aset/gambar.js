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

  /* Gradasi layar dijadikan ubin selebar 32 piksel yang diulang, supaya bisa di-dither
   * (LVGL sendiri tidak bisa) tanpa memakan memori satu layar penuh. */
  const UBIN = 32;
  function gradasi(proj, s) {
    const hor = s.arah === 'hor', n = hor ? proj.w : proj.h, a = (s.bg || '#ffffff').toLowerCase(), b = (s.bg2 || '').toLowerCase();
    if (!b || latar(proj, s) || n > MAKS) return null;
    return { v: `grad_${a.slice(1)}_${b.slice(1)}_${hor ? 'hor' : 'ver'}${n}`, w: hor ? n : UBIN, h: hor ? UBIN : n, grad: { a, b, hor, n } };
  }

  /* Nilai warna pecahan, belum dibulatkan: sisanya dipakai dithering. */
  function gambarGradasi(x) {
    const { a, b, hor, n } = x.grad, k = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16)), p = k(a), q = k(b);
    const rgba = new Float32Array(x.w * x.h * 4);
    for (let y = 0, i = 0; y < x.h; y++) for (let X = 0; X < x.w; X++, i += 4) {
      const t = (hor ? X : y) / Math.max(1, n - 1);
      for (let j = 0; j < 3; j++) rgba[i + j] = p[j] + (q[j] - p[j]) * t;
      rgba[i + 3] = 255;
    }
    return { v: x.v, w: x.w, h: x.h, rgba };
  }

  /* Kaca buram: potongan gambar latar yang sudah diburamkan, diwarnai, dan dibulatkan
   * sudutnya. Dihitung di sini supaya board cukup menyalin gambar. Hanya untuk widget
   * yang langsung berada di layar, karena letaknya terhadap latar harus pasti. */
  const KACA = { obj: '#ffffff', btn: '#2196f3' };
  function kaca(proj, i, j) {
    const s = proj.screens[i], w = s && s.kids[j], g = s && latar(proj, s);
    if (!w || !g || !Object.hasOwn(KACA, w.type) || !(+w.s.kc > 0) || w.w > MAKS || w.h > MAKS) return null;
    return { v: `kaca_${i}_${j}`, w: w.w, h: w.h, kaca: { latar: namaVar(g.nama, g.w, g.h, g.isi), s, x: w.x, y: w.y, g: w.s, warna: w.s.bg || KACA[w.type] } };
  }

  /* L = piksel gambar latar seukuran layar. */
  function gambarKaca(x, L) {
    const { s, x: X, y: Y, g, warna } = x.kaca, k = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16)), jepit = (v, m) => v < 0 ? 0 : v > m ? m : v;
    const sig = Math.min(60, +g.kc), d = Math.max(1, Math.floor(sig * 3 * Math.sqrt(2 * Math.PI) / 4 + .5)) | 1, tepi = d * 2, W = x.w + 2 * tepi, H = x.h + 2 * tepi;
    let a = new Float32Array(W * H * 3), b = new Float32Array(W * H * 3);
    const p = k(s.bg || '#ffffff'), q = k(s.bg2 || s.bg || '#ffffff'), hor = s.arah === 'hor';
    for (let y = 0, o = 0; y < H; y++) for (let c = 0; c < W; c++, o += 3) {
      const lx = jepit(X + c - tepi, L.w - 1), ly = jepit(Y + y - tepi, L.h - 1), i = (ly * L.w + lx) * 4, al = L.rgba[i + 3] / 255, t = hor ? lx / L.w : ly / L.h;
      for (let j = 0; j < 3; j++) a[o + j] = L.rgba[i + j] * al + (p[j] + (q[j] - p[j]) * t) * (1 - al);
    }
    /* Tiga kali rata-rata kotak per arah mendekati Gauss. */
    const h = d >> 1;
    const lintas = (n, m, ln, lm) => {
      for (let u = 0; u < m; u++) for (let j = 0; j < 3; j++) {
        const o = u * lm + j; let t = 0;
        for (let i = -h; i <= h; i++) t += a[o + jepit(i, n - 1) * ln];
        for (let i = 0; i < n; i++) { b[o + i * ln] = t / d; t += a[o + jepit(i + h + 1, n - 1) * ln] - a[o + jepit(i - h, n - 1) * ln]; }
      }
      [a, b] = [b, a];
    };
    for (let i = 0; i < 3; i++) { lintas(W, H, 3, W * 3); lintas(H, W, W * 3, 3); }
    const c1 = k(warna), c2 = k(g.bg2 || warna), gh = g.gd === 'hor', op = g.opa === '' || g.opa == null ? 1 : jepit(+g.opa, 255) / 255;
    const rad = Math.min(g.rad === '' || g.rad == null ? 8 : +g.rad, x.w / 2, x.h / 2), rgba = new Float32Array(x.w * x.h * 4);
    for (let y = 0, o = 0; y < x.h; y++) for (let c = 0; c < x.w; c++, o += 4) {
      const i = ((y + tepi) * W + c + tepi) * 3, t = gh ? c / Math.max(1, x.w - 1) : y / Math.max(1, x.h - 1);
      for (let j = 0; j < 3; j++) rgba[o + j] = a[i + j] * (1 - op) + (c1[j] + (c2[j] - c1[j]) * t) * op;
      const dx = Math.max(rad - c - .5, c + .5 - x.w + rad, 0), dy = Math.max(rad - y - .5, y + .5 - x.h + rad, 0);
      rgba[o + 3] = dx && dy ? Math.round(jepit(rad - Math.hypot(dx, dy) + .5, 1) * 255) : 255;
    }
    return { v: x.v, w: x.w, h: x.h, rgba };
  }

  function varian(proj) {
    const m = new Map(), tambah = (nama, w, h, isi) => {
      if (ada(proj, nama, w, h)) { const v = namaVar(nama, w, h, isi); m.set(v, { v, nama, w, h, isi: !!isi }); }
    };
    const telusur = l => l.forEach(w => { if (w.type === 'img') tambah(w.p.src, w.w, w.h, false); if (w.kids) telusur(w.kids); });
    for (const s of proj.screens) { const g = latar(proj, s); if (g) tambah(g.nama, g.w, g.h, g.isi); const r = gradasi(proj, s); if (r) m.set(r.v, r); telusur(s.kids); }
    /* Kaca paling akhir: butuh piksel latarnya. */
    proj.screens.forEach((s, i) => s.kids.forEach((_, j) => { const x = kaca(proj, i, j); if (x) m.set(x.v, x); }));
    return [...m.values()];
  }

  /* Hanya gambar yang masih dipakai. */
  function terpakai(proj) {
    const o = {};
    for (const x of varian(proj)) if (x.nama) o[x.nama] = proj.img[x.nama];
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
      if (x.grad) { hasil.push(gambarGradasi(x)); continue; }
      if (x.kaca) { hasil.push(gambarKaca(x, hasil.find(y => y.v === x.kaca.latar))); continue; }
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

  /* Derau biru 32x32 (void-and-cluster): ambang dithering tanpa pola yang terlihat mata. */
  let derau;
  function ambang() {
    if (derau) return derau;
    const N = UBIN, L = N * N, bobot = new Float64Array(L), isi = new Uint8Array(L), tenaga = new Float64Array(L), urut = new Float32Array(L);
    for (let i = 0; i < L; i++) { const x = Math.min(i % N, N - i % N), y = Math.min(i / N | 0, N - (i / N | 0)); bobot[i] = Math.exp(-(x * x + y * y) / 4.5); }
    const ubah = (p, v) => {
      isi[p] = v; const px = p % N, py = p / N | 0, t = v ? 1 : -1;
      for (let i = 0; i < L; i++) tenaga[i] += t * bobot[((i / N | 0) - py + N) % N * N + (i % N - px + N) % N];
    };
    const cari = v => { let k = -1; for (let i = 0; i < L; i++) if (isi[i] === v && (k < 0 || (v ? tenaga[i] > tenaga[k] : tenaga[i] < tenaga[k]))) k = i; return k; };
    let acak = 12345, n = 0;
    while (n < L / 10) { acak = (Math.imul(acak, 1103515245) + 12345) >>> 0; const p = (acak >>> 12) % L; if (!isi[p]) { ubah(p, 1); n++; } }
    for (let i = 0; i < L; i++) { const p = cari(1); ubah(p, 0); const q = cari(0); ubah(q, 1); if (p === q) break; }
    const awal = isi.slice();
    for (let k = n - 1; k >= 0; k--) { const p = cari(1); ubah(p, 0); urut[p] = k; }
    awal.forEach((v, p) => { if (v) ubah(p, 1); });
    for (let k = n; k < L; k++) { const p = cari(0); ubah(p, 1); urut[p] = k; }
    return derau = urut.map(v => (v + .5) / L);
  }

  /* RGB565 dengan dithering. Warna yang tepat ada di RGB565 tidak berubah. */
  function k565(r, g, b, x, y) {
    const t = ambang(), d = (v, m, a, c) => Math.min(m, Math.floor(v * m / 255 + t[(y + c) % UBIN * UBIN + (x + a) % UBIN]));
    return d(r, 31, 0, 0) << 11 | d(g, 63, 11, 17) << 5 | d(b, 31, 21, 7);
  }

  /* bit 32: B,G,R,A. bit 16: RGB565, diikuti bidang alfa 8 bit bila tembus pandang. */
  function mentah({ w, h, rgba: d }, bit) {
    const n = w * h, a = tembus(d);
    if (bit === 32) {
      const o = new Uint8Array(n * 4);
      for (let i = 0; i < n * 4; i += 4) { o[i] = Math.round(d[i + 2]); o[i + 1] = Math.round(d[i + 1]); o[i + 2] = Math.round(d[i]); o[i + 3] = d[i + 3]; }
      return { fmt: 0, o };
    }
    const o = new Uint8Array(n * (a ? 3 : 2));
    for (let i = 0; i < n; i++) {
      const p = k565(d[i * 4], d[i * 4 + 1], d[i * 4 + 2], i % w, i / w | 0);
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

  /* Paket biner yang dibaca mesin_muat(): kepala 16 byte ("BTRG", versi, panjang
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
    b.set([66, 84, 82, 71]); k.setUint32(4, 1, true); k.setUint32(8, u.length, true); k.setUint32(12, crc32(u), true);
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
    let s = '/* ui_gambar.c — dibuat oleh Bastronika LVGL Designer. Kompilasi bersama ui.c. */\n#include "ui.h"\n';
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

  return { namaVar, ada, latar, gradasi, gambarGradasi, kaca, gambarKaca, varian, terpakai, piksel, paket, kodeC };
})();
if (typeof module !== 'undefined') module.exports = Gambar;
