// Uji rapikan() di index.html: proyek sah tidak berubah hasilnya, isian jahat dibuang.
//   node mesin/uji_berkas.js
const fs = require('fs'), path = require('path'), assert = require('assert');
const html = fs.readFileSync(path.join(__dirname, '..', 'index.html'), 'utf8').replace(/\r\n/g, '\n');
const js = html.split('<script>').pop().split('</script>')[0].trim().replace(/^\{/, '').replace(/\}\s*$/, '');
const awal = js.split('/* ---------- pointer interaction')[0].replace('const $=i=>document.getElementById(i);', 'const $=()=>({value:"10"});');
const i = js.indexOf('function rapikan(d){'), rapikan = js.slice(i, js.indexOf('\n}\n', i) + 3);
const editor = fs.readFileSync(path.join(__dirname, '..', 'aset', 'editor.js'), 'utf8');
const D = new Function('document', 'Gambar', editor + awal + rapikan + ';return{TEMA,gayaTema,T,mk,gen,sample,rapikan,ambil:()=>proj,pasang:p=>{proj=p}}')({}, require('../aset/gambar.js'));

D.sample();
const p = structuredClone(D.ambil());
for (const t of Object.keys(D.T)) { const w = D.mk(t); w.s = { bg: '#112233', opa: 0, rad: 999, font: '12', al: 'right', ic: '#abcdef' }; p.screens[1].kids.push(w); }
const PNG = 'data:image/png;base64,iVBORw0KGgo=';
p.img = { img_a: { w: 4, h: 4, data: PNG } };
Object.assign(p.screens[0], { bg2: '#112233', arah: 'hor', gbr: 'img_a', gbrm: 'regang' });
p.screens[1].kids.find(w => w.type === 'img').p.src = 'img_a';
const kode = () => Object.entries(D.gen()).filter(([n]) => /\.[ch]$/.test(n)).map(x => x.join('\n')).join('\n');
D.pasang(p); const asli = kode();
D.pasang(D.rapikan(structuredClone(p))); assert.strictEqual(kode(), asli);
assert.deepStrictEqual(D.rapikan({ proj: p }), D.rapikan(p));

assert(asli.includes('img_a_480x320') && asli.includes('LV_GRAD_DIR_HOR'));

/* Logika: nama dan ukuran berkas dibatasi, kembar dibuang, isinya utuh. */
{
  const l = D.rapikan({ ...structuredClone(p), logika: [{ nama: 'a.lua', isi: 'x = 1\r\ny = "\\"' }, { nama: 'A.lua', isi: '' }, { nama: '../b.lua', isi: '' }, { nama: 'c.txt', isi: '' }, null, { nama: 'd.lua', isi: 5 }, { nama: 'e.lua', isi: 'x'.repeat(65537) },
    ...Array.from({ length: 40 }, (_, i) => ({ nama: `n${i}.lua`, isi: '-'.repeat(20000) }))] }).logika;
  assert.deepStrictEqual(D.rapikan({ ...structuredClone(p), logika: ['fase.c', 'ui.c', 'ui_logika.c', 'FASE.C', 'x.cpp'].map(nama => ({ nama, isi: '' })) }).logika.map(x => x.nama), ['fase.c']);
  assert.deepStrictEqual(l[0], { nama: 'a.lua', isi: 'x = 1\ny = "\\"' });
  assert.deepStrictEqual(l.slice(1).map(x => x.nama), Array.from({ length: 9 }, (_, i) => `n${i}.lua`));
  assert.deepStrictEqual(D.rapikan({ ...structuredClone(p), logika: 'x' }).logika, []);
}

/* Dithering: rata-rata tiap baris harus tetap dekat warna aslinya, dan warna tepat tidak berubah. */
{
  const G = require('../aset/gambar.js'), pr = { w: 800, h: 480, img: {} };
  const x = G.gambarGradasi(G.gradasi(pr, { bg: '#14305E', bg2: '#4cc2ea' })), b = G.paket([x], 16), o = b.subarray(16 + 16 + 64);
  assert.strictEqual(x.v, 'grad_14305e_4cc2ea_ver480');
  for (let y = 0; y < 480; y += 7) {
    let r = 0, h = 0, z = 0;
    for (let i = 0; i < 32; i++) { const p = o[(y * 32 + i) * 2] | o[(y * 32 + i) * 2 + 1] << 8; r += p >> 11; h += p >> 5 & 63; z += p & 31; }
    [r / 32 / 31, h / 32 / 63, z / 32 / 31].forEach((v, k) => assert(Math.abs(v * 255 - x.rgba[y * 128 + k]) < 3, `baris ${y}`));
  }
  const rata = G.gambarGradasi(G.gradasi(pr, { bg: '#ff0000', bg2: '#ff0000' })), q = G.paket([rata], 16).subarray(96, 96 + 32 * 480 * 2);
  assert(q.every((v, i) => v === (i & 1 ? 0xF8 : 0)));
}

