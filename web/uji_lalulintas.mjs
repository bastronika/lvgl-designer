/* Uji widget lalu lintas (aset/ui_widget.c): editor, ekspor, LVGL 8 dan 9, logika, dan hubungan.
   node web/uji_lalulintas.mjs [folder potret] */
import { uji } from './uji_peramban.mjs';
const L = (type, name, x, y, w, h, p = {}, s = {}) => ({ id: name, type, name, x, y, w, h, p, s });
const WIDGET = [
  L('sinyal', 'L1', 10, 10, 60, 160, { status: 'merah' }), L('sinyal', 'L2', 80, 10, 60, 160, { status: 'hijau', simbol: 'kiri' }), L('sinyal', 'L3', 150, 10, 60, 160, { status: 'kuning', simbol: 'lurus' }), L('sinyal', 'L4', 220, 10, 150, 60, { status: 'hijau', simbol: 'kanan', mendatar: true }),
  L('pejalan', 'P1', 220, 80, 50, 90, { status: 'merah' }), L('pejalan', 'P2', 280, 80, 50, 90, { status: 'hijau' }),
  L('mundur', 'M1', 10, 180, 120, 90, { val: 25 }), L('mundur', 'M2', 140, 180, 120, 60, { val: 7, digit: 3 }, { ic: '#34c759' }), L('mundur', 'M3', 270, 180, 90, 60, { val: 1000 }),
  L('simpang', 'S1', 390, 10, 200, 200), L('simpang', 'S2', 660, 5, 90, 90, { utara: 'tidak_ada', timur: 'hijau', selatan: 'merah', barat: 'hijau' }),
  L('fase', 'F1', 10, 290, 300, 170, { val: 30 }), L('denah', 'D1', 320, 280, 200, 200), L('denah', 'D2', 530, 150, 260, 320, { lajurU: '', lajurT: '<^ ^', lajurS: '< >', lajurB: '^ ^>', lampu: '0,2,1,31', aktif: 2 }), L('slider', 'Geser', 660, 100, 120, 10, { val: 42 }), L('label', 'Teks', 660, 120, 120, 20, { text: '-', auto: true }),
];
const HUB = [{ id: 'a', dari: 'Geser', ke: 'M1', aksi: 'nilai', fmt: '{}', ev: 'ubah' }, { id: 'b', dari: 'L1', ke: 'Teks', aksi: 'teks', fmt: 'Lampu {}', ev: 'ubah' }, { id: 'c', dari: 'M1', ke: 'F1', aksi: 'nilai', fmt: '{}', ev: 'ubah' }];
const LOGIKA = [{ nama: 'uji.c', isi: `void setup() {
  catat("AWAL", nilai("L1"), teks("L2"), nilai("M1"), nilai("F1"), teks("S1"), teks("S2"));
  nanti(400, []() {
    atur("L1", 3); tulis("L3", "hijau kedip"); tulis("P1", "hijau"); atur("P2", 99);
    tulis("S1", "1313"); isi_sel("S1", 0, 0, "kuning kedip"); atur("M3", -1);
    tulis("F1", "A|H10,K3,M7\\nB|M13,H7"); atur("F1", 5);
    tulis("D1", "131,3,131,3"); isi_sel("D1", 1, 0, "terisi"); isi_sel("D1", 0, 2, "kuning kedip"); isi_sel("D1", 0, 0, "jalan"); atur("D1", 3);
    isi_sel("D2", 1, 1, "terisi"); isi_sel("D2", 3, 0, "terisi"); isi_sel("D2", 2, 0, "jalan"); catat("DENAH", teks("D1"), nilai("D1"), teks("D2"));
    catat("AKHIR", nilai("L1"), teks("L3"), teks("P1"), nilai("P2"), teks("S1"), nilai("F1"));
  });
}` }];
await uji(22, async ({ cdp, js, sampai, pasti, potret, tidur, jendela, siap }) => {
  const asal = await js('location.origin');
  await jendela(1500, 900);
  await cdp('Page.addScriptToEvaluateOnNewDocument', { source: `{const c=new MessageChannel(),q=[];let l=0;c.port1.onmessage=()=>{const t=performance.now();if(t-l<16){c.port2.postMessage(0);return}l=t;for(const f of q.splice(0))f(t)};window.requestAnimationFrame=f=>{q.push(f);if(q.length===1)c.port2.postMessage(0);return 1}}` });
  for (const v of ['9', '8']) {
    await cdp('Page.navigate', { url: asal + '/' }); await siap();
    const desain = { ver: v, w: 800, h: 480, screens: [{ id: 'l1', name: 'Uji', bg: '#f2f4f6', kids: WIDGET }], hub: HUB, logika: LOGIKA };
    await js(`pakai(${JSON.stringify(JSON.stringify(desain))},'');simpanKini()`); await tidur(300);
    if (v === '9') {
      await potret('lalin_editor');
      pasti(await js(`['sinyal','pejalan','mundur','simpang','fase','denah'].every(t=>document.querySelector('#pal [data-t="'+t+'"] svg'))`), 'enam widget ada di palet');
      const k = JSON.parse(await js(`JSON.stringify(gen())`)), c = k['ui_layar_uji.c'];
      pasti(/UI_SINYAL.*UI_HIJAU.*UI_SINYAL_KIRI/.test(c) && c.includes('"3131"') && c.includes('"-313"') && c.includes('UI_FASE'), 'kode ekspor');
      pasti(await js(`(()=>{const a=JSON.parse(gen()['proyek.json']).screens,b=rapikan({proj:JSON.parse(gen()['proyek.json'])}).screens;return JSON.stringify(a)===JSON.stringify(b)})()`), 'simpan lalu buka tidak mengubah isian');
      await js(`document.querySelector('.w[data-id="S1"]').dispatchEvent(new PointerEvent('pointerdown',{bubbles:true,button:0,clientX:0,clientY:0,pointerId:1}))`); await js(`dispatchEvent(new PointerEvent('pointerup',{bubbles:true,pointerId:1}))`); await tidur(200);
      pasti(await js(`['utara','timur','selatan','barat'].every(k=>document.querySelector('select[data-k="p.'+k+'"]'))`), 'pilihan tiap lengan muncul di panel');
    }
    await cdp('Page.navigate', { url: `${asal}/mesin/${v}/index.html` });
    const log = () => js(`document.getElementById('log').textContent`), N = `LVGL ${v}: `;
    await sampai(`!document.getElementById('st')&&document.getElementById('log').textContent.includes('AWAL')`, 15000); await potret('lalin_lvgl' + v);
    await tidur(900);
    pasti((await log()).includes('AWAL 1 hijau 42 42 3131 -313'), N + 'nilai awal dan hubungan berantai', (await log()).slice(0, 300));
    pasti((await log()).includes('AKHIR 3 hijau kedip hijau 0 4313 5'), N + 'diubah dari logika', (await log()).slice(-300));
    pasti((await log()).includes('DENAH 134,33,131,33 3 ,22,11,31'), N + 'denah: lampu, detektor, fase', (await log()).slice(-300));
    pasti(!(await js(`!!document.querySelector('#log .g')`)), N + 'tanpa galat', (await log()).slice(-400));
    /* Lampu hijau kedip pada L3 (180, 143) harus terlihat menyala dan padam. */
    const lihat = new Set();
    for (let i = 0; i < 14; i++) { lihat.add(await js(`(()=>{const c=document.getElementById('canvas'),t=document.createElement('canvas');t.width=c.width;t.height=c.height;const x=t.getContext('2d');x.drawImage(c,0,0);const k=c.width/800,d=x.getImageData(Math.round(180*k),Math.round(143*k),1,1).data;return d[1]>120?'nyala':'padam'})()`)); await tidur(110); }
    pasti(lihat.size === 2, N + 'lampu berkedip', [...lihat].join());
    await potret('lalin_lvgl' + v + '_sesudah');
  }
});
