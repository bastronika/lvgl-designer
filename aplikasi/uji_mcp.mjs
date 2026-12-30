// Uji ujung ke ujung server MCP pada aplikasi yang sudah dibangun:
//
//   node aplikasi/uji_mcp.mjs [program] [folder tangkapan]
//
// Memakai folder pengaturan sementara, jadi desain dan izin pengguna tidak tersentuh.
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import { createInterface } from 'node:readline';

const dir = import.meta.dirname, exe = process.argv[2] || path.join(dir, 'src-tauri/target/release/bastronika-lvgl-designer' + (process.platform === 'win32' ? '.exe' : ''));
const foto = process.argv[3], tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'lvgl-mcp-'));
const env = { ...process.env, BASTRONIKA_MCP_DIR: path.join(tmp, 'izin'), WEBVIEW2_USER_DATA_FOLDER: path.join(tmp, 'web'), XDG_DATA_HOME: path.join(tmp, 'web') };
const tidur = ms => new Promise(r => setTimeout(r, ms));
let gagal = 0;
const pasti = (ya, apa, isi) => { console.log((ya ? 'ok    ' : 'GAGAL ') + apa); if (!ya) { gagal++; if (isi !== undefined) console.log('      ' + String(isi).slice(0, 400)); } };

const s = spawn(exe, ['mcp'], { env, stdio: ['pipe', 'pipe', 'inherit'] }), tunggu = new Map();
createInterface({ input: s.stdout }).on('line', b => { const j = JSON.parse(b); tunggu.get(j.id)?.(j); });
let n = 0;
const minta = (method, params) => new Promise(r => { tunggu.set(++n, r); s.stdin.write(JSON.stringify({ jsonrpc: '2.0', id: n, method, params }) + '\n'); });
const alat = async (name, args = {}) => { const { result: r } = await minta('tools/call', { name, arguments: args }); return { salah: !!r.isError, t: r.content[0].text, isi: r.content }; };
const ubah = (...operasi) => alat('ubah_desain', { operasi });
const desain = async () => JSON.parse((await alat('baca_desain')).t);

