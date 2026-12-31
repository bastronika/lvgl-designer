/* Editor logika (gaya C atau Lua) dan penampil kode C. index.html memanggil BuatEditor() sekali dan
 * memberinya akses ke proyek; keadaan logika sendiri disimpan di proj.logika. */
const LOGIKA_MAKS=32,LOGIKA_MAKS_ISI=65536,LOGIKA_MAKS_TOTAL=200000,LOGIKA_NAMA=/^(?!ui[_.].*c$)[a-z0-9_-]{1,40}\.(?:lua|c)$/i; /* ui_*.c adalah kode C hasil ekspor */

/* Satu daftar untuk bantuan, saran ketik, dan panduan MCP. Harus sama dengan mesin/logika.c.
   Isinya: nama, contoh Lua, penjelasan, contoh gaya C bila tidak cukup dengan mengganti kutipnya. */
const LOGIKA_PERINTAH=[
  ['Baca dan ubah',[
    ['nilai',"nilai('Nama')",'Angka dari widget atau hardware. Saklar, checkbox, dan LED menghasilkan 0 atau 1; kalender menghasilkan 20261231; grup tombol menghasilkan nomor pilihan mulai 0; lampu lalu lintas 0 padam, 1 merah, 2 kuning, 3 hijau, 4 kuning kedip, 5 merah kedip, 6 hijau kedip.'],
    ['nyala',"nyala('Nama')",'true bila nilainya bukan 0.'],
    ['atur',"atur('Nama', 50)",'Ubah nilai. true dan false juga boleh. Hubungan milik tujuannya ikut berjalan.'],
    ['teks',"teks('Nama')",'Teks label, tombol, isian, atau pilihan yang terpilih.'],
    ['tulis',"tulis('Nama', 'Siap')",'Ganti teks label, tombol, isian, atau kode QR, dan seluruh isi tabel atau diagram fase; lampu lalu lintas menerima "hijau" atau "kuning kedip", peta simpang "3131", denah "3,1,331,1"; pada hardware serial, kirim teks itu.'],
    ['isi_sel',"isi_sel('NamaTabel', 1, 0, 'Suhu')",'Isi satu sel tabel: baris, kolom, lalu teksnya. Dihitung dari 0, jadi baris 0 adalah judulnya. Pada peta simpang: nomor lengan searah jarum jam dari atas, 0, lalu statusnya, misalnya "hijau". Pada denah: nomor lengan, nomor lajur dari kiri pengemudi, lalu status lampu, "terisi" atau "kosong" untuk detektor, "jalan" atau "berhenti" untuk penyeberang.'],
    ['tampil',"tampil('Nama', false)",'Tampilkan atau sembunyikan widget.'],
    ['warna',"warna('Nama', '#46c79b')",'Warna LED, tulisan label, atau latar widget lain.'],
    ['gaya',"gaya('Nama', { bg = '#ffffff', tc = '#16232d', rad = 4 })",'Ganti gaya saat berjalan, juga untuk layar. Kunci: bg, bg2, gd, opa, rad, bw, bc, bo, tc, font, ic, ic2, kn, tr, tro. bg menutupi gambar latar; gbr = true menampilkannya lagi.','gaya("Nama", { .bg = "#ffffff", .tc = "#16232d", .rad = 4 });'],
    ['letak',"letak('Nama', 10, 20, 200, 80)",'Pindahkan widget ke x, y; lebar dan tinggi boleh dikosongkan.'],
    ['buka',"buka('NamaLayar')",'Pindah layar.']]],
  ['Peristiwa',[
    ['saat',"saat('Nama', 'klik', function()\n  \nend)","Jalankan fungsi saat 'klik', 'tekan', 'lepas', atau 'ubah'. Pada 'ubah' fungsinya menerima nilai baru. Hardware tidak punya 'klik'.",'saat("Nama", "klik", []() {\n  \n});'],
    ['saat_galat',"saat_galat(function()\n  \nend)",'Dijalankan sekali bila logika berhenti karena kesalahan. Taruh keadaan aman di sini, di berkas pertama.','saat_galat([]() {\n  \n});']]],
  ['Waktu (milidetik)',[
    ['jalankan',"jalankan(function()\n  while true do\n    tunggu(1000)\n  end\nend)",'Urutan yang boleh memakai tunggu(), berjalan bersama yang lain.','jalankan([]() {\n  while (true) {\n    tunggu(1000);\n  }\n});'],
    ['tunggu','tunggu(1000)','Jeda di dalam jalankan(). Bagian lain tetap berjalan.'],
    ['setiap',"setiap(1000, function()\n  \nend)",'Ulangi terus. Jeda terpendek 10 ms.','setiap(1000, []() {\n  \n});'],
    ['nanti',"nanti(1000, function()\n  \nend)",'Jalankan sekali setelah jeda.','nanti(1000, []() {\n  \n});'],
    ['henti','henti(id)','Hentikan setiap, nanti, atau jalankan memakai id yang dikembalikannya.'],
    ['waktu','waktu()','Milidetik sejak logika mulai.']]],
  ['Lain-lain',[
    ['simpan',"simpan('nama', 1)",'Simpan angka supaya tetap ada setelah alat dimatikan. Namanya paling panjang 15 huruf.'],
    ['ingat',"ingat('nama', 1)",'Angka yang pernah disimpan; bila belum ada, nilai kedua.'],
    ['serial_buka',"serial_buka(1, function(data)\n  \nend, 115200, 18, 17)",'Terima byte mentah untuk protokol sendiri: nomor serial, fungsi, kecepatan, pin terima, pin kirim. Serial 0 adalah USB, tanpa pin; selama dibuka, baris nama=nilai tidak dikirim.','serial_buka(1, [](String data) {\n  \n}, 115200, 18, 17);'],
    ['serial_kirim',"serial_kirim(1, '\\x01\\x02')",'Kirim byte lewat serial yang sudah dibuka. Di Lua, string.pack dan string.unpack membantu menyusunnya.','uint8_t paket[] = {0x01, 0x02};\nserial_kirim(1, paket, sizeof(paket));'],
    ['terima',"terima('Nama', 20)",'Isi hardware serial seolah nilainya datang dari luar. Hubungan dan saat() miliknya berjalan, tetapi tidak dikirim keluar.'],
    ['catat',"catat('nilai', nilai('Nama'))",'Tulis ke panel Catatan di sini, atau ke serial di board.']]]];
