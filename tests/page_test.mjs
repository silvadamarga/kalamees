// How the page (web/shell.html) finds the save: its own js_load, cut out of the page and run on a made-up storage.
import fs from 'fs';

const html = fs.readFileSync('web/shell.html', 'utf8');
const cut = (from, to) => { const a = html.indexOf(from), b = html.indexOf(to, a); if (a < 0 || b < 0) throw new Error(`web/shell.html has no "${from}" ... "${to}" any more`); return html.slice(a, b); };
const code = cut("const SAVE_KEY =", '\n') + cut('const BAK_KEY =', '/* not in Firefox') + cut('const b64 =', '/* seconds skipped')
  + cut('const env = {', 'const cstr =') + '\nreturn { load: env.js_load, ver: () => savedVer };';
const good = fs.readFileSync('tests/saves/v49.sav'), older = fs.readFileSync('tests/saves/v48.sav');
const b64 = (u) => Buffer.from(u).toString('base64');
const MAIN = 'kalamees.save.v1', BAK = 'kalamees.save.bak';
let bad = 0, checks = 0;

function load(what, main, bak, want, wantBak) {
  const data = {}, mem = { buffer: new ArrayBuffer(8192) };
  if (main !== null) data[MAIN] = main;
  if (bak !== null) data[BAK] = bak;
  const store = { get: (k) => data[k] ?? null, set: (k, v) => { data[k] = v; }, del: (k) => { delete data[k]; } };
  const page = new Function('store', 'mem', 'STAGING', 'NS', code)(store, mem, false, '');
  const n = page.load(16, 4104), got = Buffer.from(mem.buffer, 16, n);
  checks++;
  if (!got.equals(want || Buffer.alloc(0))) { bad++; console.log(`${what}: loaded ${n} bytes, not the ${want ? want.length : 0} it should`); }
  if ((data[BAK] ?? null) !== wantBak) { bad++; console.log(`${what}: the backup is not what it should be`); }
  if (want && page.ver() !== want.readUInt16LE(4)) { bad++; console.log(`${what}: version ${page.ver()}`); }
}
const signed = Buffer.concat([good, Buffer.alloc(8, 7)]), G = b64(signed), O = b64(older);
load('a good save', G, O, signed, G);
load('no save at all', null, null, null, null);
load('only the backup', null, O, older, O);
load('an old save without a signature', O, null, older, O);
for (const [what, s] of [['cut off', b64(signed.subarray(0, 3000))], ['cut off in the text', G.slice(0, 4001)], ['not base64', '%%%'], ['empty', ''],
  ['another file', b64(Buffer.alloc(3480, 1))]]) {
  load(`damaged, ${what}`, s, O, older, O);
  load(`damaged, ${what}, no backup`, s, null, null, null);
  load(`good, backup damaged, ${what}`, G, s, signed, G);
}
// The keyboard: which keys the game takes and which it leaves to the page and the browser.
const keys = cut('const KEYS =', "addEventListener('blur'");
const press = (e, before = 0) => {
  const on = {};
  const game = new Function('addEventListener', `let held = ${before}, tapped = 0;` + keys + '\nreturn () => held;')((t, f) => { on[t] = f; });
  let taken = false;
  on.keydown({ target: { closest: () => e.on ? { tagName: e.on } : null }, preventDefault: () => { taken = true; }, ...e });
  return [game(), taken];
};
for (const [what, e, before, held, taken] of [['A to walk', { code: 'KeyA' }, 0, 1, true], ['Ctrl+S', { code: 'KeyS', ctrlKey: true }, 0, 0, false],
  ['Alt+Left', { code: 'ArrowLeft', altKey: true }, 0, 0, false], ['Cmd+A while walking', { code: 'KeyA', metaKey: true }, 2, 0, false],
  ['Enter in the game', { code: 'Enter' }, 0, 64, true], ['Enter on the Wiki link', { code: 'Enter', on: 'A' }, 0, 0, false],
  ['Space on a button', { code: 'Space', on: 'BUTTON' }, 0, 0, false], ['Left on a button', { code: 'ArrowLeft', on: 'BUTTON' }, 0, 1, true]]) {
  const got = press(e, before);
  checks++;
  if (got[0] !== held || got[1] !== taken) { bad++; console.log(`${what}: held ${got[0]}, taken ${got[1]}`); }
}
console.log(`page: ${checks} checks of the save and the keys, ${bad} wrong`);
process.exit(bad ? 1 : 0);
