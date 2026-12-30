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
// A hardcore winter (harsh = 2 from the game) goes out with its mark; any other without it, as a server without the new SQL knows no p_hardcore.
{
  const sent = [], call = (fn, body) => sent.push([fn, body]);
  const winter = new Function('setTimeout', 'clearTimeout', `return { ${cut('  winter(id, name, mode', '\n  },')} } };`)(() => 0, () => {}).winter;
  for (const harsh of [0, 1, 2]) winter.call({ call, player: () => 'P', load() {} }, 7, 'HELAM', harsh ? 2 : 0, harsh, 90, true, 500);
  const ok = sent.length === 3 && sent.every(([fn, b], i) => fn === 'submit_winter' && b.p_harsh === i > 0 && b.p_minutes === 90 && (i === 2 ? b.p_hardcore === true : !('p_hardcore' in b)));
  checks++; if (!ok) { bad++; console.log('the page sends winters wrong: ' + JSON.stringify(sent)); }
  for (const from of ['best: {}, top: [', 'const t = [']) {        // a place for every list of hiscores(), 0 to 7
    checks++; if (cut(from, ']]').split('[]').length + cut(from, ']]').endsWith('[') - 1 !== 8) { bad++; console.log(`web/shell.html: "${from}" has no place for list 7`); }
  }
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

// The old address (web/moved.html): what it hands over. Its script runs with a made-up page, storage and server.
const script = fs.readFileSync('web/moved.html', 'utf8').match(/<script>([\s\S]*)<\/script>/)[1];
const P1 = '00000000-0000-4000-a000-000000000001', P2 = '00000000-0000-4000-a000-000000000002', at = (clock) => { const u = Buffer.from(good); u.writeBigInt64LE(BigInt(clock), 8); return b64(u); };
let moves = 0;
const is = (c, what) => { moves++; if (!c) { bad++; console.log('moved: ' + what); } };
async function moved(data, server, down = 0) {
  const els = {}, sent = [], loc = { protocol: 'https:', to: '', replace(u) { this.to = u; } };
  const document = { getElementById: (id) => els[id] ||= { hidden: true, textContent: '', href: '' } };
  const fetch = async (url, o) => {
    if (down-- > 0) throw new Error('offline');
    const fn = url.split('/').pop(), b = JSON.parse(o.body); let r = null;
    if (fn === 'restore_save') r = server[b.p_code] ? [server[b.p_code]] : [];
    if (fn === 'submit_save') { sent.push(b); const had = server[b.p_code]; r = !had || had.player === b.p_player; if (r) server[b.p_code] = { player: b.p_player, save: b.p_save }; }
    return { ok: true, json: async () => r };
  };
  const localStorage = { getItem: (k) => data[k] ?? null, setItem: (k, v) => { data[k] = v; } };
  new Function('document', 'localStorage', 'fetch', 'location', 'navigator', script)(document, localStorage, fetch, loc, { language: 'en' });
  await new Promise((d) => setTimeout(d, 20));
  return { els, sent, loc, code: (/#winter=([A-Z]{6})$/.exec(els.go.href) || [])[1], ready: !els.go.hidden };
}
{
  const S1 = at(5000), id = 'kalamees.player.v1', cd = 'kalamees.code.v1';
  let srv = {}, d = {}, r = await moved(d, srv); is(r.loc.to === 'https://antifire.quest/' && !r.sent.length && !Object.keys(d).length, 'a visitor without a winter does not go straight on');
  d = { [MAIN]: S1, [id]: P1, [cd]: 'AAAAAA' }; srv = { AAAAAA: { player: P1, save: at(4000) } }; r = await moved(d, srv);
  is(r.ready && r.code === 'AAAAAA' && srv.AAAAAA.save === S1 && !r.loc.to && d[MAIN] === S1, 'the newest save is not handed over');
  r = await moved(d, srv); is(r.ready && !r.sent.length, 'the same save is sent again');
  srv = { AAAAAA: { player: P1, save: at(9000) } }; r = await moved(d, srv); is(r.ready && r.code === 'AAAAAA' && !r.sent.length, 'an old save went over a newer one');
  d = { [BAK]: S1, [MAIN]: '%%%', [id]: P1 }; srv = {}; r = await moved(d, srv); is(r.ready && srv[r.code].save === S1 && d[cd] === r.code, 'only a backup and no code yet');
  d = { [MAIN]: S1, [id]: P1, [cd]: 'AAAAAA' }; srv = { AAAAAA: { player: P2, save: at(1) } }; r = await moved(d, srv); is(r.ready && r.code !== 'AAAAAA' && srv.AAAAAA.player === P2 && srv[r.code].player === P1, "somebody else's code");
  d = { [MAIN]: S1, [id]: P1, [cd]: 'AAAAAA' }; r = await moved(d, {}, 1); is(!r.ready && !r.els.again.hidden && !r.code && d[MAIN] === S1, 'without a connection it lets the player go');
}
console.log(`moved: ${moves} checks of the old address, ${bad} wrong`);
process.exit(bad ? 1 : 0);
