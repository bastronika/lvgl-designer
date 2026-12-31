/* Uji pilihan board: panel Hardware dan dialog Upload.   node web/uji_papan.mjs [folder potret] */
import { uji } from './uji_peramban.mjs';
await uji(23, async ({ cdp, js, sampai, pasti, potret, tidur, siap }) => {
  const asal = await js('location.origin');
  const pin = () => js(`[...document.querySelectorAll('#hw [data-f=pin] option')].map(x=>+x.value).join()`), pilih = id => js(`(()=>{const s=document.getElementById('hwP');s.value='${id}';s.dispatchEvent(new Event('change',{bubbles:true}))})()`);
  await js(`document.getElementById('tH').click()`); await sampai(`!!document.getElementById('hwP')`);
  pasti(await js(`document.getElementById('hwP').options.length`) === 3, 'tiga board bisa dipilih');
  await js(`(()=>{document.getElementById('ioT').value='out';document.getElementById('ioA').click()})()`); await tidur(150);
  pasti((await pin()) === '10,11,12,13,17,18', 'pin board bawaan', await pin());
  await pilih('waveshare-800x480'); await tidur(100);
  pasti((await pin()).includes('6,11,12,13,15,16') && await js(`!!document.querySelector('#hw .salah')`), 'Waveshare: pin berganti dan pin lama ditandai', await pin()); await potret('papan-hardware');
  await pilih('panlee-zx7d00ce01s'); await js(`[...document.querySelectorAll('#hw [data-iox]')].at(-1).click()`); await js(`(()=>{document.getElementById('ioT').value='adc';document.getElementById('ioA').click()})()`); await tidur(150);
  pasti((await pin()) === '1,2,4', 'Panlee: input analog hanya di pin yang bisa', await pin());
  await cdp('Page.navigate', { url: asal + '/' }); await siap(); await js(`document.getElementById('tH').click()`); await sampai(`!!document.getElementById('hwP')`);
  pasti(await js(`document.getElementById('hwP').value`) === 'panlee-zx7d00ce01s', 'pilihan diingat');
  await js(`document.getElementById('unggah').click()`); await sampai(`document.getElementById('upP').options.length===3`, 20000);
  pasti(await js(`document.getElementById('upP').value`) === 'panlee-zx7d00ce01s', 'dialog Upload memakai pilihan yang sama'); await potret('papan-upload');
  await js(`(()=>{document.getElementById('upP').value='waveshare-800x480';document.getElementById('upP').dispatchEvent(new Event('change'))})()`);
  pasti(await js(`document.getElementById('hwP').value`) === 'waveshare-800x480', 'mengganti di Upload ikut mengganti panel Hardware');
});
