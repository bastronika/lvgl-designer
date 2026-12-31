// Jalankan gen() dari index.html tanpa peramban, lalu tulis ui.c / ui.h.
//
//   node sim/gen.js contoh <8|9> <folder>   proyek contoh bawaan (Main, Settings)
//   node sim/gen.js semua  <8|9> <folder>   contoh + layar "All" berisi setiap
//                                           jenis widget, semua gaya dan event terisi
//   node sim/gen.js acak   <8|9> <folder>   proyek acak dari env BENIH (untuk mesin/uji.py)
//   node sim/gen.js json   -     <folder>   proyek JSON dari stdin (dipakai server);
//                                           divalidasi ketat lebih dulu, versi dari proyek
//
// Untuk mode json, setiap nilai yang disalin mentah ke kode C (warna, font,
// perataan, animasi, posisi) diperiksa di sini. Server hanya menerima JSON
// proyek, tidak pernah kode C, jadi validasi inilah pagar terhadap
// penyusupan #include atau kode lain lewat isian proyek.
const fs = require('fs');
const path = require('path');

const [mode, verArg, out] = process.argv.slice(2);
if (!['contoh', 'semua', 'acak', 'logika', 'json'].includes(mode) || !out || (mode !== 'json' && !['8', '9'].includes(verArg))) {
  console.error('pemakaian: node sim/gen.js <contoh|semua|acak|logika> <8|9> <folder>  |  node sim/gen.js json - <folder> < proyek.json');
  process.exit(2);
}

/* ---------- ambil isi skrip designer ---------- */
const html = fs.readFileSync(path.join(__dirname, '..', 'index.html'), 'utf8');
const Gambar = require('../aset/gambar.js');
let js = html.split('<script>').pop().split('</script>')[0];
js = js.trim().replace(/^\{/, '').replace(/\}\s*$/, '');
js = js.split('/* ---------- pointer interaction')[0];
js = js.replace('const $=i=>document.getElementById(i);', 'const $=$override;');
const D = new Function('document', '$override', 'Gambar', js + `;return{T,EV,AN,S,EF,IOT,AKSI,SAAT,aksiUntuk,saatUntuk,ujung,gen,sample,mk,uid,
  ambil:()=>proj,pasang:p=>{proj=p}};`)({}, () => ({ value: '10' }), Gambar);

/* ---------- validasi proyek dari luar ---------- */
class Galat extends Error {}
const tolak = m => { throw new Galat(m); };
const HEX = /^#[0-9a-fA-F]{6}$/;
const EVS = new Set(D.EV.map(x => x[0]));
const ANS = new Set(D.AN.map(x => x[0]));
const TEKS_P = new Set(['text', 'ph', 'opts', 'src', 'pts', 'ta', 'ctype', 'isi', 'lebar', 'satuan', 'tgl', 'bentuk', 'status', 'simbol', 'utara', 'timur', 'selatan', 'barat', 'fase', 'lajurU', 'lajurT', 'lajurS', 'lajurB', 'lampu']);
const BOOL_P = new Set(['auto', 'chk', 'scroll', 'on', 'one', 'hidden', 'kepala', 'putus', 'panah', 'mendatar', 'zebra', 'arus']);
const ANGKA_P = new Set(['val', 'min', 'max', 'pad', 'sel', 'bagi', 'des', 'awas', 'langkah', 'kolom', 'tebal', 'digit', 'aktif']);

function warna(v, apa) {
  if (v === '' || v == null) return '';
  if (typeof v !== 'string' || !HEX.test(v)) tolak(`${apa}: warna harus #RRGGBB`);
  return v;
}
function bulat(v, min, max, apa) {
  let n = Number(v);
  if (v === '' || v == null || !Number.isFinite(n)) tolak(`${apa}: harus angka`);
  n = Math.round(n);
  if (n < min || n > max) tolak(`${apa}: harus ${min}..${max}`);
  return n;
}
function angkaAtauKosong(v, apa) {
  if (v === '' || v == null) return '';
  const n = Number(v);
  if (!Number.isFinite(n) || Math.abs(n) > 1e6) tolak(`${apa}: harus angka`);
  return n;
}
function teks(v, maks, apa) {
  if (v == null) return '';
  if (typeof v !== 'string' && typeof v !== 'number') tolak(`${apa}: harus teks`);
  v = String(v);
  if (v.length > maks) tolak(`${apa}: terlalu panjang (maks ${maks})`);
  return v;
}

