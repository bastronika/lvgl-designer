// Uji halaman simulator: panel "Uji data" dan pilihan layar.
//   node web/uji_simulator.mjs [folder foto]
import { uji } from './uji_peramban.mjs';

await uji(2, async ({ cdp, js, sampai, potret, klik, pasti, tidur, jendela }) => {
  const ser = (name, min, max) => ({ id: name, name, t: 'ser', pin: -1, min, max });
  const banyak = [...['utara', 'timur', 'selatan', 'barat'].flatMap(a => [ser('lampu_' + a, 0, 2), ser('hijau_' + a, 5, 90)]), ser('fase', 1, 4), ser('sisa', 0, 120)];
  const W = (id, type, x, p) => ({ id, name: id, type, x, y: 20, w: 100, h: 30, p, s: {}, e: { ev: 'none', go: '', anim: 'none' } });
  const proyek = io => ({ ver: '9', w: 800, h: 480, io, hub: [], screens: [{ id: 's', name: 'Main', bg: '#ffffff', kids: [W('Teks', 'label', 20, { text: '-', auto: true })] }],
    logika: [{ nama: 'a.lua', isi: `saat('${io.at(-1).name}', 'ubah', function(v) catat('terakhir', v) end)` + (io.length > 5 ? `\nsaat('fase', 'ubah', function(v) catat('fase', v) end)` : '') }] });
  const asal = await js('location.origin');
  const jalan = async io => {
    await cdp('Page.navigate', { url: asal + '/' }); await sampai(`typeof pakai==='function'&&!!document.querySelector('.w')`);
    await js(`pakai(${JSON.stringify(JSON.stringify(proyek(io)))},'');simpanKini()`);
    await cdp('Page.navigate', { url: asal + '/mesin/9/index.html' }); await sampai(`!!document.querySelector('#io .buka')&&!document.getElementById('st')`, 20000);
  };
  const tinggi = () => js(`document.getElementById('io').offsetHeight`), kanvas = () => js(`document.getElementById('canvas').getBoundingClientRect().height`);
  await jendela(1000, 640); await jalan(banyak);
  pasti(await js(`document.querySelector('#io .isi').hidden`) && await tinggi() < 50, 'panel tertutup bila hardware banyak', await tinggi()); const a = await kanvas(); await potret('uji-tutup');
  await klik('#io .buka'); await tidur(100); pasti(await kanvas() < a && await js(`document.querySelectorAll('#io .grup').length`) === 2, 'dibuka, dikelompokkan, kanvas menyesuaikan'); await potret('uji-buka');
  pasti(await js(`document.querySelectorAll('#io input[type=range]').length===5&&document.querySelectorAll('#io .pil').length===5`), 'tombol untuk nilai bulat, slider untuk sisanya');
  await js(`document.querySelector('[aria-label="fase 3"]').click()`); await js(`(()=>{const g=document.querySelector('[aria-label=sisa]');g.value=42;g.oninput()})()`);
  pasti(await sampai(`/fase 3/.test(document.getElementById('log').textContent)&&/terakhir 42/.test(document.getElementById('log').textContent)`), 'nilai sampai ke logika', await js(`document.getElementById('log').textContent`));
  pasti(await js(`document.querySelector('[aria-label="fase 3"]').getAttribute('aria-pressed')==='true'&&document.querySelectorAll('#io .pil [aria-pressed=true]').length===1`), 'pilihan aktif ditandai');
  await cdp('Page.reload'); await tidur(300); await sampai(`!!document.querySelector('#io .isi')`, 20000); pasti(await js(`!document.querySelector('#io .isi').hidden`), 'keadaan buka diingat');
  await js(`localStorage.removeItem('lvgl-designer-v1-uji')`); await jalan([ser('suhu', 0, 100)]); pasti(await js(`!document.querySelector('#io .isi').hidden`), 'langsung terbuka bila hardware sedikit');

  /* ---------- simpanan ---------- */
  { const p = proyek([ser('suhu', 0, 100)]); p.logika[0].isi = `local n = ingat('coba', 7)\ncatat('ingat', n)\nsimpan('coba', n + 1)`;
    await cdp('Page.navigate', { url: asal + '/' }); await sampai(`typeof pakai==='function'&&!!document.querySelector('.w')`); await js(`pakai(${JSON.stringify(JSON.stringify(p))},'');simpanKini()`);
    for (const n of [7, 8]) { await cdp('Page.navigate', { url: asal + '/mesin/9/index.html' }); await tidur(200); pasti(await sampai(`/ingat ${n}/.test(document.getElementById('log')?.textContent)`, 20000), 'simpan dan ingat ' + n, await js(`document.getElementById('log').textContent`)); } }
  /* ---------- gaya dan letak ---------- */
  { const warna = (x, y) => js(`(async()=>{const g=new Image();g.src=potret(0);await g.decode();const c=document.createElement('canvas');c.width=800;c.height=480;const k=c.getContext('2d');k.drawImage(g,0,0,800,480);return[...k.getImageData(${x},${y},1,1).data].slice(0,3).join()})()`);
    const p = proyek([ser('suhu', 0, 100)]); p.screens[0].bg2 = '#0000ff'; p.screens[0].kids.push({ ...W('Kotak', 'obj', 20, { pad: 0 }), s: { bg: '#ffffff', bw: 0, rad: 0 } });
    p.logika[0].isi = `gaya('Main', { bg = '#ff0000' })\ngaya('Kotak', { bg = '#00ff00' })\nletak('Kotak', 300, 200, 200, 100)\nsaat('suhu', 'ubah', function() gaya('Kotak', { salah = 1 }) end)`;
    await cdp('Page.navigate', { url: asal + '/' }); await sampai(`typeof pakai==='function'&&!!document.querySelector('.w')`); await js(`pakai(${JSON.stringify(JSON.stringify(p))},'');simpanKini()`);
    await cdp('Page.navigate', { url: asal + '/mesin/9/index.html' }); await tidur(200); await sampai(`!!document.querySelector('#io .buka')&&!document.getElementById('st')`, 20000);
    const w = [await warna(700, 400), await warna(490, 290)]; pasti(w[0] === '255,0,0' && w[1] === '0,255,0', 'gaya menutupi gradasi, letak memindahkan', w.join(' '));
    await js(`Module._sim_masuk(0,5)`); pasti(await sampai(`/gaya 'salah' tidak dikenal/.test(document.getElementById('log').textContent)`), 'gaya salah ketik dilaporkan'); }
  /* ---------- serial mentah ---------- */
  { const p = proyek([ser('suhu', 0, 100)]); p.logika[0].isi = `serial_buka(1, function(d) terima('suhu', d:byte(-1)) serial_kirim(1, d:reverse()) end, 115200, 18, 17)\nsaat('suhu', 'ubah', function(v) catat('suhu', v) if v == 9 then serial_kirim(0, 'x') end end)`;
    await cdp('Page.navigate', { url: asal + '/' }); await sampai(`typeof pakai==='function'&&!!document.querySelector('.w')`); await js(`pakai(${JSON.stringify(JSON.stringify(p))},'');simpanKini()`);
    await cdp('Page.navigate', { url: asal + '/mesin/9/index.html' }); await tidur(200); await sampai(`!!document.querySelector('#io .buka')&&!document.getElementById('st')`, 20000);
    const h = await js(`(()=>{const k=[];let teks=0;window.serialKeluar=(p,b)=>k.push(p+':'+[...b]);const a=ioKeluar;window.ioKeluar=(...x)=>{teks++;a(...x)};serialMasuk(1,new Uint8Array([0,255,10,42]));return k.join()+' '+teks})()`);
    pasti(h === '1:42,10,255,0 0' && await sampai(`/suhu 42/.test(document.getElementById('log').textContent)`), 'byte mentah masuk dan keluar, terima() tidak dikirim balik', h);
    await js(`serialMasuk(1,new Uint8Array([9]))`); pasti(await sampai(`/serial 0 belum dibuka/.test(document.getElementById('log').textContent)`), 'serial yang belum dibuka dilaporkan'); }
  /* ---------- pilihan layar ---------- */
  const L = (id, bg, kids = []) => ({ id, name: 'L' + id, bg, kids }), tombol = { ...W('Ke3', 'btn', 0, { text: '' }), y: 0, w: 800, h: 480, s: { bg: '#00ff00', bw: 0, rad: 0, sh: 0 }, e: { ev: 'clicked', go: '3', anim: 'none' } };
  await cdp('Page.navigate', { url: asal + '/' }); await sampai(`typeof pakai==='function'&&!!document.querySelector('.w')`);
  await js(`pakai(${JSON.stringify(JSON.stringify({ ver: '9', w: 800, h: 480, screens: [L('1', '#ff0000'), L('2', '#0000ff', [tombol]), L('3', '#ffff00')] }))},'')`);
  await js(`document.querySelector('#tabs [data-s="2"]').click();simpanKini()`); await cdp('Page.navigate', { url: asal + '/mesin/9/index.html' }); await sampai(`!document.getElementById('lyr').hidden&&!document.getElementById('st')`, 20000); await tidur(300);
  const kini = () => js(`document.getElementById('lyrP').value+' '+Module._sim_layar_kini()+' '+document.getElementById('lyrN').textContent`);
  pasti(await kini() === 'L2 1 2 dari 3', 'mulai dari layar yang dibuka di designer', await kini()); await potret('pilih-layar');
  { const [x, y] = await js(`(()=>{const r=document.getElementById('canvas').getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()`); for (const type of ['mouseMoved', 'mousePressed', 'mouseReleased']) { await cdp('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 }); await tidur(80); } }
  pasti(await sampai(`Module._sim_layar_kini()===2&&document.getElementById('lyrP').value==='L3'`, 3000), 'pilihan mengikuti tombol di dalam desain, titik sentuh tetap tepat', await kini());
  await klik('#lyrL'); pasti(await kini() === 'L1 0 1 dari 3', 'berikutnya, kembali ke awal', await kini()); await js(`(()=>{const s=document.getElementById('lyrP');s.value='L3';s.onchange()})()`); pasti(await kini() === 'L3 2 3 dari 3', 'pilih dari daftar', await kini());
  await js(`dispatchEvent(new StorageEvent('storage',{key:'lvgl-designer-v1'}))`); await tidur(900); pasti(await kini() === 'L3 2 3 dari 3', 'layar pilihan bertahan saat desain berubah', await kini());
  pasti(await js(`document.documentElement.scrollHeight<=innerHeight&&document.getElementById('canvas').getBoundingClientRect().bottom<=innerHeight+1`), 'kanvas tetap muat');
});
