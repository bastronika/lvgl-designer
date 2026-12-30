// Jalankan gen() dari index.html tanpa peramban, lalu tulis ui.c / ui.h.
//
//   node sim/gen.js <contoh|semua> <8|9> <folder-keluaran>
//
// contoh = proyek contoh bawaan designer (2 layar: Main, Settings)
// semua  = proyek contoh + layar "All" berisi setiap jenis widget dengan
//          semua gaya dan event terisi, untuk menguji generator selengkapnya
const fs = require('fs');
const path = require('path');

const [mode, ver, out] = process.argv.slice(2);
if (!['contoh', 'semua'].includes(mode) || !['8', '9'].includes(ver) || !out) {
  console.error('pemakaian: node sim/gen.js <contoh|semua> <8|9> <folder-keluaran>');
  process.exit(2);
}

const html = fs.readFileSync(path.join(__dirname, '..', 'index.html'), 'utf8');
let js = html.split('<script>').pop().split('</script>')[0];
js = js.trim().replace(/^\{/, '').replace(/\}\s*$/, '');
js = js.split('/* ---------- pointer interaction')[0];
js = js.replace('const $=i=>document.getElementById(i);', 'const $=$override;');

const semua = `{
  const t={id:uid(),name:'All',bg:'',kids:[]};proj.screens.push(t);
  const pan=mk('obj');t.kids.push(pan);
  for(const k of Object.keys(T)){
    const w=mk(k);
    w.s={bg:'#112233',opa:128,rad:999,bw:1,bc:'#ff0000',tc:'#00ff00',font:'12',al:'right',ic:'#abcdef'};
    w.e={ev:'value',go:proj.screens[0].id,anim:'fade'};
    (k==='btn'?pan.kids:t.kids).push(w);
    if(k==='kb')w.p.ta=t.kids.find(x=>x.type==='ta').id;
  }
}`;

const badan = js + `;sample();${mode === 'semua' ? semua : ''}proj.ver=${JSON.stringify(ver)};return gen();`;
const hasil = new Function('document', '$override', badan)({}, () => ({ value: '10' }));

fs.mkdirSync(out, { recursive: true });
for (const f of ['ui.c', 'ui.h']) fs.writeFileSync(path.join(out, f), hasil[f]);
console.log(`ui.c/ui.h (${mode}, LVGL v${ver}) -> ${out}`);