function bersihkan(p) {
  if (!p || typeof p !== 'object') tolak('proyek kosong');
  const ver = String(p.ver);
  if (!['8', '9'].includes(ver)) tolak('versi LVGL harus 8 atau 9');
  const hasil = { ver, w: bulat(p.w, 16, 2048, 'lebar layar'), h: bulat(p.h, 16, 2048, 'tinggi layar'), screens: [] };
  if (!Array.isArray(p.screens) || !p.screens.length || p.screens.length > 32) tolak('jumlah layar harus 1..32');
  /* Hanya nama gambar yang masuk ke kode C; pikselnya tidak dibutuhkan di sini. */
  const NAMA = /^[A-Za-z_]\w{0,27}$/;
  for (const k of Object.keys(p.img || {})) { if (!NAMA.test(k)) tolak('nama gambar tidak sah'); (hasil.img ??= {})[k] = {}; }
  let jumlah = 0;
  const widget = (w, kedalaman, apa0) => {
    if (++jumlah > 1000) tolak('terlalu banyak widget (maks 1000)');
    if (kedalaman > 16) tolak('panel bersarang terlalu dalam');
    if (!w || typeof w !== 'object') tolak(`${apa0}: widget rusak`);
    if (!Object.prototype.hasOwnProperty.call(D.T, w.type)) tolak(`${apa0}: jenis widget tidak dikenal`);
    const apa = `widget ${teks(w.name, 64, apa0)}`;
    const b = {
      id: teks(w.id, 64, apa), type: w.type, name: teks(w.name, 64, apa) || 'w',
      x: bulat(w.x, -4096, 4096, `${apa} x`), y: bulat(w.y, -4096, 4096, `${apa} y`),
      w: bulat(w.w, 0, 4096, `${apa} lebar`), h: bulat(w.h, 0, 4096, `${apa} tinggi`),
      p: {}, s: {}, e: { ev: 'none', go: '', anim: 'none' },
    };
    for (const [k, v] of Object.entries(w.p || {})) {
      if (k === 'color') b.p.color = warna(v, `${apa} warna LED`) || '#ff3b30';
      else if (TEKS_P.has(k)) b.p[k] = teks(v, 4000, `${apa} ${k}`);
      else if (BOOL_P.has(k)) b.p[k] = !!v;
      else if (ANGKA_P.has(k)) b.p[k] = angkaAtauKosong(v, `${apa} ${k}`);
    }
    const s = w.s || {};
    for (const [k, , j, , batas] of D.S) {
      const v = s[k];
      if (v === undefined || v === null || v === '') continue;
      if (j === 'color') b.s[k] = warna(v, `${apa} ${k}`);
      else if (Array.isArray(j)) { if (!j.some(x => x[0] === String(v))) tolak(`${apa} ${k}: pilihan tidak dikenal`); b.s[k] = String(v); }
      else b.s[k] = batas ? bulat(v, batas[0], batas[1], `${apa} ${k}`) : angkaAtauKosong(v, `${apa} ${k}`);
    }
    const e = w.e || {};
    if (e.ev !== undefined) { if (!EVS.has(e.ev)) tolak(`${apa}: event tidak dikenal`); b.e.ev = e.ev; }
    if (e.anim !== undefined) { if (!ANS.has(e.anim)) tolak(`${apa}: animasi tidak dikenal`); b.e.anim = e.anim; }
    b.e.go = teks(e.go, 64, `${apa} tujuan`);
    if (D.T[w.type].cont) {
      if (w.kids != null && !Array.isArray(w.kids)) tolak(`${apa}: isi panel rusak`);
      b.kids = (w.kids || []).map((k, i) => widget(k, kedalaman + 1, `${apa} anak ${i + 1}`));
    }
    return b;
  };
  p.screens.forEach((s, i) => {
    if (!s || typeof s !== 'object' || !Array.isArray(s.kids)) tolak(`layar ${i + 1} rusak`);
    hasil.screens.push({
      id: teks(s.id, 64, `layar ${i + 1}`), name: teks(s.name, 64, `layar ${i + 1}`) || `Layar${i + 1}`,
      bg: warna(s.bg, `layar ${i + 1} latar`),
      bg2: warna(s.bg2, `layar ${i + 1} gradasi`), arah: s.arah === 'hor' ? 'hor' : 'ver', gbrm: s.gbrm === 'regang' ? 'regang' : 'isi',
      gim: D.EF.gim.includes(s.gim) ? s.gim : '', gimn: bulat(s.gimn ?? 16, 4, 40, `layar ${i + 1} partikel`), gimw: warna(s.gimw, `layar ${i + 1} partikel`),
      gbr: s.gbr && Object.hasOwn(hasil.img || {}, s.gbr) ? s.gbr : '', kids: s.kids.map((k, j) => widget(k, 0, `layar ${i + 1} widget ${j + 1}`)),
    });
  });
  const daftar = (l, n, apa) => { if (l == null) return []; if (!Array.isArray(l) || l.length > n) tolak(`${apa} rusak atau terlalu banyak`); return l; };
  const real = (v, apa) => { const n = Number(v ?? 0); if (!Number.isFinite(n) || Math.abs(n) > 1e6) tolak(`${apa}: harus angka`); return n; };
  hasil.io = daftar(p.io, 32, 'hardware').map((x, i) => {
    const apa = `hardware ${i + 1}`;
    if (!x || !Object.hasOwn(D.IOT, x.t)) tolak(`${apa}: jenis tidak dikenal`);
    if (!/^\w{1,32}$/.test(x.name)) tolak(`${apa}: nama tidak sah`);
    return { id: teks(x.id, 64, apa), name: x.name, t: x.t, pin: bulat(x.pin ?? -1, -1, 48, `${apa} pin`), balik: !!x.balik, tarik: bulat(x.tarik ?? 0, 0, 2, `${apa} tarik`),
      min: real(x.min, apa), max: real(x.max, apa), awal: typeof x.awal === 'boolean' ? x.awal : real(x.awal, apa), frek: bulat(x.frek ?? 0, 0, 19000, `${apa} frekuensi`) };
  });
  hasil.hub = daftar(p.hub, 200, 'hubungan').map((x, i) => {
    const apa = `hubungan ${i + 1}`;
    if (!x || !Object.hasOwn(D.SAAT, x.ev) || !Object.hasOwn(D.AKSI, x.aksi)) tolak(`${apa}: jenis tidak dikenal`);
    if (!['', '>', '<', '=', undefined].includes(x.op)) tolak(`${apa}: syarat tidak dikenal`);
    return { id: teks(x.id, 64, apa), dari: teks(x.dari, 64, apa), ev: x.ev, ke: teks(x.ke, 64, apa), aksi: x.aksi, op: x.op || '', amb: real(x.amb, apa), val: real(x.val, apa),
      fmt: teks(x.fmt, 200, apa), des: bulat(x.des ?? 0, 0, 3, `${apa} desimal`), sk: !!x.sk };
  });
  let sisa = 200000;
  hasil.logika = daftar(p.logika, 32, 'logika').map((x, i) => {
    if (!x || !/^(?!ui[_.].*c$)[a-z0-9_-]{1,40}\.(?:lua|c)$/i.test(x.nama)) tolak(`logika ${i + 1}: nama berkas tidak sah`);
    const isi = teks(x.isi, 65536, x.nama);
    if ((sisa -= isi.length) < 0) tolak('logika terlalu panjang');
    return { nama: x.nama, isi };
  });
  return hasil;
}

