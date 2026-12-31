// Uji area kerja di peramban sungguhan: ukuran kolom dan baris, lalu memindah, mengubah ukuran, dan snap di kanvas.
//   node web/uji_kanvas.mjs [folder foto]
import { uji } from './uji_peramban.mjs';

await uji(1, async ({ cdp, js, sampai, tekan, potret, klik, pasti, tidur, tikus, jendela, siap }) => {
  await jendela(1440, 900);
  /* Setiap garis batas ditarik dengan mouse sungguhan: [garis, area yang diukur, sumbu, arah yang membesarkan]. */
  const titik = s => js(`(()=>{const r=document.querySelector(${JSON.stringify(s)}).getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()`);
  const ukur = (s, y) => js(`document.querySelector(${JSON.stringify(s)}).getBoundingClientRect().${y ? 'height' : 'width'}`);
  const tarik = async (s, y, d) => { const [a, b] = await titik(s); await tikus('mousePressed', a, b); for (const k of [.5, 1]) await tikus('mouseMoved', a + (y ? 0 : d * k), b + (y ? d * k : 0)); await tikus('mouseReleased', a + (y ? 0 : d), b + (y ? d : 0)); };
  const muat = () => js(`document.documentElement.scrollWidth<=innerWidth&&[...document.querySelectorAll('.app,.left,.kode,.kd-kiri,.kd-tengah')].every(e=>!e.offsetParent||(e.scrollWidth<=e.clientWidth+1&&e.scrollHeight<=e.clientHeight+1))`);
  const DESAIN = [['#bKiri', '.left', 0, 1], ['#bKanan', '.right', 0, -1], ['#bPal', '#aPal', 1, 1]];
  const KODEB = [['[data-g=kiri]', '.kd-kiri', 0, 1], ['[data-g=kanan]', '.kd-kanan', 0, -1], ['[data-g=lua]', '.kd-kiri .area', 1, 1], ['[data-g=bawah]', '.kd-log', 1, -1], ['[data-g=temu]', '.kd-temu', 1, 1]];
  await klik('#kd'); await klik('[data-a=baru]'); await js(`[...document.querySelectorAll('dialog[open]')].at(-1).querySelector('[data-d=y]').click()`); await tidur(300); await klik('#kd');
  const cariSemua = async () => { await klik('[data-a=cari]'); await js(`(()=>{const q=document.querySelector('[data-e=cq]');document.querySelector('[data-e=cs]').checked=true;q.value='a';q.dispatchEvent(new Event('input',{bubbles:true}))})()`); };
  const akhir = {};
  await klik('#kd');
  for (const [mode, daftar] of [['kode', KODEB], ['desain', DESAIN]]) {
    if (mode === 'desain') await klik('#kd'); else await cariSemua();
    for (const [s, el, y, arah] of daftar) {
      const a = await ukur(el, y); await tarik(s, y, 40 * arah); const b = await ukur(el, y);
      pasti(Math.abs(b - a - 40) <= 1, `tarik ${s}`, `${a} -> ${b}`); akhir[el] = b;
      await tarik(s, y, 3000 * arah); const m = await muat(), maks = await ukur(el, y); await tarik(s, y, -3000 * arah); const min = await ukur(el, y);
      pasti(m && await muat() && min >= 40 && maks > min, `batas ${s} tidak menghimpit tetangga`, `min ${min} maks ${maks} muat ${m}`);
      await tarik(s, y, (b - min) * arah);
    }
    await potret('ukuran-' + mode);
  }
  await cdp('Page.reload'); await tidur(500); await siap();
  const sama = async d => { for (const [, el, y] of d) if (Math.abs(await ukur(el, y) - akhir[el]) > 2) return el + ' ' + await ukur(el, y) + ' != ' + akhir[el]; return ''; };
  let beda = await sama(DESAIN); pasti(!beda, 'ukuran area designer diingat', beda);
  await tarik('#bKiri', 0, 300); await tarik('#bKanan', 0, -300); const lebar = await ukur('.left', 0);
  await jendela(940, 600); pasti(await muat() && await ukur('.mid', 0) >= 319, 'jendela terkecil tetap muat', await ukur('.mid', 0)); await potret('ukuran-kecil');
  await jendela(1440, 900); pasti(Math.abs(await ukur('.left', 0) - lebar) <= 1, 'ukuran kembali saat jendela membesar', await ukur('.left', 0));
  await klik('#kd'); await tidur(600); await cariSemua(); await tidur(200); beda = await sama(KODEB); pasti(!beda, 'ukuran area kode diingat', beda);
  await klik('[data-a=panel]'); await tarik('[data-g=kiri]', 0, 3000); await klik('[data-a=panel]'); await tidur(200); pasti(await muat() && await ukur('.kd-tengah', 0) >= 299, 'panel kanan muncul lagi tanpa menghimpit', await ukur('.kd-tengah', 0));
  await jendela(940, 600); pasti(await muat(), 'ruang kode muat di jendela terkecil', await js(`JSON.stringify([...document.querySelectorAll('.app,.kode,.kd-kiri,.kd-tengah,.kd-tengah>*,.kd-kanan,.kd-temu')].map(e=>[e.className||e.id,e.offsetWidth,e.offsetHeight,e.scrollWidth-e.clientWidth,e.scrollHeight-e.clientHeight]))`)); await potret('kode-kecil'); await jendela(1440, 900);
  await klik('#kd'); for (const s of ['#bKiri', '#bKanan']) { const [x, y] = await titik(s); for (const n of [1, 2]) { await tikus('mousePressed', x, y, n); await tikus('mouseReleased', x, y, n); } }
  pasti(await ukur('.left', 0) === 250 && await ukur('.right', 0) === 360, 'klik dua kali mengembalikan bawaan');
  await js(`document.querySelector('#bKanan').focus()`); await tekan('ArrowLeft'); pasti(await js(`document.activeElement.id==='bKanan'`) && await ukur('.right', 0) === 380, 'tombol panah mengubah ukuran', await ukur('.right', 0));

  /* ---------- kanvas: memindah, mengubah ukuran, snap ---------- */
  const A = 'lvgl-designer-v1', L = (id, type, x, y, w, h, l = {}) => ({ id, type, name: id, x, y, w, h, p: {}, s: {}, e: { ev: 'none', go: '', anim: 'none' }, ...l });
  const proyek = { ver: '9', w: 480, h: 320, screens: [{ id: 's', name: 'Main', bg: '#ffffff', kids: [
    L('Besar', 'btn', 103, 47, 120, 60), L('Kecil', 'btn', 301, 211, 12, 12), L('Tipis', 'slider', 33, 251, 100, 10),
    L('Panel', 'obj', 257, 23, 200, 120, { p: { pad: 10 }, kids: [L('Anak', 'btn', 7, 9, 50, 24)] })] }] };
  /* Skrip halaman tertutup, jadi keadaan dibaca dari simpanan otomatis dan zoom diatur lewat tombolnya. */
  await js(`window.$=i=>document.getElementById(i);0`);
  const zoomKini = async () => parseInt(await js(`$('zf').textContent`)) / 100;
  const pasang = async (zoom = 1) => {
    await js(`pakai(${JSON.stringify(JSON.stringify(proyek))},'');$('grid').value='10';$('grid').onchange()`);
    /* Turun ke batas bawah 25% dulu supaya langkahnya jatuh tepat di kelipatan 25%. */
    await js(`(()=>{for(let i=0;i<20;i++)$('zo').click();for(let i=0;i<${zoom * 4 - 1};i++)$('zi').click()})()`);
    if (Math.abs(await zoomKini() - zoom) > .001) throw Error('zoom ' + await zoomKini());
  };
  const semua = () => js(`(()=>{simpanKini();const r=[];const j=(l,p)=>l.forEach(w=>{r.push({n:w.name,t:w.type,x:w.x,y:w.y,w:w.w,h:w.h,p});j(w.kids||[],w.name)});JSON.parse(localStorage.getItem('${A}')).proj.screens.forEach(s=>j(s.kids,''));return r})()`);
  const w = async n => (await semua()).find(x => x.n === n);
  const tengah = n => titik(`[data-id="${n}"].w`);
  /* Seret dari titik layar sejauh (dx,dy) piksel desain; `saat` dijalankan sebelum tombol dilepas. */
  const seret = async ([a, b], dx, dy, saat, mod = 0) => { const z = await zoomKini(); await tikus('mousePressed', a, b, 1, mod); for (const k of [.5, 1]) await tikus('mouseMoved', a + dx * z * k, b + dy * z * k, 1, mod); const r = saat && await saat(); await tikus('mouseReleased', a + dx * z, b + dy * z, 1, mod); return r; };
  const teks = () => js(`[...document.querySelectorAll('#pandu text')].map(t=>t.textContent).join('|')`), S = JSON.stringify;
  const kursor = async ([x, y]) => js(`getComputedStyle(document.elementFromPoint(${x},${y})).cursor`);

  for (const z of [1, 2, .5]) {
    await pasang(z); await js(`select('Kecil')`);
    const r = await js(`(()=>{const r=elOf('Kecil').getBoundingClientRect(),k=new Set();for(let i=.5;i<r.width;i++)for(let j=.5;j<r.height;j++)k.add(getComputedStyle(document.elementFromPoint(r.x+i,r.y+j)).cursor);return[...k].join()})()`);
    pasti(/move/.test(r) && !/resize/.test(r), `kotak ukuran tidak menutupi widget kecil, zoom ${z}`, r);
    pasti(await js(`[...document.querySelectorAll('#sel .h')].every(h=>{const r=h.getBoundingClientRect();return document.elementFromPoint(r.x+r.width/2,r.y+r.height/2)===h})`), `delapan kotak ukuran tetap terjangkau, zoom ${z}`);
  }
  await pasang(1); await js(`select('Kecil')`); await seret(await tengah('Kecil'), -40, 30, null, 1); let k = await w('Kecil');
  pasti(k.x === 260 && k.y === 240 && k.w === 12 && k.h === 12, 'widget kecil berpindah tanpa berubah ukuran', S(k)); await potret('kecil');
  await js(`select('Kecil')`); await seret(await titik('#sel .tag'), 50, 0, null, 1); k = await w('Kecil'); pasti(k.x === 310 && k.w === 12, 'memindah lewat label nama', S(k));
  await js(`select('Kecil')`); await seret(await titik('#sel [data-h=se]'), 28, 28, null, 1); k = await w('Kecil'); pasti(k.w === 40 - 0 && k.h === 40 - 0 || k.w > 30 && k.h > 30, 'kotak ukuran luar tetap mengubah ukuran', S(k));

  await pasang(1); /* tengah Besar: x 163, y 77 */
  let t = await seret(await tengah('Kecil'), 163 - 307 + 4, -60, async () => { await potret('snap-tengah'); return teks(); }); k = await w('Kecil');
  pasti(k.x + 6 === 163 && /Tengah Besar/.test(t), 'tengah ke tengah tetangga', S(k) + t); pasti(await js(`!document.querySelector('#pandu').innerHTML`), 'garis pandu hilang setelah dilepas');
  await pasang(1); t = await seret(await tengah('Besar'), 240 - 163 - 5, 160 - 77 + 5, async () => { await potret('snap-layar'); return teks(); }); k = await w('Besar'); pasti(k.x === 180 && k.y === 130 && /Tengah Layar.*Tengah Layar/.test(t), 'tengah layar di dua sumbu', S(k) + t);
  await pasang(1); t = await seret(await tengah('Tipis'), 103 - 33 - 4, -60, teks); k = await w('Tipis'); pasti(k.x === 103 && /Kiri Besar/.test(t), 'tepi ke tepi tetangga', S(k) + t);
  await pasang(1); t = await seret(await tengah('Anak'), 90 - 32 + 3, 50 - 21 - 3, async () => { await potret('snap-induk'); return teks(); }); k = await w('Anak'); const isiP = await js(`(()=>{const c=$('scr').querySelector('.cc[data-c=Panel]');return[c.offsetWidth,c.offsetHeight]})()`);
  pasti(k.p === 'Panel' && Math.abs(k.x + 25 - isiP[0] / 2) <= .5 && Math.abs(k.y + 12 - isiP[1] / 2) <= .5 && /Tengah Panel/.test(t), 'tengah induk', S(k) + S(isiP) + t);
  await pasang(1); await seret(await tengah('Kecil'), 163 - 307 + 4, -60, null, 1); k = await w('Kecil'); pasti(k.x === 160 && k.y === 150, 'Alt melepas snap, grid tetap berlaku', S(k));
  await pasang(1); await tekan('F3'); await seret(await tengah('Kecil'), 163 - 307 + 4, -60); k = await w('Kecil'); pasti(k.x === 160 && await js(`$('snapO').getAttribute('aria-pressed')`) === 'false', 'F3 mematikan snap', S(k)); await tekan('F3');
  await pasang(1); await js(`select('Tipis')`); t = await seret(await titik('#sel [data-h=e]'), 223 - 133 - 5, 0, async () => { await potret('snap-ukuran'); return teks(); }); k = await w('Tipis'); pasti(k.x + k.w === 223 && k.x === 33 && k.h === 10 && /Kanan Besar/.test(t), 'tepi yang diubah ukurannya menempel', S(k) + t);
  await pasang(1); await js(`select('Besar')`); await seret(await titik('#sel [data-h=w]'), 33 - 103 + 4, 0); k = await w('Besar'); pasti(k.x === 33 && k.x + k.w === 223, 'ubah ukuran dari kiri, tepi kanan tetap', S(k));
  await pasang(1); { const a = await tengah('Kecil'), b = await tengah('Panel'), c = await js(`(()=>{const r=$('scr').querySelector('.cc[data-c=Panel]').getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()`); await seret(a, c[0] - a[0] + 3, c[1] - a[1] + 3); k = await w('Kecil'); pasti(k.p === 'Panel' && Math.abs(k.x + 6 - isiP[0] / 2) <= .5 && Math.abs(k.y + 6 - isiP[1] / 2) <= .5, 'masuk ke panel sambil menempel di tengahnya', S(k)); }
  await pasang(1); { const a = await titik('[data-t=led]'), s = await js(`(()=>{const r=$('scr').getBoundingClientRect();return[r.x,r.y]})()`); t = await seret(a, s[0] + 163 + 4 - a[0], s[1] + 200 - a[1], async () => { await potret('snap-baru'); return teks(); }); k = (await semua()).find(x => x.t === 'led'); pasti(k.t === 'led' && k.x + k.w / 2 === 163 && /Tengah Besar/.test(t), 'widget baru dari palet menempel', S(k) + t); }
  await pasang(1); await js(`$('bKanan').focus()`); { const [x, y] = await tengah('Kecil'); await tikus('mousePressed', x, y); await tikus('mouseReleased', x, y); } await tekan('ArrowRight'); k = await w('Kecil'); pasti(k.x > 301, 'tombol panah menggeser widget setelah klik kanvas', S(k));
  await pasang(2); await seret(await tengah('Kecil'), 163 - 307 + 2, -60); k = await w('Kecil'); pasti(k.x + 6 === 163, 'snap pada zoom 200%', S(k));
  await tekan('z', 2); k = await w('Kecil'); pasti(k.x === 301 && k.y === 211, 'satu kali undo mengembalikan posisi', S(k));

  /* ---------- zoom dan geser kanvas ---------- */
  await pasang(1);
  const roda = async (x, y, deltaY, modifiers = 2) => { await cdp('Input.dispatchMouseEvent', { type: 'mouseWheel', x, y, deltaX: 0, deltaY, modifiers }); await tidur(80); };
  const gulir = () => js(`[$('stage').scrollLeft,$('stage').scrollTop]`);
  const dekat = (a, b) => Math.abs(a[0] - b[0]) <= 1.5 && Math.abs(a[1] - b[1]) <= 1.5;
  for (let i = 0; i < 5; i++) await roda(...await tengah('Panel'), -100);
  let c0 = await tengah('Kecil'), z0 = await zoomKini(); pasti(z0 > 2, 'Ctrl+roda memperbesar', z0);
  await roda(...c0, -100); pasti(dekat(await tengah('Kecil'), c0) && await zoomKini() > z0, 'titik di bawah kursor tetap di tempat', S([c0, await tengah('Kecil')]));
  await tikus('mousePressed', ...c0); await tikus('mouseReleased', ...c0); await roda(...c0, 60);
  pasti(await js(`(()=>{const a=$('sel').getBoundingClientRect(),b=document.querySelector('[data-id="Kecil"].w').getBoundingClientRect();return Math.abs(a.x-b.x)<1.5&&Math.abs(a.width-b.width)<1.5})()`), 'bingkai pilihan mengikuti zoom', await js(`$('sel').hidden+' '+$('sel').style.cssText`));
  z0 = await zoomKini(); const g0 = await gulir(); await roda(...c0, -60, 0); await tidur(200); pasti(await zoomKini() === z0 && (await gulir())[1] < g0[1], 'roda tanpa Ctrl tetap menggulir');
  const tombol = async (key, modifiers = 2) => { for (const type of ['keyDown', 'keyUp']) await cdp('Input.dispatchKeyEvent', { type, key, modifiers }); };
  await tombol('1'); const z1 = await zoomKini(); await tombol('+'); const z2 = await zoomKini(); await tombol('-'); await tombol('-'); const z3 = await zoomKini(); await tombol('0'); const z4 = await zoomKini();
  pasti(z1 === 1 && z2 === 1.25 && z3 === .75 && z4 >= 1, 'Ctrl+1, Ctrl++, Ctrl+-, Ctrl+0', S([z1, z2, z3, z4]));
  await pasang(3); const isi0 = S(await semua());
  for (const [nama, button, buttons] of [['tombol tengah', 'middle', 4], ['Spasi+seret', 'left', 1]]) {
    const [x, y] = await titik('#stage'), a = await gulir(), m = (type, x, y) => cdp('Input.dispatchMouseEvent', { type, x, y, button, buttons: type === 'mouseReleased' ? 0 : buttons, clickCount: 1 });
    await cdp('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
    if (button === 'left') await cdp('Input.dispatchKeyEvent', { type: 'keyDown', key: ' ', code: 'Space' });
    await m('mousePressed', x, y); await m('mouseMoved', x - 40, y - 30); await m('mouseReleased', x - 40, y - 30);
    if (button === 'left') await cdp('Input.dispatchKeyEvent', { type: 'keyUp', key: ' ', code: 'Space' });
    const b = await gulir(); pasti(dekat(b, [a[0] + 40, a[1] + 30]) && S(await semua()) === isi0, `${nama} menggeser kanvas, bukan widget`, S([a, b]));
  }
  await potret('zoom');

  /* ---------- hapus layar dari tab ---------- */
  const layarUji = n => ({ id: 'id' + n, name: n, bg: '#ffffff', kids: [L('Tombol' + n, 'btn', 10, 10, 90, 40, { id: 'b' + n, e: { ev: 'click', go: n === 'Dua' ? 'idSatu' : 'idDua', anim: 'none' } })] });
  await js(`pakai(${JSON.stringify(JSON.stringify({ ver: '9', w: 480, h: 320, logika: [{ nama: 'a.lua', isi: "saat('TombolSatu','klik',function() buka('Dua') end)" }], screens: ['Satu', 'Dua', 'Tiga'].map(layarUji) }))},'')`);
  const isiProj = () => js(`(()=>{simpanKini();return JSON.parse(localStorage.getItem('${A}')).proj.screens.map(s=>[s.name,s.kids[0].e.go])})()`);
  const nyala = () => js(`document.querySelector('.tab.on').textContent`);
  const klikNyata = async s => { const p = await titik(s); await tikus('mousePressed', ...p); await tikus('mouseReleased', ...p); await tidur(60); };
  const semula = S(await isiProj()); await potret('tab');
  await klikNyata('[data-sx=idDua]');
  pasti(S(await isiProj()) === S([['Satu', ''], ['Tiga', '']]) && await nyala() === 'Satu', 'tombol × menghapus layar lain dan tautannya, layar aktif tetap', S(await isiProj()));
  pasti(await js(`document.body.innerText.includes('masih dipakai di a.lua')`), 'diberi tahu bila logika masih memakai nama layar');
  await js(`$('undo').click()`); pasti(S(await isiProj()) === semula, 'undo mengembalikan layar dan tautannya', S(await isiProj()));
  await klikNyata('[data-s=idTiga]'); await klikNyata('[data-sx=idTiga]'); pasti(await nyala() === 'Dua', 'layar aktif dihapus: pindah ke sebelahnya', await nyala());
  await klikNyata('[data-sx=idDua]'); pasti(S(await isiProj()) === S([['Satu', '']]) && !await js(`!!document.querySelector('.tabx')`), 'layar terakhir tidak bisa dihapus', S(await isiProj()));
});
