// Uji rapikan() di index.html: proyek sah tidak berubah hasilnya, isian jahat dibuang.
//   node mesin/uji_berkas.js
const fs = require('fs'), path = require('path'), assert = require('assert');
const html = fs.readFileSync(path.join(__dirname, '..', 'index.html'), 'utf8').replace(/\r\n/g, '\n');
const js = html.split('<script>').pop().split('</script>')[0].trim().replace(/^\{/, '').replace(/\}\s*$/, '');
const awal = js.split('/* ---------- pointer interaction')[0].replace('const $=i=>document.getElementById(i);', 'const $=()=>({value:"10"});');
const i = js.indexOf('function rapikan(d){'), rapikan = js.slice(i, js.indexOf('\n}\n', i) + 3);
const D = new Function('document', 'Gambar', awal + rapikan + ';return{T,mk,gen,sample,rapikan,ambil:()=>proj,pasang:p=>{proj=p}}')({}, require('../aset/gambar.js'));

D.sample();
const p = structuredClone(D.ambil());
for (const t of Object.keys(D.T)) { const w = D.mk(t); w.s = { bg: '#112233', opa: 0, rad: 999, font: '12', al: 'right', ic: '#abcdef' }; p.screens[1].kids.push(w); }
const PNG = 'data:image/png;base64,iVBORw0KGgo=';
p.img = { img_a: { w: 4, h: 4, data: PNG } };
Object.assign(p.screens[0], { bg2: '#112233', arah: 'hor', gbr: 'img_a', gbrm: 'regang' });
p.screens[1].kids.find(w => w.type === 'img').p.src = 'img_a';
D.pasang(p); const asli = D.gen()['ui.c'];
D.pasang(D.rapikan(structuredClone(p))); assert.strictEqual(D.gen()['ui.c'], asli);
assert.deepStrictEqual(D.rapikan({ proj: p }), D.rapikan(p));

assert(asli.includes('img_a_480x320') && asli.includes('LV_GRAD_DIR_HOR'));

const x = '"><img src=x onerror=alert(1)>';
const jahat = D.rapikan({ img: { [x]: { w: 1, h: 1, data: PNG }, img_x: { w: 1, h: 1, data: 'data:image/svg+xml;base64,AAAA' + x }, img_y: { w: 1, h: 1, data: PNG + x }, img_z: null }, w: x, h: 1e9, screens: [{ id: x, name: 'a', bg: x, bg2: x, arah: x, gbr: x, gbrm: x, kids: [
  { type: 'btn', id: x, x: x, y: null, w: x, s: { bg: x, font: x, al: x, rad: x }, e: { ev: x, go: x, anim: x }, p: { hidden: 0, asing: x } },
  { type: 'obj', kids: [null, 7, { type: '__proto__' }, { type: 'led', p: { color: x } }] }, { type: 'slider', p: { val: x } }] }] });
assert(!JSON.stringify(jahat).includes('onerror'), JSON.stringify(jahat));
assert.strictEqual(jahat.screens[0].kids[1].kids.length, 1);
assert.deepStrictEqual(Object.keys(jahat.img), []);
for (const r of [null, 7, [], {}, { screens: [] }, { screens: Array(33).fill({}) }]) assert.throws(() => D.rapikan(r));
console.log('LULUS');