/* ---------- proyek acak: tiap jenis widget dengan isian acak ---------- */
function acak(benih) {
  const { T, S, mk, uid } = D, proj = D.ambil();
  const rnd = () => { benih = (benih * 1103515245 + 12345) % 2147483648; return benih / 2147483648; };
  const r = (a, b) => a + Math.floor(rnd() * (b - a + 1)), satu = l => l[r(0, l.length - 1)], ya = p => rnd() < p;
  const wrn = () => '#' + [0, 0, 0].map(() => r(0, 255).toString(16).padStart(2, '0')).join('');
  proj.screens = Array.from({ length: 6 }, (_, i) => ({ id: uid(), name: 'L' + i, bg: ya(.7) ? wrn() : '', kids: [] }));
  proj.img = { img_a: { w: 1, h: 1 }, img_b: { w: 1, h: 1 } };
  for (const s of proj.screens) {
    if (ya(.5)) { s.bg2 = wrn(); s.arah = satu(['ver', 'hor']); }
    if (ya(.5)) { s.gim = satu(D.EF.gim); s.gimn = r(4, 40); if (ya(.5)) s.gimw = wrn(); }
    if (ya(.4)) { s.gbr = satu(['img_a', 'img_b', 'hilang']); s.gbrm = satu(['isi', 'regang']); }
  }
  const teksAcak = () => satu(['Suhu 26\u00b0C', '', 'a', 'Baris satu\nBaris dua', '"kutip" \\ 100%', 'Teks yang cukup panjang untuk terpotong atau melipat']);
  for (const s of proj.screens) {
    const isi = (l, dalam) => {
      for (let i = 0, n = r(3, 7); i < n; i++) {
        const t = satu(Object.keys(T)), w = mk(t), p = w.p;
        w.x = r(-20, 400); w.y = r(-20, 260);
        if (ya(.6)) { w.w = r(5, 260); w.h = r(5, 180); }
        for (const k of ['text', 'ph']) if (k in p) p[k] = teksAcak();
        for (const k of ['auto', 'chk', 'scroll', 'on', 'one', 'kepala', 'putus', 'panah', 'mendatar', 'zebra', 'arus']) if (k in p) p[k] = ya(.5);
        if (ya(.1)) p.hidden = true;
        if ('val' in p || t === 'chart') { p.min = r(-50, 20); p.max = ya(.1) ? p.min : r(30, 200); }
        if ('val' in p) p.val = r(-80, 250);
        if ('src' in p) p.src = satu(['img_a', 'img_b', 'img_b', 'img_luar']);
        if ('pad' in p) p.pad = r(0, 20);
        if ('color' in p) p.color = wrn();
        if ('opts' in p) { p.opts = satu(['A\nB\nC', 'Satu', 'Senin\nSelasa\nRabu\nKamis']); p.sel = r(0, 3); }
        if (t === 'chart') { p.ctype = satu(['line', 'bar']); p.pts = satu(['20,45,30', '', '1.5,,x,-9', ' 10 , 90 ', '5']); }
        if ('isi' in p) { p.isi = satu(['a|b|c\nd', '', 'Nama|Nilai\nSuhu|26 \u00b0C\n|x\n', 'satu', '|||\n\n"q" \\|%d']); p.lebar = satu(['', '2,1', '0,x,500']); }
        if ('bagi' in p) { p.bagi = satu([0, 1, 4, 10, 99]); p.awas = satu(['', '', 50, -5, 999]); }
        if ('des' in p) { p.des = r(-1, 4); p.satuan = satu(['', '%', '\u00b0C']); p.val = satu([p.val, 12.345, -0.04]); }
        if ('langkah' in p) p.langkah = satu([0, 1, 0.5]);
        if ('kolom' in p) p.kolom = r(0, 3);
        const ST = ['padam', 'merah', 'kuning', 'hijau', 'kuning_kedip', 'merah_kedip', 'hijau_kedip', '?'];
        for (const k of ['status', 'utara', 'timur', 'selatan', 'barat']) if (k in p) p[k] = satu(ST);
        if ('simbol' in p) p.simbol = satu(['bulat', 'lurus', 'kiri', 'kanan', '?']);
        if ('lampu' in p) {
          for (const k of 'UTSB') p['lajur' + k] = satu(['<^ ^ >', '^', '', '<^>', '<^^^^>', '< ^ ^ > > >', ' x  >^ ', '>']);
          p.lampu = satu(['3,1,3,1', '', '331,4,5,6', '3', ',,3,x', '1234567']); p.aktif = r(-1, 27);
        }
        if ('digit' in p) { p.digit = r(0, 5); p.val = satu([-1, 0, 7, 25, 100, 12345]); }
        if ('fase' in p) { p.fase = satu(['A|H5', '', '|\n\n', 'Nama panjang sekali|H20,K3,M37\nB|M5, h9 ,x3,K\nC', p.fase]); p.val = satu([-1, 0, 12.5, 999]); }
        if ('bentuk' in p) { p.bentuk = satu(['datar', 'tegak', 'turun', 'naik', '?']); p.tebal = satu([0, 1, 3, 12, 99]); }
        if ('tgl' in p) p.tgl = satu(['2024-02-29', '2023-02-29', '', '2026-12-31', 'x', '1999-1-5']);
        for (const k of ['bg', 'bc', 'tc', 'ic']) if (ya(.4)) w.s[k] = wrn();
        if (ya(.4)) w.s.opa = satu([0, 128, 255, '90', '']);
        if (ya(.4)) w.s.rad = satu([0, 5, 30, 999]);
        if (ya(.4)) w.s.bw = r(0, 6);
        if (ya(.5)) w.s.font = satu(S.find(x => x[0] === 'font')[2])[0];
        if (ya(.4)) w.s.al = satu(['left', 'center', 'right']);
        for (const [k, , j, , b] of S) if (!(k in w.s) && (j !== 'num' || b) && !['font', 'al'].includes(k) && ya(.2)) w.s[k] = j === 'color' ? wrn() : j === 'opa' ? r(0, 255) : j === 'num' ? r(b[0], b[1]) : satu(j)[0];
        if (['obj', 'btn'].includes(t) && ya(.6)) w.s.kc = r(1, 30);
        if (ya(.6)) w.e = { ev: satu(D.EV)[0], go: ya(.8) ? satu(proj.screens).id : satu(['', 'tidakada']), anim: satu(D.AN)[0] };
        l.push(w);
        if (t === 'kb') { const x = s.kids.find(k => k.type === 'ta'); if (x) p.ta = x.id; }
        if (T[t].cont && dalam < 3) isi(w.kids, dalam + 1);
      }
    };
    isi(s.kids, 0);
  }
  /* hubungan acak, termasuk lingkaran, tujuan hilang, dan aksi yang tidak cocok */
  proj.io = Object.keys(D.IOT).map(t => ({ id: uid(), name: 'io_' + t, t, pin: r(0, 48), balik: ya(.3), tarik: r(0, 2), min: r(-20, 0), max: satu([0, 50, 99.5]), awal: t === 'out' ? ya(.5) : r(0, 100), frek: 5000 }));
  const semua = [];
  const kumpul = l => l.forEach(w => { semua.push(w.id); if (w.kids) kumpul(w.kids); });
  proj.screens.forEach(s => kumpul(s.kids));
  proj.hub = Array.from({ length: 60 }, () => {
    const dari = ya(.2) ? satu(proj.io).id : satu(semua), ke = ya(.2) ? satu(proj.io).id : ya(.04) ? satu(proj.screens).id : ya(.03) ? 'hilang' : satu(semua), b = D.ujung(ke), a = D.ujung(dari);
    const cocok = b ? D.aksiUntuk(b) : [];
    return { id: uid(), dari, ke, ev: ya(.7) ? 'ubah' : satu(D.saatUntuk(a)), aksi: cocok.length && ya(.95) ? satu(cocok) : satu(Object.keys(D.AKSI)), op: satu(['', '', '>', '<', '=']),
      amb: r(-5, 60), val: satu([-7, 1, 33, 2.5]), fmt: satu(['{}', 'Nilai {} °C', 'tetap', '', '"{}" \\ %d']), des: r(0, 3), sk: ya(.6) };
  });
  /* Textarea yang diisi hubungan saat mulai mengirim event "berubah". Bila event itu pindah layar,
   * layar awalnya memang bukan layar pertama, padahal uji.c mengharapkannya. */
  for (const h of proj.hub) { const t = D.ujung(h.ke); if (t?.t === 'ta' && t.w.e.ev === 'value') t.w.e.go = ''; }
}

