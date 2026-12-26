// Headless test driver: runs the wasm with a fake clock and scripted buttons, writes frames as raw RGBA.
import fs from 'fs';
const wasm = fs.readFileSync(process.argv[2]);
const script = JSON.parse(fs.readFileSync(process.argv[3], 'utf8'));
const outDir = process.argv[4];
let ms = 1000, unix = 1797500000, btn = 0, mem, ex, last = null, save = null, tones = 0, sent = [];
if (process.env.SAVE_IN) { const d = fs.readFileSync(process.env.SAVE_IN); const n = d.readUInt32LE(4); save = new Uint8Array(d.subarray(8, 8 + n)); }
const env = {
  js_buttons: () => btn, js_millis: () => ms >>> 0, js_time: () => unix, js_tz: () => 7200,
  js_present: (p) => { last = new Uint8Array(mem.buffer, p, 320 * 240 * 4).slice(); },
  js_save: (p, n) => { save = new Uint8Array(mem.buffer, p, n).slice(); },
  js_load: (p, max) => { if (!save) return 0; new Uint8Array(mem.buffer, p, save.length).set(save); return save.length; },
  js_tone: () => { tones++; }, js_voice: () => {},
  js_send_record: (f, p, cm, g) => { sent.push([f, cm, g]); }, js_world_record: () => 0, js_send_catch: (f, p, cm, g) => { sent.push(['c', f, cm, g]); },
  js_send_winter: (id, p, mode, harsh, min, alive, dies) => { sent.push(['w', mode, harsh, min, alive, dies]); }, js_top_winter: () => 0, js_top_info: () => 0, js_send_bear: (id, p, mode, min) => { sent.push(['b', mode, min]); }, js_send_respect: () => {}, js_send_were: (id, p, mode, min) => { sent.push(['v', mode, min]); },
  js_backup_code: () => 0, js_restore: () => {}, js_restore_status: () => 3,
};
if (script.mock) Object.assign(env, (await import(script.mock)).default(() => mem));   /* online lists for screenshots */
const { instance } = await WebAssembly.instantiate(wasm, { env });
ex = instance.exports; mem = ex.memory;
ex.web_init();
const B = { L: 1, R: 2, U: 4, D: 8, A: 16, B: 32, G: 64, T: 128 };
const frame = (n = 1) => { for (let i = 0; i < n; i++) { ms += 16; unix += 16 / 1000 * (script.speed || 60); ex.web_frame(); } };
for (const s of script.steps) {
  if (s.hold) { btn = s.hold.split('').reduce((a, c) => a | B[c], 0); frame(s.f || 1); btn = 0; frame(1); }
  if (s.press) { btn = B[s.press]; frame(2); btn = 0; frame(s.f || 2); }
  if (s.wait) frame(s.wait);
  if (s.skip) { unix += s.skip; frame(2); }
  if (s.wasm) { ex.web_suspend(); const r = await WebAssembly.instantiate(fs.readFileSync(s.wasm), { env }); ex = r.instance.exports; mem = ex.memory; ex.web_init(); frame(2); } // swapWasm: load another build (save migration tests)
  if (s.reload) { ex.web_suspend(); if (s.tamper) save[40] ^= 1; if (s.unsigned) save = save.slice(0, save.length - 8); const r = await WebAssembly.instantiate(wasm, { env }); ex = r.instance.exports; mem = ex.memory; ex.web_init(); frame(2); }
  if (s.v5) { const v = save.slice(0, 592); new DataView(v.buffer).setUint16(4, 5, true); new DataView(v.buffer).setUint16(6, 592, true); save = v; }
  if (s.shot) fs.writeFileSync(`${outDir}/${s.shot}.rgba`, last);
}
if (process.env.SAVE_OUT && save) fs.writeFileSync(process.env.SAVE_OUT, save);
console.log('ok tones', tones, 'sent', JSON.stringify(sent), 'save bytes', save ? save.length : 0);