let app;
try {
  const i = await minta('initialize', { protocolVersion: '2025-06-18', capabilities: {}, clientInfo: { name: 'uji', version: '1' } });
  pasti(i.result.serverInfo.name === 'lvgl-designer', 'initialize');
  s.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n');
  let r = await alat('baca_desain');
  pasti(r.salah && /belum diizinkan/.test(r.t), 'ditolak tanpa izin', r.t);

  fs.mkdirSync(env.BASTRONIKA_MCP_DIR, { recursive: true }); fs.writeFileSync(path.join(env.BASTRONIKA_MCP_DIR, 'mcp-izin'), '');
  app = spawn(exe, [], { env, stdio: 'ignore' });
  const jembatan = path.join(env.BASTRONIKA_MCP_DIR, 'mcp-jembatan.json');
  for (let k = 0; k < 100 && !fs.existsSync(jembatan); k++) await tidur(200);
  const { port } = JSON.parse(fs.readFileSync(jembatan, 'utf8'));
  const tanpaToken = await new Promise(ya => { let t = ''; const c = net.connect(port, '127.0.0.1', () => c.write('x'.repeat(64) + '\n{"alat":"baca_desain","arg":{}}\n')); c.on('data', d => t += d); c.on('error', () => {}); c.on('close', () => ya(t)); });
  pasti(tanpaToken === '', 'token salah tidak dijawab', tanpaToken);

  r = await alat('panduan'); pasti(!r.salah && r.t.includes('ubah_desain') && !/undefined|\[object/.test(r.t), 'panduan', r.t);
  const awal = await desain(); pasti(awal.screens.length === 2, 'baca desain');

  r = await ubah({ op: 'tambah_layar', name: 'Musik', bg: '#101826', bg2: '#1d3557', gim: 'bintang' },
    { op: 'tambah', type: 'obj', name: 'Kartu', x: 40, y: 40, w: 400, h: 220, p: { pad: 0 }, kids: [
      { type: 'label', name: 'Judul', x: 20, y: 16, p: { text: 'Volume' }, s: { font: '24' } }, { type: 'slider', name: 'Vol', x: 20, y: 80, w: 340, p: { val: 30 }, s: { ni: 'isi' } }] },
    { op: 'tambah', induk: 'Kartu', type: 'label', name: 'VolTeks', x: 20, y: 110, p: { text: '30%' } },
    { op: 'tambah', induk: 'Kartu', type: 'btn', name: 'Pulang', x: 20, y: 150, w: 140, h: 44, p: { text: 'Kembali' }, e: { ev: 'clicked', go: 'Main', anim: 'right' } },
    { op: 'tema', id: 'malam', latar: false },
    { op: 'ubah', widget: 'Judul', s: { tc: '#ffcc00' } },
    { op: 'tambah_io', t: 'pwm', name: 'Lampu', pin: 17 },
    { op: 'hubungkan', dari: 'Vol', ke: 'VolTeks', aksi: 'teks', fmt: '{}%' }, { op: 'hubungkan', dari: 'Vol', ke: 'Lampu' });
  pasti(!r.salah, 'ubah desain', r.t);
  let d = await desain(); const musik = d.screens[2], kartu = musik?.kids[0];
  pasti(d.terbuka === 'Musik' && kartu?.kids.length === 4 && kartu.kids[0].s.tc === '#ffcc00' && kartu.kids[3].e.go === d.screens[0].id, 'hasil perubahan', JSON.stringify(musik));
  pasti(d.hub.length === awal.hub.length + 2 && d.hub.at(-1).aksi === 'nilai' && d.io.at(-1).pin === 17, 'hubungan dan hardware', JSON.stringify(d.hub));

  const sebelum = JSON.stringify(d);
  for (const [o, pola] of [[{ op: 'ubah', widget: 'Judul', s: { warna: 'x' } }, /pilihan: .*tc/], [{ op: 'ubah', widget: 'Judul', s: { tc: 'red' } }, /#RRGGBB/], [{ op: 'tambah', type: 'tombol' }, /pilihan: obj/],
    [{ op: 'ubah', widget: 'TidakAda', x: 1 }, /tidak ada/], [{ op: 'hubungkan', dari: 'Vol', ke: 'VolTeks', aksi: 'nilai' }, /aksi/], [{ op: 'tambah', type: 'btn', name: 'Judul' }, /sudah dipakai/], [{ op: 'constructor' }, /tidak dikenal/]]) {
    r = await ubah({ op: 'ubah', widget: 'Judul', x: 99 }, o); pasti(r.salah && pola.test(r.t) && /Operasi ke-2/.test(r.t), 'ditolak: ' + JSON.stringify(o), r.t);
  }
  pasti(JSON.stringify(await desain()) === sebelum, 'gagal di tengah tidak mengubah apa pun');

  const gbr = async layar => { const g = await alat('tangkap_layar', layar ? { layar } : {}), b = Buffer.from(g.isi[1]?.data || '', 'base64'); if (foto) fs.writeFileSync(path.join(foto, `mcp-${layar || 'kini'}.png`), b); return { g, b }; };
  const a = await gbr('Musik'), b = await gbr('Main');
  pasti(a.b.readUInt32BE(16) === d.w && a.b.readUInt32BE(20) === d.h && a.b.length > 3000 && !a.b.equals(b.b), 'tangkap layar', a.g.t);
  await ubah({ op: 'proyek', ver: '8' }); const v8 = await gbr('Musik'); pasti(/LVGL 8/.test(v8.g.t) && v8.b.length > 3000, 'tangkap layar LVGL 8', v8.g.t);
  await alat('urungkan'); pasti(JSON.stringify(await desain()) === sebelum, 'urungkan');

  /* logika Lua */
  r = await ubah({ op: 'tulis_logika', nama: 'a.lua', isi: "function dua(n)\n  return n * 2\nend\n" }, { op: 'tulis_logika', nama: 'b.lua', isi: "saat('Vol', 'ubah', function(v) catat('vol', dua(v)) end)\nnanti(300, function() atur('Vol', 21) end)" });
  pasti(!r.salah && (await desain()).logika.map(l => l.nama).join() === 'a.lua,b.lua', 'tulis logika', r.t);
  r = await alat('uji_logika', { detik: 1 }); pasti(!r.salah && /tanpa galat/.test(r.t) && /vol 42/.test(r.t), 'uji logika', r.t);
  r = await ubah({ op: 'tulis_logika', nama: 'c.lua', isi: 'x = 1\nif x then' }); pasti(r.salah && /c\.lua:2:/.test(r.t), 'kesalahan tulisan ditolak', r.t);
  r = await ubah({ op: 'tulis_logika', nama: '../c.lua', isi: '' }); pasti(r.salah, 'nama berkas dibatasi', r.t);
  r = await ubah({ op: 'tulis_logika', nama: 'c.lua', isi: "\nnanti(100, function() atur('Hilang', 1) end)", urutan: 0 }); pasti(!r.salah && /c\.lua:2: .*Hilang/.test(r.t), 'nama hilang diperingatkan', r.t);
  r = await alat('uji_logika', { detik: 1 }); pasti(/BERHENTI/.test(r.t) && /c\.lua:2:/.test(r.t), 'galat logika dilaporkan', r.t);
  r = await alat('lihat_kode', { berkas: 'ui_logika.c' }); pasti(!r.salah && r.t.includes('dua(n)'), 'kode logika', r.t.slice(0, 200));
  const kl = path.join(tmp, 'kode-lua'); r = await alat('simpan_kode', { folder: kl }); pasti(!r.salah && ['ui_lua.c', 'ui_logika.c', 'logika.h'].every(f => fs.existsSync(path.join(kl, f))), 'simpan kode berlogika', r.t);
  await ubah(...['a.lua', 'b.lua', 'c.lua'].map(nama => ({ op: 'hapus_logika', nama }))); pasti(!(await desain()).logika.length, 'hapus logika');

  r = await alat('lihat_kode'); pasti(r.t.includes('ui_Vol = ') && r.t.includes('ui_Lampu') === false && r.t.includes('ui_efek_mulai'), 'lihat kode');
  r = await alat('tambah_gambar', { berkas: path.join(dir, 'src-tauri/icons/128x128.png') }); const nama = r.t.split(' ')[0];
  pasti(!r.salah && /^img_\w+$/.test(nama), 'tambah gambar', r.t);
  r = await ubah({ op: 'tambah', layar: 'Musik', type: 'img', name: 'Logo', x: 380, y: 10, w: 80, h: 80, p: { src: nama } }); pasti(!r.salah, 'pakai gambar', r.t);
  await gbr('Musik');

  const kode = path.join(tmp, 'kode'); r = await alat('simpan_kode', { folder: kode });
  pasti(!r.salah && ['ui.c', 'ui.h', 'ui_gambar.c', 'ui_layar_musik.c', 'ui_tabel.c', 'ui_hubungan.c', 'ui_io.cpp', 'ui_efek.c'].every(f => fs.existsSync(path.join(kode, f))), 'simpan kode', r.t);
  r = await alat('simpan_kode', { folder: kode }); pasti(r.salah && /sudah ada/.test(r.t), 'tidak menimpa kode tanpa izin', r.t);
  r = await alat('simpan_kode', { folder: kode, timpa: true }); pasti(!r.salah, 'menimpa bila diminta', r.t);

  const pr = path.join(tmp, 'uji.json'); d = await desain();
  r = await alat('simpan_proyek', { berkas: pr }); pasti(!r.salah, 'simpan proyek', r.t);
  r = await alat('simpan_proyek', { berkas: path.join(tmp, 'x.exe') }); pasti(r.salah, 'hanya .json');
  await ubah({ op: 'hapus_layar', layar: 'Musik' }); pasti((await desain()).screens.length === 2, 'hapus layar');
  r = await alat('buka_proyek', { berkas: pr }); const e = await desain();
  pasti(!r.salah && JSON.stringify(e.screens) === JSON.stringify(d.screens) && e.img[nama], 'buka proyek', r.t);
  r = await alat('daftar_board'); pasti(!r.salah && JSON.parse(r.t).papan['esp32s3-800x480'], 'daftar board', r.t);
  r = await alat('unggah_ke_board', { port: 'TIDAK-ADA' }); pasti(r.salah && /tidak terdeteksi/.test(r.t), 'port asing ditolak', r.t);
} catch (e) { gagal++; console.log('GAGAL', e); }
s.stdin.end(); app?.kill(); await tidur(1500);
try { fs.rmSync(tmp, { recursive: true, force: true, maxRetries: 10, retryDelay: 300 }); } catch (e) { console.log('sisa di ' + tmp); }
console.log(gagal ? gagal + ' GAGAL' : 'SEMUA LULUS'); process.exit(gagal ? 1 : 0);