/* ---------- jalankan ---------- */
let ver = verArg;
try {
  if (mode === 'json') {
    const p = bersihkan(JSON.parse(fs.readFileSync(0, 'utf8')));
    D.pasang(p);
    ver = p.ver;
  } else {
    D.sample();
    if (mode === 'semua') {
      const { T, mk, uid } = D, proj = D.ambil();
      const t = { id: uid(), name: 'All', bg: '', kids: [] };
      proj.screens.push(t);
      const pan = mk('obj');
      t.kids.push(pan);
      for (const k of Object.keys(T)) {
        const w = mk(k);
        w.s = { bg: '#112233', opa: 128, rad: 999, bw: 1, bc: '#ff0000', tc: '#00ff00', font: '12', al: 'right', ic: '#abcdef', bg2: '#445566', gd: 'hor', bo: 90, opv: 230, to: 200, ls: 1, sh: 12, shc: '#0000ff', sho: 99, shx: 3, shy: -2, shs: 2, ic2: '#fedcba', kn: '#123456', aw: 7, tr: '#334455', tro: 120, tk: 'riak', an: 'naik', and: 120, gl: 'apung', gt: 900, ni: 'isi', kt: 'ketik' };
        w.e = { ev: 'value', go: proj.screens[0].id, anim: 'fade' };
        (k === 'btn' ? pan.kids : t.kids).push(w);
        if (k === 'kb') w.p.ta = t.kids.find(x => x.type === 'ta').id;
      }
    }
    if (mode === 'logika') {
      const proj = D.ambil(), w = D.mk('label');
      w.name = 'CatatanUji'; proj.screens[0].kids.push(w);
      proj.screens.push({ id: D.uid(), name: 'UTAMA', bg: '', kids: [] }, { id: D.uid(), name: 'utama', bg: '', kids: [] });
      proj.io = [{ id: 'iouji', name: 'uji_io', t: 'ser', min: 0, max: 9 }];
      proj.logika = [{ nama: 'a.lua', isi: `-- "kutip" \\ ??= é\nfunction ganda(n)\n\treturn n * 2\nend\nsaat('uji_io', 'ubah', function(v) tulis('CatatanUji', 'é "' .. ganda(v) .. '" ??= \\\\'); catat(teks('CatatanUji')) end)` },
        { nama: 'b.lua', isi: `nanti(100, function() atur('uji_io', 4) end)\nnanti(300, function() buka('utama') end)\n` },
        { nama: 'c.c', isi: `// "kutip" \\ ??= é\nint tiga(int n) { return n * 3; }\nvoid setup() {\n\tcatat("c \\"" + String(tiga(4)) + "\\"", '\\n' == 10);\n}\n` }];
    }
    if (mode === 'acak') acak(Number(process.env.BENIH) || 1);
    D.ambil().ver = ver;
  }
} catch (e) {
  console.error(e instanceof Galat ? 'Proyek ditolak: ' + e.message : 'Proyek tidak bisa dibaca: ' + e.message);
  process.exit(3);
}