const contohC=p=>p[3]||p[1].replace(/'/g,'"')+(['nilai','nyala','teks','waktu','ingat'].includes(p[0])?'':';');
/* Hanya gaya C, dari mesin/gaya_c.h dan gaya_c.lua. */
const LOGIKA_PERINTAH_C=['Gaya C',[
  ['setup','void setup() {\n  \n}','Dijalankan sekali sesudah semua berkas dibaca. Boleh memakai tunggu().'],
  ['loop','void loop() {\n  tunggu(1000);\n}','Diulang terus sesudah setup(). Boleh memakai tunggu().'],
  ['String','String s = "Suhu " + String(nilai("Nama"), 1) + " C";','Teks yang bisa disambung dengan +. Angka kedua = jumlah desimal. Punya .length() .substring() .indexOf() .toInt() .toFloat() .startsWith() .charAt().'],
  ['format','format("%02d:%02d", menit, detik)','Susun teks seperti printf. snprintf(teks, sizeof(teks), ...) juga bisa.'],
  ['panjang','panjang(DAFTAR)','Banyaknya isi larik, atau panjang teks.'],
  ['constrain','constrain(v, 0, 100)','Batasi nilai. Ada juga min, max, abs, map, random, round, dan fungsi math.h.'],
  ['struct','struct Fase { String nama; int lama; };\nFase FASE[] = { {"Hijau", 5000}, {"Merah", 3000} };','Kelompokkan beberapa data. Isi larik dihitung dari 0.']]];
const LOGIKA_ATURAN_C=`Gaya C: int, float, bool, char, String, uint8_t dan kawan-kawan, const, static, #define NAMA nilai, enum, struct, typedef, larik (dari 0), if, for, while, do, switch, ?:, fungsi biasa, dan fungsi tanpa nama [](int v) { }; [i] menyimpan nilai i saat itu. setup() dan loop() dijalankan sendiri. delay(), millis(), printf(), dan Serial.println() dikenali. Pembagian int membuang desimal, dan 0 berarti salah. Huruf tunggal memakai 'A', teks memakai "A". Belum ada: penunjuk ke variabel biasa, goto, union, class, #if, dan makro dengan isian.`;
const C_KATA=new Set('auto bool break byte case char const continue default do double else enum extern false float for if int long NULL return short signed sizeof static String struct switch true typedef unsigned void while int8_t uint8_t int16_t uint16_t int32_t uint32_t int64_t uint64_t size_t'.split(' '));
const C_BAWAAN='format panjang constrain map min max abs round random floor ceil sqrt pow sin cos tan atan2 fabs strlen strcmp snprintf sprintf atoi atof printf delay millis Serial'.split(' ');
const C_RE=/(\/\/[^\n]*|\/\*[\s\S]*?(?:\*\/|$))|("(?:\\[\s\S]|[^"\\\n])*"?|'(?:\\[\s\S]|[^'\\\n])*'?)|()(0[xX][\da-fA-F]+|\d+\.?\d*(?:[eE][+-]?\d+)?[uUlLfF]*)|(#\s*[a-z]+|[A-Za-z_]\w*)|(\s+)|([\s\S])/g;
const gayaC=n=>/\.c$/i.test(n);
const LUA_KATA=new Set('and break do else elseif end false for function goto if in local nil not or repeat return then true until while'.split(' '));
const LUA_BAWAAN=['string','table','math','ipairs','pairs','tostring','tonumber','type','select','error','assert','next','setmetatable','getmetatable','print'];
const LUA_RE=/(--\[(=*)\[[\s\S]*?(?:\]\2\]|$)|--[^\n]*)|("(?:\\[\s\S]|[^"\\\n])*"?|'(?:\\[\s\S]|[^'\\\n])*'?|\[(=*)\[[\s\S]*?(?:\]\4\]|$))|(0[xX][\da-fA-F]+|\d+\.?\d*(?:[eE][+-]?\d+)?)|([A-Za-z_]\w*)|(\s+)|([\s\S])/g;
/* [jenis, isi, letak]: k komentar, s teks, n angka, w kata kunci, i nama, p tanda */
function tokenC(src){
  const h=[];let m;C_RE.lastIndex=0;
  while((m=C_RE.exec(src))){if(m[6]!==undefined)continue;h.push([m[1]!==undefined?'k':m[2]!==undefined?'s':m[4]!==undefined?'n':m[5]!==undefined?m[5][0]==='#'||C_KATA.has(m[5])?'w':'i':'p',m[0],m.index])}
  return h;
}
const token=(n,src)=>gayaC(n)?tokenC(src):tokenLua(src);
function tokenLua(src){
  const h=[];let m;LUA_RE.lastIndex=0;
  while((m=LUA_RE.exec(src))){if(m[7]!==undefined)continue;h.push([m[1]!==undefined?'k':m[3]!==undefined?'s':m[5]!==undefined?'n':m[6]!==undefined?LUA_KATA.has(m[6])?'w':'i':'p',m[0],m.index])}
  return h;
}
const barisKe=(s,i)=>{let n=1;for(let k=s.indexOf('\n');k>=0&&k<i;k=s.indexOf('\n',k+1))n++;return n};
/* Pesan Lua yang paling sering, dalam bahasa Indonesia; sisanya dibiarkan apa adanya. */
function artiLua(p){
  return[
    [/unfinished string/,'tanda kutip belum ditutup'],[/unfinished long (string|comment)/,'[[ belum ditutup'],
    [/'(\S+)' expected \(to close '(\S+)' at line (\d+)\)/,"kurang '$1' untuk menutup '$2' di baris $3"],
    [/'(\S+)' expected/,"kurang '$1'"],[/<name> expected/,'kurang nama'],[/unexpected symbol/,'tanda tidak pada tempatnya'],[/syntax error/,'kalimat tidak lengkap'],
    [/<eof> expected/,"ada 'end' berlebih atau bagian yang tidak terduga"],[/ near '='/," dekat '='; untuk membandingkan pakai =="],[/near <eof>/,'di akhir berkas'],[/ near /,' dekat '],
    [/attempt to call a nil value/,'memanggil fungsi yang belum ada'],[/attempt to index a nil value/,'mengambil isi dari nil'],
    [/attempt to perform arithmetic on a (\w+) value/,'menghitung dengan nilai $1'],[/attempt to compare (.+)/,'membandingkan $1'],[/attempt to concatenate a (\w+) value/,'menyambung teks dengan nilai $1'],
    [/bad argument #(\d+) to '(\S+)' \((.+)\)/,"isian ke-$1 untuk $2 salah ($3)"],[/ \((?:local|upvalue|field|global|method|constant) '_\w*'\)/,''],[/(\w+) expected, got (\w+)/,'harus $1, bukan $2'],
  ].reduce((t,[a,b])=>t.replace(a,b),p);
}
const pisahGalat=p=>{const m=/^([\w.-]+\.(?:lua|c)):(\d+): ([\s\S]*)$/.exec(p);return m?{nama:m[1],baris:+m[2],pesan:artiLua(m[3])}:{nama:'',baris:0,pesan:artiLua(p)}};

function BuatEditor(P){
  const esc=P.esc,wadah=P.wadah,buat=(t,k,h)=>{const e=document.createElement(t);if(k)e.className=k;if(h)e.innerHTML=h;return e};
  const TINGGI=21;
  wadah.innerHTML=`
<aside class="kd-kiri"><div class="area"><h2>Logika <button class="btn" data-a="baru" title="Tambah berkas logika">Tambah</button></h2><div data-e="lua"></div></div><div class="batas y" data-g="lua"></div><div class="area"><h2>Kode C</h2><div data-e="c"></div></div></aside>
<div class="batas" data-g="kiri"></div>
<div class="kd-tengah">
  <div class="kd-alat"><b data-e="judul"></b><button class="btn" data-a="cari" title="Cari dan ganti (Ctrl+F)">Cari</button><button class="btn" data-a="salin">Salin</button><button class="btn" data-a="ekspor" title="Simpan semua berkas kode C ke folder">Simpan kode C</button><button class="btn" data-a="panel" title="Tampilkan atau sembunyikan simulator">Panel kanan</button><button class="btn pri" data-a="jalan" title="Jalankan di simulator (Ctrl+Enter)">Jalankan</button></div>
  <div class="kd-cari" data-e="cari" hidden><div class="row"><input class="in" data-e="cq" placeholder="Cari" aria-label="Cari" spellcheck="false"><button class="btn" data-a="mundur" title="Sebelumnya (Shift+Enter)" aria-label="Sebelumnya">↑</button><button class="btn" data-a="maju" title="Berikutnya (Enter)" aria-label="Berikutnya">↓</button><input class="in" data-e="cg" placeholder="Ganti dengan" aria-label="Ganti dengan" spellcheck="false"><button class="btn" data-a="ganti">Ganti</button><button class="btn" data-a="gantiSemua">Ganti semua</button><label><input type="checkbox" data-e="cb"> Besar kecil</label><label><input type="checkbox" data-e="cs"> Semua berkas</label><output data-e="cn"></output><button class="btn" data-a="cariX" aria-label="Tutup pencarian">Tutup</button></div><div class="kd-temu" data-e="temu"></div><div class="batas y" data-g="temu"></div></div>
  <div class="kd-ed" data-e="ed"><div class="kd-no" data-e="no" aria-hidden="true"></div><div class="kd-lap" aria-hidden="true"><div class="garis" data-e="garis"></div><div class="garis salah" data-e="garisS" hidden></div><pre data-e="warna"></pre></div><textarea data-e="ta" wrap="off" spellcheck="false" autocapitalize="off" autocomplete="off" aria-label="Isi berkas"></textarea><div class="kd-saran" data-e="saran" role="listbox" hidden></div></div>
  <div class="kd-info"><button data-e="masalah"></button><span data-e="letak"></span></div>
  <div class="batas y" data-g="bawah"></div>
  <div class="kd-log"><header><b>Catatan</b><button class="btn" data-a="logX">Bersihkan</button></header><div class="kd-isi" data-e="log" role="log"></div></div>
</div>
<div class="batas" data-g="kanan"></div>
<div class="kd-kanan"><header><button data-t="sim" aria-pressed="true">Simulator</button><button data-t="perintah" aria-pressed="false">Perintah</button><button data-t="nama" aria-pressed="false">Nama</button></header><div class="kd-sim" data-e="sim"></div><div class="kd-bantu" data-e="perintah" hidden></div><div class="kd-bantu" data-e="nama" hidden></div></div>`;
  const E={};wadah.querySelectorAll('[data-e]').forEach(e=>E[e.dataset.e]=e);
  const ta=E.ta;
  let buka='',kodeC={},sesi=false,modul=null,masalah=[],galatJalan=null,letak={},t0=0,tPeriksa,tC,saran=[],pilih=0,awalS=0,lebar=0;

  const L=()=>P.proj().logika||[],ini=()=>L().find(l=>l.nama===buka),lua=n=>LOGIKA_NAMA.test(n);
  const isi=n=>lua(n)?L().find(l=>l.nama===n)?.isi:kodeC[n];
  /* Nama yang dikenal logika: widget, layar, hardware. */
  function namaDesain(){
    const m=new Map(),p=P.proj();
    for(const s of p.screens)m.set(s.name,{j:'layar',k:'Layar'});
    for(const s of p.screens)P.walk(s.kids,w=>{if(!m.has(w.name)||m.get(w.name).j==='layar')m.set(w.name,{j:'widget',k:P.jenis(w.type)+' · '+s.name})});
    for(const x of p.io||[])m.set(x.name,{j:'io',k:P.jenisIo(x.t)});
    return m;
  }

  /* ---------- pewarnaan ---------- */
  const API=new Map(LOGIKA_PERINTAH.flatMap(g=>g[1]).map(p=>[p[0],p])),PAKAI_NAMA=new Set(['nilai','nyala','atur','teks','tulis','tampil','warna','buka','saat','terima']);
  const isiKutip=s=>/^(['"])([^\\]*)\1$/.exec(s)?.[2];
  function namaDipakai(tk){
    const h=[];
    for(let i=0;i<tk.length-2;i++)if(tk[i][0]==='i'&&PAKAI_NAMA.has(tk[i][1])&&!['.',':'].includes(tk[i-1]?.[1])&&tk[i-1]?.[1]!=='function'&&tk[i+1][1]==='('&&tk[i+2][0]==='s'&&[',',')'].includes(tk[i+3]?.[1])){
      const n=isiKutip(tk[i+2][1]);if(n!==undefined)h.push([i+2,n,tk[i][1]])}
    return h;
  }
  function warnaLogika(src){
    const c1=gayaC(buka),tk=token(buka,src),bawaan=c1?C_BAWAAN:LUA_BAWAAN,nm=namaDesain(),tanda=new Map(namaDipakai(tk).map(([i,n])=>[i,nm.has(n)?'nm':'tk']));
    let o='',a=0;
    tk.forEach(([j,t,i],k)=>{
      const c=tanda.get(k)||(j==='i'?API.has(t)?'api':bawaan.includes(t)?'m':tk[k+1]?.[1]==='('?'f2':'':{k:'c',s:'s',n:'n',w:'k'}[j]);
      if(!c)return;o+=esc(src.slice(a,i))+`<span class="${c}">${esc(t)}</span>`;a=i+t.length});
    return o+esc(src.slice(a));
  }
  function gambar(){
    const v=ta.value,n=v.split('\n').length;
    E.warna.innerHTML=(lua(buka)?warnaLogika(v):buka.endsWith('.json')?esc(v):P.hl(v))+'\n';
    const s=new Map(masalahDi(buka).map(m=>[m.baris,m.awas?'awas':'salah']));
    let h='';for(let i=1;i<=n;i++)h+=`<div${s.has(i)?` class="${s.get(i)}"`:''}>${i}</div>`;
    E.no.innerHTML=h;kursor();
  }
  function gulung(){E.warna.style.transform=`translate(${-ta.scrollLeft}px,${-ta.scrollTop}px)`;E.no.style.transform=`translateY(${-ta.scrollTop}px)`;kursor();tutupSaran()}
  let barisIni=0;
  function kursor(){
    const p=ta.selectionStart,v=ta.value,b=barisKe(v,p),k=p-v.lastIndexOf('\n',p-1);
    E.garis.style.top=8+(b-1)*TINGGI-ta.scrollTop+'px';
    const m=masalahDi(buka).find(x=>!x.awas);E.garisS.hidden=!m;if(m)E.garisS.style.top=8+(m.baris-1)*TINGGI-ta.scrollTop+'px';
    E.no.children[barisIni-1]?.classList.remove('ini');E.no.children[b-1]?.classList.add('ini');barisIni=b;
    E.letak.textContent=`Baris ${b}, kolom ${k}`;
  }

  /* ---------- pemeriksaan ---------- */
  const masalahDi=n=>[...masalah,...(galatJalan?[galatJalan]:[])].filter(m=>m.nama===n);
  async function siap(){
    if(modul)return modul;
    if(!window.PeriksaLua)await new Promise((ok,g)=>{const s=buat('script');s.src='mesin/periksa/periksa.js';s.onload=ok;s.onerror=()=>g(Error('Pemeriksa logika tidak termuat.'));document.head.append(s)});
    return modul=await PeriksaLua({locateFile:f=>'mesin/periksa/'+f});
  }
  /* Kesalahan tulisan satu berkas, atau null. Hanya sesudah siap(). */
  const periksa=(nama,isi)=>{const g=modul?.ccall('periksa','string',['string','string'],[nama,isi]);return g?{...pisahGalat(g),nama}:null};
  function periksaSemua(){
    const nm=namaDesain();masalah=[];
    for(const l of L()){
      const g=periksa(l.nama,l.isi);if(g)masalah.push(g);
      const tk=token(l.nama,l.isi);
      for(const[i,n,f]of namaDipakai(tk)){
        const x=nm.get(n),pesan=!x?`Tidak ada widget, layar, atau hardware bernama '${n}'`:f==='buka'&&x.j!=='layar'?`'${n}' bukan layar`:x.j==='io'&&['teks','tampil','warna'].includes(f)?`'${n}' adalah hardware, bukan widget`:'';
        if(pesan)masalah.push({nama:l.nama,baris:barisKe(l.isi,tk[i][2]),pesan,awas:true})}
    }
    return masalah;
  }
  async function jadwalPeriksa(){
    clearTimeout(tPeriksa);
    tPeriksa=setTimeout(async()=>{
      try{if(L().length)await siap()}catch(e){}
      periksaSemua();P.tanda(masalah.length+(galatJalan?1:0),masalah.some(m=>!m.awas)||!!galatJalan);
      if(!wadah.hidden){daftar();gambar();info()}
    },300);
  }
  function info(){
    const m=masalahDi(buka),a=m.find(x=>!x.awas)||m[0],lain=masalah.find(x=>x.nama!==buka);
    const t=a||lain;E.masalah.className=t?t.awas?'awas':'salah':'';E.masalah.disabled=!t;
    E.masalah.textContent=t?`${t.nama}:${t.baris}  ${t.pesan}`:lua(buka)?'Tidak ada kesalahan tulisan':buka?'Dibuat otomatis dari desain, tidak bisa diubah di sini':'';
    E.masalah.onclick=()=>t&&keBaris(t.nama,t.baris);
  }

  /* ---------- daftar berkas ---------- */
  function fungsi(nama,src){
    const h=[],tk=token(nama,src).filter(t=>t[0]!=='k');
    if(gayaC(nama)){
      let d=0;
      tk.forEach(([j,t,i],k)=>{
        if(j==='p'){if('([{'.includes(t))d++;else if(')]}'.includes(t))d--;return}
        if(d||j!=='i'||tk[k+1]?.[1]!=='('||!k||tk[k-1][0]==='p'&&tk[k-1][1]!=='*')return;
        let e=0,q=k+1;for(;tk[q];q++){if(tk[q][1]==='(')e++;else if(tk[q][1]===')'&&!--e)break}
        if(tk[q+1]?.[1]==='{')h.push([t,barisKe(src,i)])});
      return h;
    }
    tk.forEach((t,i)=>{if(t[1]!=='function'||t[0]!=='w')return;let n='',k=i+1;while(tk[k]&&tk[k][1]!=='('){n+=tk[k][1];k++}
      if(!n&&tk[i-1]?.[1]==='='&&tk[i-2]?.[0]==='i')n=tk[i-2][1];if(n)h.push([n,barisKe(src,t[2])])});
    return h;
  }
  function daftar(){
    const l=L();
    E.lua.innerHTML=l.map((x,i)=>{
      const m=masalahDi(x.nama),on=x.nama===buka;
      return`<button class="kd-b${on?' on':''}${m.length&&m.every(y=>y.awas)?' per':''}" data-b="${esc(x.nama)}"><span>${esc(x.nama)}</span>${m.length?`<em title="${m.length} masalah">${m.length}</em>`:''}</button>`+
        (on?`<div class="kd-atur"><button class="btn" data-a="nama" title="Ganti nama berkas">Nama</button><button class="btn" data-a="naik" title="Jalankan lebih dulu" aria-label="Naikkan urutan"${i?'':' disabled'}>↑</button><button class="btn" data-a="turun" title="Jalankan belakangan" aria-label="Turunkan urutan"${i<l.length-1?'':' disabled'}>↓</button><button class="btn dan" data-a="hapus">Hapus</button></div>`+
          fungsi(x.nama,x.isi).map(([n,b])=>`<button class="kd-b kd-f" data-ke="${b}"><span>${esc(n)}</span><small>${b}</small></button>`).join(''):'')}).join('')||
      '<p class="note">Belum ada logika. Tambah berkas untuk mengatur urutan, mode, atau pengaman.</p>';
    E.c.innerHTML=Object.keys(kodeC).map(n=>`<button class="kd-b${n===buka?' on':''}" data-b="${esc(n)}"><span>${esc(n)}</span></button>`).join('');
  }
  function bukaBerkas(n){
    if(buka)letak[buka]=[ta.scrollTop,ta.selectionStart];
    sesi=false;buka=n;const v=isi(n)??'';
    ta.value=v;ta.readOnly=!lua(n);E.judul.textContent=n||'Kode dan logika';perintahPanel();
    const[g,p]=letak[n]||[0,0];ta.setSelectionRange(p,p);gambar();ta.scrollTop=g;ta.scrollLeft=0;gulung();daftar();info();
  }
  function keBaris(n,b){
    if(n&&n!==buka&&isi(n)!==undefined)bukaBerkas(n);
    const v=ta.value.split('\n');let p=0;for(let i=0;i<b-1&&i<v.length;i++)p+=v[i].length+1;
    ta.focus();ta.setSelectionRange(p,p+(v[b-1]||'').length);ta.scrollTop=Math.max(0,(b-1)*TINGGI-ta.clientHeight/2);gulung();
  }
  /* Dipanggil setiap desain berubah: undo, buka proyek, MCP, atau widget diubah. */
  function segarkan(){
    clearTimeout(tC);jadwalPeriksa();
    if(wadah.hidden)return;
    tC=setTimeout(()=>{
      kodeC=P.gen();
      if(!buka||isi(buka)===undefined){letak={};buka='';bukaBerkas(L()[0]?.nama||'ui.c');return}
      const v=isi(buka);if(ta.value!==v){const p=ta.selectionStart,g=ta.scrollTop;ta.value=v;ta.setSelectionRange(p,p);ta.scrollTop=g;sesi=false}
      daftar();gambar();info();namaPanel()},120);
  }

  /* ---------- mengetik ---------- */
  function sisip(a,b,t){
    ta.focus();ta.setSelectionRange(a,b);
    /* execCommand menjaga riwayat undo milik textarea. */
    if(!(t?document.execCommand('insertText',false,t):a===b||document.execCommand('delete'))){ta.setRangeText(t,a,b,'end');ta.dispatchEvent(new Event('input'))}
  }
  ta.addEventListener('input',()=>{
    const l=ini();if(!l)return;
    if(ta.value.length>LOGIKA_MAKS_ISI||L().reduce((n,x)=>n+(x===l?ta.value.length:x.isi.length),0)>LOGIKA_MAKS_TOTAL){P.toast('Logika terlalu panjang, perubahan dibatalkan');const p=ta.selectionStart;ta.value=l.isi;ta.setSelectionRange(p,p);gambar();return}
    if(!sesi){P.commit();sesi=true}
    l.isi=ta.value;galatJalan=null;P.simpan();
    masalah=masalah.filter(m=>m.nama!==buka);gambar();info();jadwalPeriksa();cariSaran(false);
  });
  ta.addEventListener('blur',()=>{sesi=false;setTimeout(tutupSaran,150)});
  ta.addEventListener('scroll',gulung);
  document.addEventListener('selectionchange',()=>{if(document.activeElement===ta){kursor();if(!E.saran.hidden&&(ta.selectionStart<awalS||ta.selectionStart!==ta.selectionEnd))tutupSaran()}});
  const barisTerpilih=()=>{const v=ta.value,a=v.lastIndexOf('\n',ta.selectionStart-1)+1;let e=ta.selectionEnd;if(e>ta.selectionStart&&v[e-1]==='\n')e--;let b=v.indexOf('\n',e);if(b<0)b=v.length;return[a,b,v.slice(a,b)]};
  function ubahBaris(f){const[a,b,t]=barisTerpilih(),h=t.split('\n').map(f).join('\n');if(h===t)return;const satu=ta.selectionStart===ta.selectionEnd,p=ta.selectionStart;sisip(a,b,h);if(satu){const q=Math.max(a,p+h.length-t.length);ta.setSelectionRange(q,q)}else ta.setSelectionRange(a,a+h.length)}
  function pindahBaris(d){
    const[a,b,t]=barisTerpilih(),v=ta.value;
    if(d<0){if(!a)return;const c=v.lastIndexOf('\n',a-2)+1,x=v.slice(c,a-1);sisip(c,b,t+'\n'+x);ta.setSelectionRange(c,c+t.length)}
    else{if(b>=v.length)return;let c=v.indexOf('\n',b+1);if(c<0)c=v.length;const x=v.slice(b+1,c);sisip(a,c,x+'\n'+t);ta.setSelectionRange(a+x.length+1,a+x.length+1+t.length)}
  }
  ta.addEventListener('keydown',e=>{
    const c=e.ctrlKey||e.metaKey,k=e.key.toLowerCase();
    if(!E.saran.hidden){
      if(k==='arrowdown'||k==='arrowup'){e.preventDefault();pilih=(pilih+(k==='arrowdown'?1:-1)+saran.length)%saran.length;gambarSaran();return}
      if((k==='enter'||k==='tab')&&!c){e.preventDefault();terimaSaran();return}
      if(k==='escape'){e.preventDefault();e.stopPropagation();tutupSaran();return}
    }
    if(c&&k==='g'){e.preventDefault();E.cari.hidden=false;E.cq.value=':';E.cq.focus();hitung();return}
    if(ta.readOnly)return;
    if(c&&(k===' '||e.code==='Space')){e.preventDefault();cariSaran(true);return}
    if(c&&(k==='/'||e.code==='Slash')){e.preventDefault();const g=gayaC(buka)?'//':'--',r=new RegExp('^(\\s*)'+g+' ?'),semua=barisTerpilih()[2].split('\n').every(b=>!b.trim()||r.test(b));ubahBaris(b=>!b.trim()?b:semua?b.replace(r,'$1'):b.replace(/^(\s*)/,'$1'+g+' '));return}
    if(c&&k==='d'){e.preventDefault();const[,b,t]=barisTerpilih();sisip(b,b,'\n'+t);return}
    if(e.altKey&&(k==='arrowup'||k==='arrowdown')){e.preventDefault();pindahBaris(k==='arrowup'?-1:1);return}
    if(k==='tab'&&!c&&!e.altKey){
      e.preventDefault();
      if(e.shiftKey)ubahBaris(b=>b.replace(/^( {1,2}|\t)/,''));
      else if(ta.value.slice(ta.selectionStart,ta.selectionEnd).includes('\n'))ubahBaris(b=>b?'  '+b:b);
      else sisip(ta.selectionStart,ta.selectionEnd,'  ');
      return}
    if(k==='enter'&&!c&&!e.shiftKey&&!e.isComposing){
      e.preventDefault();
      const p=ta.selectionStart,v=ta.value,a=v.lastIndexOf('\n',p-1)+1,b=v.slice(a,p),sp=/^\s*/.exec(b)[0],kode=b.replace(gayaC(buka)?/\/\/.*$/:/--.*$/,'').trimEnd();
      if(gayaC(buka)){barisC(p,v,sp,kode);return}
      const dalam=/(\b(then|do|else|repeat)|\bfunction\b[^()]*\([^()]*\)|[{(])$/.test(kode);
      const sisa=v.slice(ta.selectionEnd,(v.indexOf('\n',ta.selectionEnd)+1||v.length+1)-1);
      sisip(p,ta.selectionEnd,'\n'+sp+(dalam?'  ':''));
      /* Tutup blok baru sekalian bila sesudahnya belum ada penutup dengan lekukan yang sama. */
      if(dalam&&!sisa.trim()&&!/else$/.test(kode)){
        const q=ta.selectionStart,lanjut=ta.value.slice(q).split('\n').slice(1).find(x=>x.trim()),tutup=/\brepeat$/.test(kode)?'until ':/[{(]$/.test(kode)?{'{':'}','(':')'}[kode.at(-1)]:'end'+(/\(\s*function\s*\([^()]*\)$|,\s*function\s*\([^()]*\)$/.test(kode)?')':'');
        const lk=lanjut===undefined?-1:/^\s*/.exec(lanjut)[0].length;
        if(lk<sp.length||(lk===sp.length&&!/^\s*(end|until|else|elseif|[})])/.test(lanjut))){sisip(q,q,'\n'+sp+tutup);ta.setSelectionRange(q,q);kursor()}
      }
      return}
    /* 'end' dan kawan-kawan yang diketik di baris sendiri ikut mundur. */
    if(/^[a-z})]$/i.test(e.key)&&!c&&!e.altKey&&ta.selectionStart===ta.selectionEnd){
      const p=ta.selectionStart,v=ta.value,a=v.lastIndexOf('\n',p-1)+1,b=v.slice(a,p)+e.key,cc=gayaC(buka),m=(cc?/^( {2,})([})])$/:/^( {2,})(end|else|elseif|until|[})])$/).exec(b);
      if(m&&(v[p]===undefined||v[p]==='\n')){const lalu=v.slice(0,Math.max(0,a-1)).split('\n').reverse().find(x=>x.trim())||'',sl=/^\s*/.exec(lalu)[0].length,buka2=cc?/([{(]|\b(case\b.*|default)\s*:)$/.test(lalu.trimEnd()):/(\b(then|do|else|repeat)|\)|[{(])$/.test(lalu.trimEnd())&&/\b(then|do|else|repeat|function)\b|[{(]$/.test(lalu);
        if(m[1].length>=sl+(buka2?2:0)){e.preventDefault();sisip(a,p,b.slice(2))}}
    }
  });

  /* Baris baru pada gaya C: lekukan, dan penutup bila kurungnya belum ditutup. */
  function barisC(p,v,sp,kode){
    const k=/^\s*(case\b.*|default\s*):$/.test(kode),dalam=/[{(]$/.test(kode)||k,sisa=v.slice(ta.selectionEnd,(v.indexOf('\n',ta.selectionEnd)+1||v.length+1)-1);
    sisip(p,ta.selectionEnd,'\n'+sp+(dalam?'  ':''));
    if(!dalam||k)return;
    /* Tanpa isi teks dan huruf, supaya kurung di dalamnya tidak ikut dihitung. */
    const q=ta.selectionStart,polos=kode.replace(/"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,''),n=c=>polos.split(c).length-1;
    /* Kursor di antara { }: penutupnya turun ke baris sendiri. */
    if(/^[)}]/.test(sisa.trim())){sisip(q,q,'\n'+sp);ta.setSelectionRange(q,q);kursor();return}
    if(sisa.trim())return;
    const lanjut=ta.value.slice(q).split('\n').slice(1).find(x=>x.trim()),lk=lanjut===undefined?-1:/^\s*/.exec(lanjut)[0].length;
    if(lk>sp.length||lk===sp.length&&/^\s*[})]/.test(lanjut))return;
    const buka1=n('(')>n(')'),tutup=/\($/.test(kode)?');':'}'+(/^\s*do\s*\{$/.test(kode)?' while ();':buka1?');':/=\s*(\[[^\]]*\]\s*(\([^()]*\))?\s*)?\{$|^\s*(typedef\s+)?(struct|enum)\b[^()]*\{$/.test(kode)?';':'');
    sisip(q,q,'\n'+sp+tutup);ta.setSelectionRange(q,q);kursor();
  }

  /* ---------- saran ---------- */
  function cariSaran(paksa){
    const p=ta.selectionStart,v=ta.value,a=v.lastIndexOf('\n',p-1)+1,b=v.slice(a,p);
    if((gayaC(buka)?/^(?:[^'"]|'[^']*'|"[^"]*")*\/\//:/^(?:[^'"]|'[^']*'|"[^"]*")*--/).test(b)){tutupSaran();return}
    let m=/(\w+)\s*\(\s*(['"])([^'"]*)$/.exec(b),l=[],kata='';
    if(m&&PAKAI_NAMA.has(m[1])){kata=m[3];const f=m[1];l=[...namaDesain()].filter(([,x])=>f==='buka'?x.j==='layar':x.j!=='layar'&&!(x.j==='io'&&['teks','tampil','warna'].includes(f))).map(([n,x])=>[n,x.k])}
    else if((m=/\bsaat\s*\(\s*(['"])([^'"]*)\1\s*,\s*(['"])(\w*)$/.exec(b))){kata=m[4];l=(namaDesain().get(m[2])?.j==='io'?['ubah','tekan','lepas']:['ubah','klik','tekan','lepas']).map(x=>[x,''])}
    else if((b.replace(/\\./g,'').replace(/"[^"]*"|'[^']*'/g,'').match(/['"]/)||[]).length){tutupSaran();return}
    else{
      kata=/[A-Za-z_]\w*$/.exec(b)?.[0]||'';if(!paksa&&kata.length<2||/[.:]$/.test(b.slice(0,b.length-kata.length))){tutupSaran();return}
      const s=new Set();for(const x of L())for(const t of token(x.nama,x.isi))if(t[0]==='i'&&t[1]!==kata)s.add(t[1]);
      l=[...[...API.values()].map(x=>[x[0],x[2].split('. ')[0]]),...[...(gayaC(buka)?C_KATA:LUA_KATA)].map(x=>[x,'']),...(gayaC(buka)?C_BAWAAN:LUA_BAWAAN).map(x=>[x,gayaC(buka)?'bawaan':'Lua']),...[...s].filter(x=>!API.has(x)&&!(gayaC(buka)?C_BAWAAN:LUA_BAWAAN).includes(x)).map(x=>[x,'logika ini'])];
    }
    const r=kata.toLowerCase();
    saran=l.filter(([n])=>n.toLowerCase().includes(r)&&(paksa||n!==kata)).sort((x,y)=>!x[0].toLowerCase().startsWith(r)-!y[0].toLowerCase().startsWith(r)).slice(0,40);
    if(!saran.length){tutupSaran();return}
    awalS=p-kata.length;pilih=0;E.saran.hidden=false;
    if(!lebar){const c=buat('canvas').getContext('2d');c.font=getComputedStyle(ta).font;lebar=c.measureText('0'.repeat(50)).width/50}
    let kol=0;for(const x of v.slice(a,awalS))kol+=x==='\t'?2-kol%2:1;
    gambarSaran();
    const y=8+barisKe(v,p)*TINGGI-ta.scrollTop,h=E.saran.offsetHeight,x=52+6+kol*lebar-ta.scrollLeft;
    E.saran.style.top=(y+h>E.ed.clientHeight&&y-TINGGI-h>0?y-TINGGI-h:y)+'px';E.saran.style.left=Math.max(4,Math.min(x,E.ed.clientWidth-E.saran.offsetWidth-6))+'px';
  }
  function gambarSaran(){E.saran.innerHTML=saran.map(([n,k],i)=>`<div role="option" aria-selected="${i===pilih}" data-i="${i}">${esc(n)}<small>${esc(k)}</small></div>`).join('');E.saran.children[pilih]?.scrollIntoView({block:'nearest'})}
  function tutupSaran(){E.saran.hidden=true}
  function terimaSaran(){
    const n=saran[pilih][0],p=ta.selectionStart;tutupSaran();
    const f=API.has(n)&&ta.value[p]!=='('&&!/['"]/.test(ta.value[awalS-1]||'');
    sisip(awalS,p,n+(f?'()':''));tutupSaran();if(f){const q=ta.selectionStart-1;ta.setSelectionRange(q+(n==='waktu'?1:0),q+(n==='waktu'?1:0))}
  }
  E.saran.addEventListener('pointerdown',e=>{const d=e.target.closest('[data-i]');if(d){e.preventDefault();pilih=+d.dataset.i;terimaSaran()}});

  /* ---------- cari dan ganti ---------- */
  const pola=()=>{const q=E.cq.value;return q&&!/^:\d*$/.test(q)?new RegExp(q.replace(/[.*+?^${}()|[\]\\]/g,'\\$&'),E.cb.checked?'g':'gi'):null};
  function hitung(){
    const r=pola();E.temu.innerHTML='';if(E.cq.value[0]===':'&&!r){E.cn.textContent='Nomor baris, lalu Enter';return}if(!r){E.cn.textContent='';return}
    if(E.cs.checked){
      const h=[];let n=0;
      for(const f of[...L().map(l=>l.nama),...Object.keys(kodeC).filter(f=>/\.[ch]$/.test(f))])isi(f).split('\n').forEach((b,i)=>{const m=b.match(r);if(!m)return;n+=m.length;if(h.length<200)h.push(`<button data-f="${esc(f)}" data-n="${i+1}"><i>${esc(f)}:${i+1}</i>  ${esc(b.trim().slice(0,160))}</button>`)});
      E.temu.innerHTML=h.join('');E.cn.textContent=n?n+' temuan':'Tidak ada';
    }else{const n=(ta.value.match(r)||[]).length;E.cn.textContent=n?n+' temuan':'Tidak ada'}
  }
  function cariKe(arah){
    if(/^:\d+$/.test(E.cq.value)){keBaris(buka,Math.max(1,Math.min(+E.cq.value.slice(1),ta.value.split('\n').length)));E.cari.hidden=true;return}
    const r=pola();if(!r)return;const l=[...ta.value.matchAll(r)].map(m=>m.index),n=E.cq.value.length;if(!l.length){hitung();return}
    const p=arah>0?l.find(i=>i>=ta.selectionEnd)??l[0]:l.findLast(i=>i<ta.selectionStart)??l.at(-1);
    const f=document.activeElement;ta.focus();ta.setSelectionRange(p,p+n);ta.scrollTop=Math.max(0,(barisKe(ta.value,p)-1)*TINGGI-ta.clientHeight/2);gulung();f?.focus();
    E.cn.textContent=`${l.indexOf(p)+1} dari ${l.length}`;
  }
  function ganti(semua){
    const r=pola();if(!r)return;
    if(semua&&E.cs.checked){
      let n=0;const b=L().map(l=>({...l,isi:l.isi.replace(r,()=>{n++;return E.cg.value})}));
      if(!n){hitung();return}
      if(b.some(l=>l.isi.length>LOGIKA_MAKS_ISI)||b.reduce((x,l)=>x+l.isi.length,0)>LOGIKA_MAKS_TOTAL){P.toast('Hasilnya terlalu panjang');return}
      P.commit();P.proj().logika=b;P.ubah();P.toast(n+' diganti di semua berkas logika');setTimeout(hitung,200);return}
    if(ta.readOnly){P.toast('Kode C dibuat dari desain, tidak bisa diganti di sini');return}
    if(semua){let n=0;const v=ta.value.replace(r,()=>{n++;return E.cg.value});if(n){sisip(0,ta.value.length,v);P.toast(n+' diganti')}hitung();return}
    const s=ta.value.slice(ta.selectionStart,ta.selectionEnd);r.lastIndex=0;
    if(s&&s.replace(r,'')===''){const f=document.activeElement;sisip(ta.selectionStart,ta.selectionEnd,E.cg.value);f?.focus()}cariKe(1);
  }
  function bukaCari(){const s=ta.value.slice(ta.selectionStart,ta.selectionEnd);E.cari.hidden=false;if(s&&!s.includes('\n'))E.cq.value=s;E.cq.focus();E.cq.select();hitung()}
  for(const x of[E.cq,E.cb,E.cs])x.addEventListener('input',hitung);
  E.cari.addEventListener('keydown',e=>{if(e.key==='Enter'&&e.target.matches('.in')){e.preventDefault();e.target===E.cg?ganti(false):cariKe(e.shiftKey?-1:1)}if(e.key==='Escape'){E.cari.hidden=true;ta.focus()}});
  E.temu.addEventListener('click',e=>{const b=e.target.closest('[data-f]');if(b)keBaris(b.dataset.f,+b.dataset.n)});

  /* ---------- catatan dan simulator ---------- */
  function masukLog(galat,t){
    const d=buat('div',galat?'g':''),g=galat?pisahGalat(t):null,bawah=E.log.scrollTop+E.log.clientHeight>=E.log.scrollHeight-20;
    d.innerHTML=`<i>${((performance.now()-t0)/1000).toFixed(1)}</i>`;d.append(g?(g.nama?`${g.nama}:${g.baris}  `:'')+g.pesan:t);
    if(g?.nama){d.dataset.b=g.baris;d.dataset.f=g.nama;d.tabIndex=0;galatJalan={...g,pesan:'Saat berjalan: '+g.pesan};jadwalPeriksa()}
    E.log.append(d);while(E.log.childNodes.length>500)E.log.firstChild.remove();if(bawah)E.log.scrollTop=E.log.scrollHeight;
  }
  window.logikaMasuk=masukLog;
  const keLog=e=>{const d=e.target.closest('[data-b]');if(d&&(e.type==='click'||e.key==='Enter'))keBaris(d.dataset.f,+d.dataset.b)};
  E.log.addEventListener('click',keLog);E.log.addEventListener('keydown',keLog);
  const kosongSim=()=>{E.sim.innerHTML='<p class="note">Tekan <b>Jalankan</b> atau Ctrl+Enter untuk mencoba desain dan logikanya di sini.</p>'};
  async function jalankan(){
    sesi=false;P.simpanKini();galatJalan=null;tab('sim');wadah.classList.remove('tanpa');E.log.innerHTML='';
    const u='mesin/'+(P.proj().ver==='8'?'8':'9')+'/index.html';
    if(!await fetch(u).then(r=>r.ok,()=>false)){E.sim.innerHTML='<p class="note">Simulator belum dibangun. Jalankan web/siapkan.py lebih dulu.</p>';return}
    t0=performance.now();const f=buat('iframe');f.title='Simulator LVGL';f.src=u+'#kode';E.sim.replaceChildren(f);jadwalPeriksa();
  }
  function tab(t){for(const b of wadah.querySelectorAll('[data-t]')){const y=b.dataset.t===t;b.setAttribute('aria-pressed',y);E[b.dataset.t].hidden=!y}if(t==='nama')namaPanel()}

  /* ---------- bantuan ---------- */
  let bahasaP=null;
  function perintahPanel(){
  const c=gayaC(buka)||!lua(buka);if(bahasaP===c)return;bahasaP=c;
  E.perintah.innerHTML=[...LOGIKA_PERINTAH.map(([j,l])=>[j,l.map(p=>[p[0],c?contohC(p):p[1],p[2]])]),...(c?[LOGIKA_PERINTAH_C]:[])].map(([j,l])=>`<h3>${j}</h3>`+l.map(p=>`<button data-s="${esc(p[1])}" title="Sisipkan"><code>${esc(p[1])}</code><small>${esc(p[2])}</small></button>`).join('')).join('')+
    `<h3>Aturan</h3><p class="note">Berkas dijalankan berurutan dari atas dan berbagi fungsi serta ${c?'variabel yang dibuat di luar fungsi, kecuali yang <b>static</b>. '+esc(LOGIKA_ATURAN_C):'variabel yang ditulis tanpa <b>local</b>. Variabel harus diberi nilai dulu sebelum dibaca.'} Bila ada kesalahan, seluruh logika berhenti setelah saat_galat dijalankan.</p>
    <h3>Tombol</h3><p class="note">Ctrl+Enter jalankan · Ctrl+Spasi saran · Ctrl+F cari · Ctrl+G ke baris · Ctrl+/ komentar · Ctrl+D gandakan baris · Alt+↑↓ pindah baris · Tab dan Shift+Tab lekukan · Ctrl+S simpan proyek</p>`;
  }
  perintahPanel();
  function namaPanel(){
    if(E.nama.hidden)return;const g={widget:'Widget',io:'Hardware',layar:'Layar'},m=[...namaDesain()];
    E.nama.innerHTML='<p class="note">Klik untuk menyisipkan nama di kursor.</p>'+Object.entries(g).map(([j,t])=>{const l=m.filter(x=>x[1].j===j);return l.length?`<h3>${t}</h3>`+l.map(([n,x])=>`<button data-n="${esc(n)}"><code>${esc(n)}</code><small>${esc(x.k)}</small></button>`).join(''):''}).join('');
  }
  wadah.querySelector('.kd-kanan').addEventListener('click',e=>{
    const t=e.target.closest('[data-t]');if(t){tab(t.dataset.t);return}
    const b=e.target.closest('[data-s],[data-n]');if(!b)return;
    if(ta.readOnly){P.toast('Buka berkas logika dulu');return}
    const p=ta.selectionStart,q=ta.selectionEnd,v=ta.value;
    if(b.dataset.n!==undefined){const d=/['"]/.test(v[p-1]||'')&&/['"]/.test(v[q]||'');sisip(p,q,d?b.dataset.n:gayaC(buka)?`"${b.dataset.n}"`:`'${b.dataset.n}'`);return}
    const sp=/^\s*/.exec(v.slice(v.lastIndexOf('\n',p-1)+1,p))[0];sisip(p,q,b.dataset.s.replace(/\n/g,'\n'+sp));
  });

  /* ---------- berkas ---------- */
  const TEMPLAT_C={
    kosong:()=>'',
    fase:d=>`// Urutan fase yang berulang. Ubah nama dan lamanya di daftar ini.
struct Fase {
  String nama;
  int lama;                // milidetik
};
Fase FASE[] = {
  {"Hijau", 5000},
  {"Kuning", 2000},
  {"Merah", 5000},
};
int fase = 0;              // fase yang sedang berjalan, dihitung dari 0
bool otomatis = true;      // jadikan false untuk menahan fase

void masukFase(int n) {
  fase = n;
  tulis("${d.label}", FASE[n].nama);
  catat("fase", n, FASE[n].nama);
}

void setup() {
  masukFase(0);
}

void loop() {
  int mulai = waktu();
  while (waktu() - mulai < FASE[fase].lama || !otomatis) {
    tunggu(20);
  }
  masukFase((fase + 1) % panjang(FASE));
}
`,
    mode:d=>`// Satu tombol untuk berpindah mode.
String MODE[] = {"Otomatis", "Manual", "Berhenti"};
int mode = 0;

void gantiMode() {
  mode = (mode + 1) % panjang(MODE);
  tulis("${d.label}", MODE[mode]);
  catat("mode", MODE[mode]);
}

void setup() {
  saat("${d.btn}", "klik", gantiMode);
}
`,
    aman:d=>`// Keadaan aman. Letakkan berkas ini paling atas supaya siap sebelum yang lain.
void keadaanAman(String sebab) {
  tulis("${d.label}", "Berhenti: " + sebab);
  // matikan semua keluaran di sini, misalnya: atur("Pompa", false);
}

void saatSalah() {
  keadaanAman("kesalahan logika");
}
saat_galat(saatSalah);     // di luar setup() supaya berlaku sejak awal

// Periksa batas dua kali sedetik.
void periksaBatas() {
  if (nilai("${d.slider}") > 90) {
    keadaanAman("nilai terlalu tinggi");
  }
}
setiap(500, periksaBatas);
`};
  const TEMPLAT={
    kosong:['Kosong','logika',()=>''],
    fase:['Urutan fase','fase',d=>`-- Urutan fase yang berulang. Ubah nama dan lamanya di tabel ini.
FASE = {
  {nama = 'Hijau', lama = 5000},
  {nama = 'Kuning', lama = 2000},
  {nama = 'Merah', lama = 5000},
}
fase = 1          -- fase yang sedang berjalan
otomatis = true   -- jadikan false untuk menahan fase

function masuk_fase(n)
  fase = n
  tulis('${d.label}', FASE[n].nama)
  catat('fase', n, FASE[n].nama)
end

jalankan(function()
  masuk_fase(1)
  while true do
    local mulai = waktu()
    while waktu() - mulai < FASE[fase].lama or not otomatis do tunggu(20) end
    masuk_fase(fase % #FASE + 1)
  end
end)
`],
    mode:['Mode dan tombol','mode',d=>`-- Satu tombol untuk berpindah mode.
MODE = {'Otomatis', 'Manual', 'Berhenti'}
mode = 1

function ganti_mode(n)
  mode = n
  tulis('${d.label}', MODE[n])
  catat('mode', MODE[n])
end

saat('${d.btn}', 'klik', function()
  ganti_mode(mode % #MODE + 1)
end)
`],
    aman:['Pengaman','pengaman',d=>`-- Keadaan aman. Letakkan berkas ini paling atas supaya siap sebelum yang lain.
function keadaan_aman(sebab)
  tulis('${d.label}', 'Berhenti: ' .. sebab)
  -- matikan semua keluaran di sini, misalnya: atur('Pompa', false)
end

saat_galat(function() keadaan_aman('kesalahan logika') end)

-- Periksa batas dua kali sedetik.
setiap(500, function()
  if nilai('${d.slider}') > 90 then keadaan_aman('nilai terlalu tinggi') end
end)
`]};
  const dlg=buat('dialog','',`<h3>Berkas logika baru</h3><label class="f"><span>Mulai dari</span><select class="in" data-d="t">${Object.entries(TEMPLAT).map(([k,t])=>`<option value="${k}">${t[0]}</option>`).join('')}</select></label><label class="f"><span>Bahasa</span><select class="in" data-d="b"><option value="c">Gaya C (seperti Arduino)</option><option value="lua">Lua</option></select></label><label class="f"><span>Nama berkas</span><input class="in" data-d="n" maxlength="44" spellcheck="false"></label><p class="salah" data-d="s" role="alert"></p><div class="row"><button class="btn pri" data-d="y">Tambah</button><button class="btn" data-d="x">Batal</button></div>`);
  document.body.append(dlg);const D={};dlg.querySelectorAll('[data-d]').forEach(e=>D[e.dataset.d]=e);
  let ubahNama='';
  const bebas=(n,kecuali)=>!L().some(l=>l.nama!==kecuali&&l.nama.toLowerCase()===n.toLowerCase());
  const usul=n=>{const u='.'+D.b.value;let k=n+u,i=2;while(!bebas(k))k=n+i+++u;return k};
  D.t.onchange=()=>{D.n.value=usul(TEMPLAT[D.t.value][1])};
  D.b.onchange=()=>{D.n.value=D.n.value.replace(/\.(lua|c)$/i,'')+'.'+D.b.value};
  function tanya(lama){
    ubahNama=lama;D.s.textContent='';dlg.querySelector('h3').textContent=lama?'Ganti nama berkas':'Berkas logika baru';D.t.parentElement.hidden=D.b.parentElement.hidden=!!lama;D.y.textContent=lama?'Ganti':'Tambah';
    if(lama)D.n.value=lama;else D.t.onchange();dlg.showModal();D.n.focus();D.n.setSelectionRange(0,D.n.value.lastIndexOf('.'))}
  const contoh=()=>{const h={label:'NamaLabel',btn:'NamaTombol',slider:'NamaSlider'};for(const k in h){let a;for(const s of P.proj().screens)P.walk(s.kids,w=>{if(!a&&w.type===k)a=w.name});if(a)h[k]=a}return h};
  D.x.onclick=()=>dlg.close();
  D.y.onclick=()=>{
    let n=D.n.value.trim();const u=ubahNama?/\.\w+$/.exec(ubahNama)[0]:'.'+D.b.value;if(n&&!/\.(lua|c)$/i.test(n))n+=u;
    if(ubahNama&&gayaC(n)!==gayaC(ubahNama)){D.s.textContent='Akhiran '+u+' tidak bisa diganti, isinya ditulis dalam bahasa itu.';return}
    if(/^ui[_.].*c$/i.test(n)){D.s.textContent='Nama berawalan ui dipakai kode C hasil ekspor.';return}
    if(!LOGIKA_NAMA.test(n)){D.s.textContent='Pakai huruf, angka, garis bawah, atau tanda minus.';return}
    if(!bebas(n,ubahNama)){D.s.textContent='Nama itu sudah dipakai.';return}
    if(!ubahNama&&L().length>=LOGIKA_MAKS){D.s.textContent='Berkas logika sudah '+LOGIKA_MAKS+'.';return}
    P.commit();
    if(ubahNama){L().find(l=>l.nama===ubahNama).nama=n;letak[n]=letak[ubahNama];galatJalan=null}
    else{const b={nama:n,isi:(gayaC(n)?TEMPLAT_C[D.t.value]:TEMPLAT[D.t.value][2])(contoh())},l=[...L()];D.t.value==='aman'?l.unshift(b):l.push(b);P.proj().logika=l}
    dlg.close();buka='';bukaBerkas(n);P.ubah();if(!ubahNama)ta.focus();
  };
  dlg.addEventListener('keydown',e=>{if(e.key==='Enter'&&e.target===D.n){e.preventDefault();D.y.click()}});
  function geserUrutan(d){const l=[...L()],i=l.findIndex(x=>x.nama===buka),j=i+d;if(i<0||j<0||j>=l.length)return;P.commit();[l[i],l[j]]=[l[j],l[i]];P.proj().logika=l;P.ubah()}

  const AKSI_ED={
    baru:()=>tanya(''),nama:()=>tanya(buka),naik:()=>geserUrutan(-1),turun:()=>geserUrutan(1),
    hapus:()=>{const l=L(),i=l.findIndex(x=>x.nama===buka);if(i<0)return;const n=buka;P.commit();P.proj().logika=l.filter(x=>x.nama!==n);buka='';galatJalan=null;P.ubah();P.toast(n+' dihapus · Undo untuk mengembalikan')},
    cari:bukaCari,cariX:()=>{E.cari.hidden=true;ta.focus()},maju:()=>cariKe(1),mundur:()=>cariKe(-1),ganti:()=>ganti(false),gantiSemua:()=>ganti(true),
    salin:()=>P.salin(ta.value,buka),ekspor:P.ekspor,jalan:jalankan,logX:()=>{E.log.innerHTML=''},
    panel:()=>{if(wadah.classList.toggle('tanpa'))kosongSim()}};
  wadah.addEventListener('click',e=>{
    const a=e.target.closest('[data-a]');if(a){AKSI_ED[a.dataset.a]();return}
    const k=e.target.closest('[data-ke]');if(k){keBaris(buka,+k.dataset.ke);return}
    const b=e.target.closest('.kd-kiri [data-b]');if(b)bukaBerkas(b.dataset.b)});
  wadah.addEventListener('keydown',e=>{
    if(!(e.ctrlKey||e.metaKey))return;const k=e.key.toLowerCase();
    if(k==='enter'){e.preventDefault();jalankan()}else if(k==='f'||k==='h'){e.preventDefault();bukaCari();if(k==='h')E.cg.focus()}});

  /* ---------- ukuran panel ---------- */
  const q=s=>wadah.querySelector(s),[aLua,aC]=wadah.querySelectorAll('.kd-kiri .area');
  for(const[g,css,el,lentur,min,sisa,label]of[
    ['kiri','--kd-kiri',q('.kd-kiri'),q('.kd-tengah'),150,300,'Lebar daftar berkas'],
    ['kanan','--kd-kanan',q('.kd-kanan'),q('.kd-tengah'),240,300,'Lebar panel kanan'],
    ['lua','--kd-lua',aLua,aC,80,80,'Tinggi daftar logika'],
    ['temu','--kd-temu',E.temu,E.ed,40,100,'Tinggi hasil pencarian'],
    ['bawah','--kd-bawah',q('.kd-log'),E.ed,60,100,'Tinggi catatan'],
  ])P.batas(q(`[data-g=${g}]`),{css,el,lentur,min,sisa,label});

  kosongSim();
  return{
    get terbuka(){return!wadah.hidden},
    tampil(y){wadah.hidden=!y;wadah.parentElement.classList.toggle('kd',y);if(y)segarkan();else{kosongSim();galatJalan=null;tutupSaran()}},
    segarkan,jalankan,siap,periksa,masalah:()=>periksaSemua(),
  };
}
