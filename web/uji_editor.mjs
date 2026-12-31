// Uji editor logika di peramban sungguhan: mengetik, saran, lekukan, pencarian, galat, simulator, undo.
//   node web/uji_editor.mjs [folder foto]
import { uji } from './uji_peramban.mjs';

await uji(0, async ({ cdp, js, sampai, tekan, tulis, potret, klik, isi, ED, log, ganti, pasti, tidur }) => {
  await klik('#kd'); pasti(await sampai(`document.querySelectorAll('.kd-kiri [data-b]').length>4`), 'ruang kerja terbuka');
  const berkas = await js(`[...document.querySelectorAll('.kd-kiri [data-b]')].map(b=>b.dataset.b).join()`);
  pasti(/ui\.c/.test(berkas) && /ui_layar_/.test(berkas) && /ui_tabel\.c|ui\.h/.test(berkas), 'kode C per layar', berkas);
  pasti(await js(`document.querySelector('.kd-ed').clientHeight>300&&document.querySelector('.kd-log').clientHeight>100`), 'tata letak'); await potret('kode-c');
  await js(`document.querySelector('.kd-kiri [data-b^="ui_layar"]').click()`);
  pasti(await js(`${ED}.readOnly&&${ED}.value.includes('_screen_init')`), 'kode C hanya bisa dibaca');

  const tambah = async (t, n) => { await klik('[data-a=baru]'); await js(`(()=>{const d=[...document.querySelectorAll('dialog[open]')].at(-1),s=d.querySelector('select'),i=d.querySelector('input');s.value='${t}';s.onchange();if('${n}')i.value='${n}';d.querySelector('[data-d=y]').click()})()`); await tidur(250); };
  await tambah('kosong', 'coba.lua');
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
  await tambah('kosong', 'kedua.lua'); await ganti(`nanti(900, function()\n  local x = nil\n  catat(n > 3, x + 1)\nend)`);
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

  for (const [t, n] of [['fase', 'urutan.lua'], ['mode', 'mode.lua'], ['aman', 'aman.lua']]) await tambah(t, n);
  await sampai(`document.querySelector('.kd-info button').innerText.includes('Tidak ada')`, 1500);
  pasti(await js(`document.querySelector('.kd-kiri [data-b]').dataset.b`) === 'aman.lua', 'pengaman dijalankan pertama'); await potret('templat');
  await js(`[...document.querySelectorAll('.kd-kiri [data-b]')].map(b=>b.dataset.b).filter(b=>b.endsWith('.lua')).length`).then(n => pasti(n >= 4, 'templat ditambahkan', n));

  /* gaya C */
  while (await js(`(()=>{const b=document.querySelector('.kd-kiri [data-b$=".lua"]');b?.click();return !!b})()`)) { await klik('[data-a=hapus]'); await tidur(250); }
  await tambah('kosong', 'ketik'); pasti(await js(`document.querySelector('.kd-kiri .on').dataset.b`) === 'ketik.c', 'berkas baru bergaya C');
  await tulis('void setup() {\nif (1 > 0) {\ncatat("ya");'); pasti(await isi() === 'void setup() {\n  if (1 > 0) {\n    catat("ya");\n  }\n}', 'C: lekukan dan penutup', JSON.stringify(await isi()));
  await ganti(''); await tulis('setiap(100, []() {\n'); pasti(await isi() === 'setiap(100, []() {\n  \n});', 'C: penutup fungsi di dalam kurung', JSON.stringify(await isi()));
  await ganti(''); await tulis('struct A {\nint n;'); pasti(await isi() === 'struct A {\n  int n;\n};', 'C: penutup struct', JSON.stringify(await isi()));
  await ganti(''); await tulis('while (true) {\ntunggu(5);\n'); await tekan('Delete'); await tulis('}'); pasti(/^while \(true\) \{\n  tunggu\(5\);\n\}/.test(await isi()), 'C: } mundur sendiri', JSON.stringify(await isi()));
  await ganti('int a = 1;\nint b = 2;'); await tekan('a', 2); await tekan('/', 2); pasti(await isi() === '// int a = 1;\n// int b = 2;', 'C: komentar', await isi()); await tekan('/', 2); pasti(await isi() === 'int a = 1;\nint b = 2;', 'C: buka komentar', await isi());
  await ganti(''); await tulis('jal'); await tekan('Tab'); pasti(await isi() === 'jalankan()', 'C: saran', await isi());
  await ganti(''); await tulis(`tulis("${label.slice(0, 2)}`); await tidur(100); await tekan('Enter'); pasti((await isi()).includes(label), 'C: saran nama widget', await isi());
  await ganti('int a = 1;\nif (a = 2) {\n}\n'); pasti(await sampai(`document.querySelector('.kd-info button').innerText.includes('ketik.c:2')&&document.querySelector('.kd-info button').innerText.includes("pakai '=='")`), 'C: kesalahan tulisan terlihat', await js(`document.querySelector('.kd-info button').innerText`)); await potret('c-salah');
  await ganti('atur("TidakAda", 1);'); pasti(await sampai(`document.querySelector('.kd-info button').innerText.includes("bernama 'TidakAda'")`), 'C: nama yang tidak ada diperingatkan');
  await ganti(`int n = 0;\nvoid hitung() {\n  n++;\n  tulis("${label}", "ke " + String(n));\n  if (n == 3) catat("tiga", n / 2);\n}\nvoid setup() {\n  setiap(100, hitung);\n  tunggu(900);\n  int kosong[2];\n  catat(n > 3, kosong[n]);\n}\n`);
  await sampai(`document.querySelector('.kd-info button').innerText.includes('Tidak ada')`); pasti(await sampai(`[...document.querySelectorAll('.kd-kiri .kd-f span')].map(x=>x.innerText).join()==='hitung,setup'`), 'C: daftar fungsi');
  await tekan('Enter', 2); pasti(await sampai(`document.querySelector('.kd-isi').innerText.includes('ketik.c:11')`, 20000), 'C: galat saat berjalan', await log()); const lc = await log(); pasti(/tiga 1/.test(lc) && /di luar larik/.test(lc), 'C: catatan simulator', lc); await potret('c-jalan');
  await klik('[data-a=hapus]');
  for (const [t, n] of [['kosong', 'coba.lua'], ['fase', 'urutan2'], ['mode', 'mode2'], ['aman', 'aman2']]) await tambah(t, n);
  await tidur(600); pasti(await sampai(`document.querySelector('.kd-info button').innerText.includes('Tidak ada')&&!document.querySelector('.kd-kiri [data-b$=".c"] em.g')`), 'C: templat tanpa kesalahan', await js(`document.querySelector('.kd-info button').innerText`));
  await js(`document.querySelector('.kd-kiri [data-b="urutan2.c"]').click()`); await tekan('Enter', 2); pasti(await sampai(`document.querySelector('.kd-isi').innerText.includes('fase 0 Hijau')`, 20000), 'C: templat berjalan', await log()); await potret('c-templat');
  await klik('.kd-kanan [data-t=perintah]'); pasti(await js(`document.querySelector('.kd-bantu').innerText.includes('[]() {')`), 'C: bantuan memakai gaya C'); await potret('perintah'); await klik('.kd-kanan [data-t=nama]'); pasti(await js(`document.querySelectorAll('.kd-bantu [data-n]').length`) > 3, 'daftar nama');
  await klik('#kd'); await sampai(`document.querySelector('#kode').hidden`); await tidur(400);
  const disimpan = await js(`JSON.parse(localStorage.getItem('lvgl-designer-v1')).proj.logika.map(l=>l.nama).join()`); pasti(disimpan.includes('coba.lua'), 'tersimpan otomatis', disimpan);
  await cdp('Page.reload'); await tidur(500); await sampai(`document.getElementById('kd')&&document.querySelectorAll('.w').length>0`);
  await klik('#kd'); pasti(await sampai(`!!document.querySelector('.kd-kiri [data-b="coba.lua"]')`), 'kembali setelah dimuat ulang');

});
