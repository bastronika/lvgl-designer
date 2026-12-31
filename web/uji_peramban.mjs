// Alat bersama uji peramban: server dan Edge/Chrome tanpa jendela dengan profil sementara, mouse dan papan ketik sungguhan.
// Butuh web/siapkan.py sudah pernah dijalankan dan Edge atau Chrome (atau isi PERAMBAN).
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const akar = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const tidur = ms => new Promise(r => setTimeout(r, ms));
const peramban = [process.env.PERAMBAN, 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe', 'C:/Program Files/Google/Chrome/Application/chrome.exe', '/usr/bin/google-chrome', '/usr/bin/chromium', '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'].find(p => p && fs.existsSync(p));
if (!peramban) { console.error('Edge atau Chrome tidak ditemukan; isi PERAMBAN'); process.exit(2); }

/* uji(nomor, isi): nomor membedakan port supaya beberapa uji bisa berjalan bersamaan. */
export async function uji(nomor, isiUji) {
const P = 8871 + nomor, C = 9471 + nomor, foto = process.argv[2];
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

  const tikus = (type, x, y, n = 1, modifiers = 0) => cdp('Input.dispatchMouseEvent', { type, x, y, modifiers, button: 'left', buttons: type === 'mouseReleased' ? 0 : 1, clickCount: n });
  const jendela = async (width, height) => { await cdp('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: false }); await tidur(200); };
  const siap = () => sampai(`document.getElementById('kd')&&document.querySelectorAll('.w').length>0`);
  await cdp('Runtime.enable'); await cdp('Page.enable');
  await cdp('Page.navigate', { url: `http://127.0.0.1:${P}/` });
  await siap();
  await isiUji({ cdp, js, sampai, tekan, tulis, potret, klik, isi, ED, log, ganti, pasti, tidur, tikus, jendela, siap });
  pasti(!galat.length, 'tanpa galat skrip', galat.join('\n').slice(0, 600));
} catch (e) { console.log('GAGAL  ' + e.stack, galatJs.join('\n').slice(0, 800)); gagal++; }
finally {
  ws?.close(); br.kill(); server.kill(); await tidur(500);
  try { fs.rmSync(profil, { recursive: true, force: true }); } catch (e) { /* peramban belum sempat menutup berkasnya */ }
}
console.log(gagal ? gagal + ' GAGAL' : 'SEMUA LULUS');
process.exit(gagal ? 1 : 0);
}
