// Uji editor logika di peramban sungguhan: mengetik, saran, lekukan, pencarian, galat, simulator, undo.
//   node web/uji_editor.mjs [folder foto]
// Butuh web/siapkan.py sudah pernah dijalankan dan Edge atau Chrome. Peramban memakai profil sementara.
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const akar = path.dirname(path.dirname(fileURLToPath(import.meta.url))), foto = process.argv[2];
const P = 8871, C = 9471, tidur = ms => new Promise(r => setTimeout(r, ms));
const peramban = [process.env.PERAMBAN, 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe', 'C:/Program Files/Google/Chrome/Application/chrome.exe', '/usr/bin/google-chrome', '/usr/bin/chromium', '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'].find(p => p && fs.existsSync(p));
if (!peramban) { console.error('Edge atau Chrome tidak ditemukan; isi PERAMBAN'); process.exit(2); }
const profil = fs.mkdtempSync(path.join(os.tmpdir(), 'uji-editor-'));
const server = spawn(process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3'), [path.join(akar, 'web/server.py')], { env: { ...process.env, LVGL_PORT: P, LVGL_HOST: '127.0.0.1' }, stdio: 'ignore' });
const br = spawn(peramban, ['--headless=new', '--remote-debugging-port=' + C, '--user-data-dir=' + profil, '--no-first-run', '--window-size=1440,900', '--force-color-profile=srgb', 'about:blank'], { stdio: 'ignore' });
let gagal = 0, ws;
const galatJs = [];
const pasti = (y, n, x = '') => { console.log((y ? 'ok     ' : 'GAGAL  ') + n + (y ? '' : '  ' + x)); if (!y) gagal++; };
try {
  let t;
  for (let i = 0; i < 100 && !t; i++) { await tidur(100); t = await fetch(`http://127.0.0.1:${C}/json`).then(r => r.json()).then(l => l.find(x => x.type === 'page'), () => null); }
  for (let i = 0; i < 100; i++) { if (await fetch(`http://127.0.0.1:${P}/`).then(r => r.ok, () => false)) break; await tidur(100); }
  ws = new WebSocket(t.webSocketDebuggerUrl); await new Promise(r => ws.onopen = r);
  let id = 0; const tunggu = new Map(), galat = galatJs;
  ws.onmessage = e => { const m = JSON.parse(e.data); if (m.id) { tunggu.get(m.id)(m); tunggu.delete(m.id); } if (m.method === 'Runtime.exceptionThrown') galat.push(m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text); };
  const cdp = (method, params = {}) => new Promise(r => { tunggu.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
  const js = async k => { const r = (await cdp('Runtime.evaluate', { expression: k, awaitPromise: true, returnByValue: true })).result; if (r.exceptionDetails) throw Error(r.exceptionDetails.exception?.description + '\n' + k); return r.result.value; };
  const sampai = async (k, ms = 8000) => { for (const t0 = Date.now(); Date.now() - t0 < ms;) { if (await js(k)) return true; await tidur(50); } return false; };
  const KODE = { Enter: 13, Tab: 9, Escape: 27, ArrowDown: 40, ArrowUp: 38, Home: 36, End: 35, Backspace: 8, ' ': 32, '/': 191 };
  const tekan = async (key, mod = 0) => {
    const o = { key, modifiers: mod, windowsVirtualKeyCode: KODE[key] || key.toUpperCase().charCodeAt(0), code: key === ' ' ? 'Space' : key === '/' ? 'Slash' : key.length === 1 ? 'Key' + key.toUpperCase() : key };
    if (mod === 0 && key === 'Enter') o.text = '\r';
    if (mod === 2 && key === 'z') o.commands = ['undo'];
    if (mod === 2 && key === 'a') o.commands = ['selectAll'];
    await cdp('Input.dispatchKeyEvent', { type: o.text ? 'keyDown' : 'rawKeyDown', ...o }); await cdp('Input.dispatchKeyEvent', { type: 'keyUp', ...o, text: undefined, commands: undefined });
  };
  /* Huruf dikirim sebagai tombol penuh supaya penangan keydown ikut berjalan. */
  const tulis = async s => { for (const c of s) { if (c === '\n') { await tekan('Enter'); continue; } const o = { key: c, text: c, windowsVirtualKeyCode: 0 }; await cdp('Input.dispatchKeyEvent', { type: 'keyDown', ...o }); await cdp('Input.dispatchKeyEvent', { type: 'keyUp', key: c }); } };
  const potret = async n => { if (foto) { fs.mkdirSync(foto, { recursive: true }); fs.writeFileSync(path.join(foto, n + '.png'), Buffer.from((await cdp('Page.captureScreenshot')).result.data, 'base64')); } };
  const klik = s => js(`document.querySelector(${JSON.stringify(s)}).click()`);
  const isi = () => js(`document.querySelector('.kd-ed textarea').value`), ED = `document.querySelector('.kd-ed textarea')`;
  const log = () => js(`document.querySelector('.kd-isi').innerText`);
  const ganti = async s => { await js(`${ED}.focus()`); await tekan('a', 2); await cdp('Input.insertText', { text: s }); };

  await cdp('Runtime.enable'); await cdp('Page.enable');
  await cdp('Page.navigate', { url: `http://127.0.0.1:${P}/` });
  await sampai(`document.getElementById('kd')&&document.querySelectorAll('.w').length>0`);
  await klik('#kd'); pasti(await sampai(`document.querySelectorAll('.kd-kiri [data-b]').length>4`), 'ruang kerja terbuka');
  const berkas = await js(`[...document.querySelectorAll('.kd-kiri [data-b]')].map(b=>b.dataset.b).join()`);
  pasti(/ui\.c/.test(berkas) && /ui_layar_/.test(berkas) && /ui_tabel\.c|ui\.h/.test(berkas), 'kode C per layar', berkas);
  pasti(await js(`document.querySelector('.kd-ed').clientHeight>300&&document.querySelector('.kd-log').clientHeight>100`), 'tata letak'); await potret('kode-c');
  await js(`document.querySelector('.kd-kiri [data-b^="ui_layar"]').click()`);
  pasti(await js(`${ED}.readOnly&&${ED}.value.includes('_screen_init')`), 'kode C hanya bisa dibaca');

  const tambah = async (t, n) => { await klik('[data-a=baru]'); await js(`(()=>{const d=[...document.querySelectorAll('dialog[open]')].at(-1),s=d.querySelector('select'),i=d.querySelector('input');s.value='${t}';s.onchange();if('${n}')i.value='${n}';d.querySelector('[data-d=y]').click()})()`); await tidur(250); };
  await tambah('kosong', 'coba');
  pasti(await js(`document.activeElement===${ED}`) && await js(`document.querySelector('.kd-kiri .on').dataset.b`) === 'coba.lua', 'berkas baru siap diketik');
  const label = await js(`(()=>{const p=JSON.parse(localStorage.getItem('lvgl-designer-v1')).proj;let r;const j=l=>l.forEach(w=>{if(!r&&w.type==='label')r=w.name;if(w.kids)j(w.kids)});p.screens.forEach(s=>j(s.kids));return r})()`);
  await tulis('if 1 > 0 then\ncatat("ya")');
  pasti(await isi() === 'if 1 > 0 then\n  catat("ya")\nend', 'lekukan dan penutup otomatis', JSON.stringify(await isi()));
  await ganti(''); await tulis('while true do\nend'); pasti(/^while true do\nend/.test(await isi()), 'end mundur sendiri', JSON.stringify(await isi()));
  await ganti(''); await tulis('jal'); pasti(await js(`!document.querySelector('.kd-saran').hidden`), 'saran muncul');
  await potret('saran'); await tekan('Tab'); pasti(await isi() === 'jalankan()', 'saran diterima', await isi());
  await tulis('function()\n'); pasti(await isi() === 'jalankan(function()\n  \nend)' || await isi() === 'jalankan(function()\n  )', 'fungsi di dalam kurung', JSON.stringify(await isi()));
  await ganti(''); await tulis(`tulis('${label.slice(0, 2)}`); await tidur(100); pasti(await js(`document.querySelector('.kd-saran').innerText`).then(t => t.includes(label)), 'saran nama widget'); await tekan('Enter'); pasti((await isi()).includes(label), 'nama widget tersisip', await isi());
  await ganti('a = 1\nb = 2'); await tekan('a', 2); await tekan('/', 2); pasti(await isi() === '-- a = 1\n-- b = 2', 'komentar', await isi()); await tekan('/', 2); pasti(await isi() === 'a = 1\nb = 2', 'buka komentar', await isi());
  await tekan('Tab'); pasti(await isi() === '  a = 1\n  b = 2', 'indentasi blok', await isi()); await tekan('Tab', 8); pasti(await isi() === 'a = 1\nb = 2', 'kurangi indentasi');
  await js(`${ED}.setSelectionRange(0,0)`); await tekan('ArrowDown', 1); pasti(await isi() === 'b = 2\na = 1', 'pindah baris', await isi()); await tekan('d', 2); pasti(await isi() === 'b = 2\na = 1\na = 1', 'gandakan baris', await isi());
  await tekan('z', 2); pasti(await isi() === 'b = 2\na = 1', 'undo di editor', await isi());

  await ganti('a = 1\nif a = 2 then\nend\n'); pasti(await sampai(`document.querySelector('.kd-info button').innerText.includes('coba.lua:2')`), 'kesalahan tulisan langsung terlihat', await js(`document.querySelector('.kd-info button').innerText`));
  pasti(await js(`document.querySelector('#kd em')?.className==='g'&&document.querySelectorAll('.kd-no .salah').length===1&&[...document.querySelectorAll('.kd-no div')].every((d,i)=>d.offsetTop===8+i*21)`), 'tanda di tombol dan nomor baris'); await potret('salah');
  await ganti(`atur('TidakAda', 1)`); pasti(await sampai(`document.querySelector('.kd-info button').innerText.includes("bernama 'TidakAda'")`), 'nama yang tidak ada diperingatkan');

  await ganti(`n = 0\nsetiap(100, function()\n  n = n + 1\n  tulis('${label}', 'ke ' .. n)\n  if n == 3 then catat('tiga', n) end\nend)\n`);
  await tambah('kosong', 'kedua'); await ganti(`nanti(900, function()\n  local x = nil\n  catat(n > 3, x + 1)\nend)`);
  await sampai(`document.querySelector('.kd-info button').innerText.includes('Tidak ada')`); await tekan('Enter', 2);
  pasti(await sampai(`document.querySelector('.kd-isi').innerText.includes('kedua.lua:3')`, 20000), 'galat saat berjalan masuk catatan', await log());
  const l = await log(); pasti(/tiga 3/.test(l) && /menghitung dengan nilai nil/.test(l), 'catatan simulator', l); await potret('jalan');
  await js(`document.querySelector('.kd-kiri [data-b="coba.lua"]').click()`); await js(`document.querySelector('.kd-isi .g').click()`);
  pasti(await js(`document.querySelector('.kd-kiri .on').dataset.b==='kedua.lua'&&${ED}.value.slice(${ED}.selectionStart,${ED}.selectionEnd).includes('x + 1')`), 'klik galat menuju barisnya');

  await tekan('f', 2); await js(`(()=>{const q=document.querySelector('[data-e=cq]');document.querySelector('[data-e=cs]').checked=true;q.value='catat';q.dispatchEvent(new Event('input',{bubbles:true}))})()`);
  pasti(/^\d+ temuan/.test(await js(`document.querySelector('[data-e=cn]').textContent`)) && await js(`new Set([...document.querySelectorAll('.kd-temu [data-f]')].map(b=>b.dataset.f)).size`) >= 2, 'cari di semua berkas'); await potret('cari');
  await js(`(()=>{document.querySelector('[data-e=cg]').value='print';document.querySelector('[data-a=gantiSemua]').click()})()`); await tidur(300);
  pasti((await isi()).includes('print(n > 3'), 'ganti di semua berkas', await isi()); await klik('[data-a=cariX]');
  await klik('#undo'); await tidur(300); pasti((await isi()).includes('catat(n > 3'), 'undo desain mengembalikan logika');
  await klik('[data-a=naik]'); await tidur(300); pasti(await js(`document.querySelector('.kd-kiri [data-b]').dataset.b`) === 'kedua.lua', 'urutan berkas');
  await klik('[data-a=hapus]'); await tidur(300); await klik('#undo'); await tidur(300); pasti(await js(`!!document.querySelector('.kd-kiri [data-b="kedua.lua"]')`), 'hapus lalu undo');
  await js(`document.querySelector('.kd-kiri [data-b="kedua.lua"]').click()`); await klik('[data-a=hapus]');

  for (const [t, n] of [['fase', 'urutan'], ['mode', 'mode'], ['aman', 'aman']]) await tambah(t, n);
  await sampai(`document.querySelector('.kd-info button').innerText.includes('Tidak ada')`, 1500);
  pasti(await js(`document.querySelector('.kd-kiri [data-b]').dataset.b`) === 'aman.lua', 'pengaman dijalankan pertama'); await potret('templat');
  await js(`[...document.querySelectorAll('.kd-kiri [data-b]')].map(b=>b.dataset.b).filter(b=>b.endsWith('.lua')).length`).then(n => pasti(n >= 4, 'templat ditambahkan', n));
  await klik('.kd-kanan [data-t=perintah]'); await potret('perintah'); await klik('.kd-kanan [data-t=nama]'); pasti(await js(`document.querySelectorAll('.kd-bantu [data-n]').length`) > 3, 'daftar nama');
  await klik('#kd'); await sampai(`document.querySelector('#kode').hidden`); await tidur(400);
  const disimpan = await js(`JSON.parse(localStorage.getItem('lvgl-designer-v1')).proj.logika.map(l=>l.nama).join()`); pasti(disimpan.includes('coba.lua'), 'tersimpan otomatis', disimpan);
  await cdp('Page.reload'); await tidur(500); await sampai(`document.getElementById('kd')&&document.querySelectorAll('.w').length>0`);
  await klik('#kd'); pasti(await sampai(`!!document.querySelector('.kd-kiri [data-b="coba.lua"]')`), 'kembali setelah dimuat ulang');
  pasti(!galat.length, 'tanpa galat skrip', galat.join('\n').slice(0, 600));
} catch (e) { console.log('GAGAL  ' + e.stack, galatJs.join('\n').slice(0, 800)); gagal++; }
finally {
  ws?.close(); br.kill(); server.kill(); await tidur(500);
  try { fs.rmSync(profil, { recursive: true, force: true }); } catch (e) { /* peramban belum sempat menutup berkasnya */ }
}
console.log(gagal ? gagal + ' GAGAL' : 'SEMUA LULUS');
process.exit(gagal ? 1 : 0);