const hasil = D.gen();
const proj = D.ambil();
fs.mkdirSync(out, { recursive: true });
for (const f of fs.existsSync(out) ? fs.readdirSync(out) : []) if (/^ui_layar_.*\.c$|^ui_(tabel|logika)\.c$/.test(f)) fs.unlinkSync(path.join(out, f)); // sisa desain sebelumnya
const kode = Object.keys(hasil).filter(f => /\.[ch]$/.test(f));
for (const f of kode) fs.writeFileSync(path.join(out, f), hasil[f]);
/* Satu berkas yang menyertakan semuanya, untuk pemakai yang mengompilasi sekali saja. */
fs.writeFileSync(path.join(out, 'ui_semua.c'), kode.filter(f => f.endsWith('.c')).map(f => `#include "${f}"\n`).join(''));
fs.writeFileSync(path.join(out, 'proyek.json'), JSON.stringify(proj)); // sudah divalidasi pada mode json
fs.writeFileSync(path.join(out, 'layar.json'), JSON.stringify({ ver, w: proj.w, h: proj.h }));
console.log(`ui.c/ui.h (${mode}, LVGL v${ver}, ${proj.w}x${proj.h}) -> ${out}`);

if (mode === 'acak') {
  /* Piksel buatan untuk tiap varian: _a tak tembus, _b tembus pandang. */
  const d = [];
  for (const x of Gambar.varian(proj)) d.push((() => {
    if (x.grad) return Gambar.gambarGradasi(x);
    if (x.kaca) return Gambar.gambarKaca(x, d.find(y => y.v === x.kaca.latar));
    const rgba = new Uint8ClampedArray(x.w * x.h * 4);
    for (let i = 0; i < rgba.length; i += 4) { rgba[i] = i * 7 >> 2; rgba[i + 1] = i / x.w; rgba[i + 2] = 255 - (i >> 5); rgba[i + 3] = x.nama === 'img_b' ? i >> 3 : 255; }
    return { v: x.v, w: x.w, h: x.h, rgba };
  })());
  fs.writeFileSync(path.join(out, 'ui_gambar.c'), Gambar.kodeC(d, ver === '9'));
  fs.writeFileSync(path.join(out, 'gambar.bin'), Gambar.paket(d, ver === '9' ? 16 : 32));
}
else {
  /* Gradasi tidak butuh berkas gambar, jadi bisa dibuat di sini. */
  const d = Gambar.varian(proj).filter(x => x.grad).map(Gambar.gambarGradasi);
  if (d.length) fs.writeFileSync(path.join(out, 'ui_gambar.c'), Gambar.kodeC(d, ver === '9'));
}
