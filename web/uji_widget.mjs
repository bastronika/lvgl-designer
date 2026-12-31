/* Uji widget tambahan (aset/ui_widget.c): pratinjau editor, tampilan LVGL 8 dan 9, sentuhan, logika, dan hubungan.
   node web/uji_widget.mjs [folder potret] */
import { uji } from './uji_peramban.mjs';
const L = (type, name, x, y, w, h, p = {}, s = {}) => ({ id: name, type, name, x, y, w, h, p, s });
const H = (dari, ke, aksi, fmt = '{}') => ({ id: dari + ke, dari, ke, aksi, fmt, ev: 'ubah' });
const WIDGET = [
  L('jarum', 'Ukur', 10, 10, 180, 180, { val: 65, satuan: '%', awas: 80 }), L('jarum', 'Kecil', 200, 10, 100, 100, { val: 3.5, max: 10, des: 1 }, { ic: '#e53935' }),
  L('tabel', 'Data', 310, 10, 280, 150, { isi: 'Nama|Nilai\nSuhu|26 °C\nNama yang panjang sekali|x\n|', lebar: '2,1' }),
  L('qr', 'Kode', 600, 10, 150, 150, { text: 'https://example.com' }),
  L('angka', 'Jumlah', 10, 210, 180, 48, { val: 9.5, max: 11, langkah: 0.5, des: 1, satuan: 'L' }), L('grup', 'Pilih', 10, 270, 260, 48), L('grup', 'Blok', 10, 330, 200, 90, { opts: 'A\nB\nC\nD\nE', kolom: 3, sel: 4 }, { ic: '#137a43' }),
  L('kal', 'Tanggal', 310, 180, 280, 270, { tgl: '2026-12-31' }),
  L('jarum', 'Rapat', 200, 110, 100, 100, { max: 1000, bagi: 20 }), L('garis', 'G1', 610, 180, 170, 20), L('garis', 'G2', 610, 210, 60, 60, { bentuk: 'turun', panah: true }), L('garis', 'G3', 690, 210, 60, 60, { bentuk: 'naik', putus: true, tebal: 4 }), L('garis', 'G4', 760, 210, 20, 100, { bentuk: 'tegak', panah: true }),
  L('label', 'Hasil', 610, 330, 180, 20, { text: '-', auto: true }), L('slider', 'Geser', 610, 400, 160, 10, { val: 20 }),
];
const HUB = [H('Jumlah', 'Hasil', 'teks', 'Isi {} L'), H('Geser', 'Ukur', 'nilai')];
const LOGIKA = [{ nama: 'uji.c', isi: `void setup() {
  saat("Pilih", "ubah", [](int v) { catat("PILIH", v, teks("Pilih")); isi_sel("Data", 3, 0, "Pilihan"); isi_sel("Data", 3, 1, teks("Pilih")); });
  saat("Tanggal", "ubah", [](int v) { catat("TGL", v, teks("Tanggal")); });
  saat("Jumlah", "ubah", [](float v) { catat("JML", String(v, 1)); });
  atur("Kecil", 12);
  gaya("Blok", { .ic = "#aa3300" });
  catat("AWAL", nilai("Ukur"), nilai("Kecil"), nilai("Blok"), teks("Tanggal"), teks("Kode"));
}` }];
await uji(21, async ({ cdp, js, sampai, pasti, potret, tidur, jendela, siap, tikus }) => {
  const asal = await js('location.origin'), daftar = [];
  await jendela(1500, 900);
  /* Peramban tanpa jendela bisa berhenti menggambar; simulator tetap harus berjalan. */
  await cdp('Page.addScriptToEvaluateOnNewDocument', { source: `{const c=new MessageChannel(),q=[];let l=0;c.port1.onmessage=()=>{const t=performance.now();if(t-l<16){c.port2.postMessage(0);return}l=t;for(const f of q.splice(0))f(t)};window.requestAnimationFrame=f=>{q.push(f);if(q.length===1)c.port2.postMessage(0);return 1}}` });
  for (const v of ['9', '8']) {
    await cdp('Page.navigate', { url: asal + '/' }); await siap();
    await js(`localStorage.clear()`); await cdp('Page.navigate', { url: asal + '/' }); await siap();
    const desain = { ver: v, w: 800, h: 480, screens: [{ id: 'l1', name: 'Uji', bg: '#f2f4f6', kids: WIDGET }], hub: HUB, logika: LOGIKA };
    await js(`pakai(${JSON.stringify(JSON.stringify(desain))},'');simpanKini()`); await tidur(300);
    if (v === '9') {
      await potret('widget_editor');
      pasti(await js(`['jarum','tabel','garis','qr','angka','kal','grup'].every(t=>document.querySelector('#pal [data-t="'+t+'"] svg'))`), 'tujuh widget ada di palet');
      const kode = await js(`JSON.stringify(gen())`), k = JSON.parse(kode);
      pasti(k['ui.h'].includes('ui_widget.h') && /UI_JARUM.*\.awas = 80/.test(k['ui_layar_uji.c']) && k['ui.c'].includes('LV_USE_QRCODE'), 'kode ekspor memakai ui_widget');
      const tetap = await js(`(()=>{const a=JSON.parse(gen()['proyek.json']).screens,b=rapikan({proj:JSON.parse(gen()['proyek.json'])}).screens;return JSON.stringify(a)===JSON.stringify(b)&&a[0].kids.find(w=>w.name==='Jumlah').p.val===9.5})()`);
      pasti(tetap, 'simpan lalu buka tidak mengubah isian, desimal tetap ada');
      await js(`document.querySelector('.w[data-id="Ukur"]').dispatchEvent(new PointerEvent('pointerdown',{bubbles:true,button:0,clientX:0,clientY:0,pointerId:1}))`); await js(`dispatchEvent(new PointerEvent('pointerup',{bubbles:true,pointerId:1}))`); await tidur(200);
      pasti(await js(`['p.bagi','p.awas','p.satuan','s.ic','s.tr'].every(k=>document.querySelector('[data-k="'+k+'"]'))`), 'isian jarum ukur muncul di panel');
      await js(`pakaiTema('malam',true)`); await tidur(200); await potret('widget_tema');
      pasti(await js(`JSON.parse(gen()['proyek.json']).screens[0].kids.filter(w=>['jarum','tabel','garis','angka','kal','grup'].includes(w.type)).every(w=>w.s.ic)`), 'tema berlaku untuk widget baru');
      await js(`pakai(${JSON.stringify(JSON.stringify(desain))},'');simpanKini()`); await tidur(200);
    }
    await cdp('Page.navigate', { url: `${asal}/mesin/${v}/index.html` });
    await sampai(`!document.getElementById('st')&&document.getElementById('log').textContent.includes('AWAL')`, 15000); await tidur(500);
    const log = () => js(`document.getElementById('log').textContent`), N = `LVGL ${v}: `;
    pasti(!(await js(`!!document.querySelector('#log .g')`)), N + 'logika tanpa galat', (await log()).slice(0, 500));
    pasti((await log()).includes('AWAL 20 12 4 2026-12-31 https://example.com'), N + 'nilai awal dan hubungan slider ke jarum', (await log()).slice(0, 300));
    await potret('widget_lvgl' + v);
    /* Letak kanvas dibaca tiap kali: panel catatan yang memanjang menggesernya. */
    const ketuk = async (x, y, lama = 90) => {
      const r = JSON.parse(await js(`JSON.stringify(document.getElementById('canvas').getBoundingClientRect())`)), k = r.width / 800, a = r.left + x * k, b = r.top + y * k;
      await cdp('Input.dispatchMouseEvent', { type: 'mouseMoved', x: a, y: b }); await tidur(80); await tikus('mousePressed', a, b); await tidur(lama); await tikus('mouseReleased', a, b); await tidur(200); };
    await ketuk(166, 234); pasti((await log()).includes('JML 10.0'), N + 'tombol tambah', (await log()).slice(-200));
    await ketuk(166, 234, 1100); pasti((await log()).includes('JML 11.0') && !(await log()).includes('JML 11.5'), N + 'ditahan: terus bertambah lalu berhenti di batas', (await log()).slice(-200));
    await ketuk(34, 234); pasti((await log()).trim().endsWith('JML 10.5'), N + 'tombol kurang', (await log()).slice(-200));
    await ketuk(226, 294); pasti((await log()).includes('PILIH 2 Bulan'), N + 'grup tombol', (await log()).slice(-200));
    await ketuk(330, 197); await ketuk(330, 240); const sebelum = await log();
    await ketuk(450, 312); const t = await log(); pasti(/TGL 202611\d\d 2026-11-\d\d/.test(t.slice(sebelum.length)), N + 'kalender: bulan sebelumnya lalu pilih tanggal', t.slice(-200));
    pasti(!(await js(`!!document.querySelector('#log .g')`)), N + 'tetap tanpa galat', (await log()).slice(-400));
    await potret('widget_lvgl' + v + '_sesudah');
  }
});