assert(asli.includes('ui_hub_mulai(IO, 1, HUBUNGAN, 2)'));

/* Tema: teks harus terbaca (kontras 4,5) di atas latar, panel, bilah judul, isian, dan tombol. */
{
  const k = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16)), L = c => c.map(v => (v /= 255) <= .03928 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4).reduce((a, v, i) => a + v * [.2126, .7152, .0722][i], 0);
  const kontras = (a, b) => { const [x, y] = [L(a), L(b)].sort((p, q) => q - p); return (x + .05) / (y + .05); };
  const buruk = [];
  for (const m of Object.values(D.TEMA)) {
    const dasar = [m.bg, m.bg2 || m.bg].map(k), atas = g => [g.bg, g.bg2 || g.bg].flatMap(c => dasar.map(d => d.map((v, i) => v + (k(c)[i] - v) * (g.opa ?? 255) / 255)));
    const cek = (apa, teks, latar) => { const n = Math.min(...latar.map(l => kontras(k(teks), l))); if (n < 4.5) buruk.push(`${m.n} ${apa} ${n.toFixed(2)}`); };
    for (const t of ['tc', 'sub']) { cek(t + ' di latar', m[t], dasar); cek(t + ' di panel', m[t], atas(m.panel)); }
    if (m.kepala) cek('judul', m.kepala.tc, atas(m.kepala));
    cek('isian', m.tc, atas({ ...m.panel, ...m.isian })); cek('tombol', m.btn.tc, atas(m.btn));
  }
  assert.deepStrictEqual(buruk, []);
}

/* Kaca buram: latar polos tetap polos, sudut tembus pandang, tepi tajam menjadi halus. */
{
  const G = require('../aset/gambar.js'), L = { w: 100, h: 60, rgba: new Uint8ClampedArray(100 * 60 * 4) };
  for (let i = 0; i < 6000; i++) L.rgba.set(i % 100 < 50 ? [0, 0, 0, 255] : [255, 255, 255, 255], i * 4);
  const pr = { w: 100, h: 60, img: { g: {} }, screens: [{ gbr: 'g', kids: [{ type: 'obj', x: 10, y: 10, w: 80, h: 40, s: { kc: 4, opa: 0, rad: 12 } }] }] };
  const x = G.varian(pr).pop(), k = G.gambarKaca(x, L), p = (a, b) => k.rgba[(b * 80 + a) * 4];
  assert.strictEqual(x.v, 'kaca_0_0');
  assert(p(5, 20) < 1 && p(75, 20) > 254 && Math.abs(p(39, 20) + p(40, 20) - 255) < 2 && p(36, 20) > 20 && p(43, 20) < 235);
  assert(k.rgba[3] === 0 && k.rgba[(20 * 80 + 40) * 4 + 3] === 255);
  pr.screens[0].gbr = ''; assert(!G.varian(pr).length);
}

const x = '"><img src=x onerror=alert(1)>';
const jahat = D.rapikan({ io: [null, { t: x }, { t: 'out', name: '"<b>', id: x, pin: x }], hub: [null, { ev: x }, { ev: 'ubah', aksi: 'nilai', dari: x }, { ev: 'ubah', aksi: 'teks', dari: 'a', ke: x, op: x, amb: x }], img: { [x]: { w: 1, h: 1, data: PNG }, img_x: { w: 1, h: 1, data: 'data:image/svg+xml;base64,AAAA' + x }, img_y: { w: 1, h: 1, data: PNG + x }, img_z: null }, w: x, h: 1e9, screens: [{ id: x, name: 'a', bg: x, bg2: x, arah: x, gbr: x, gbrm: x, kids: [
  { type: 'btn', id: x, x: x, y: null, w: x, s: { bg: x, font: x, al: x, rad: x }, e: { ev: x, go: x, anim: x }, p: { hidden: 0, asing: x } },
  { type: 'obj', kids: [null, 7, { type: '__proto__' }, { type: 'led', p: { color: x } }] }, { type: 'slider', p: { val: x } }] }] });
assert(!JSON.stringify(jahat).includes('onerror'), JSON.stringify(jahat));
assert.strictEqual(jahat.screens[0].kids[1].kids.length, 1);
assert.deepStrictEqual(Object.keys(jahat.img), []);
for (const r of [null, 7, [], {}, { screens: [] }, { screens: Array(33).fill({}) }]) assert.throws(() => D.rapikan(r));
console.log('LULUS');
