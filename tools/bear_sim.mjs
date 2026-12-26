// Plays tools/bear_bot.js against a staging build's wasm with a fake clock and no network: a whole winter
// day in about a minute instead of 85. Needs a staging page (its wasm has the dev hooks) or a wasm file:
//   node tools/bear_sim.mjs <staging index.html | .wasm> [seed] [bot.js]
// BEAR_SIM_MODE=harsh plays a harsh winter (easy without it).
// BEAR_SIM_TREES=1 also prints when each tree fell and how long the bot stood waiting for it.
// The seed shifts the start time, which seeds the game's luck. BEAR_SIM_MAX = game minutes to play at most (240).
//
// BEAR_SIM_FIGHTS=200 plays only the fight, that many times (seeds from [seed] on), from one save made when the bot
// leaves for the cave, and prints the hits taken and hearts left. BEAR_SIM_SAVE=<file> keeps that save: it is written
// if the file is not there and read if it is (delete it after a change to the game or the route).
// Every fight starts at another moment, with uneven frames (8-33 ms), and has its own luck.
// BEAR_SIM_HEARTS=1 starts them with that many hearts, BEAR_SIM_ARROWS=4 with that many arrows.
import fs from 'fs';
import vm from 'vm';
import os from 'os';
import { fork } from 'child_process';
import { fileURLToPath } from 'url';
const [, , src, seedArg = '1', botFile = fileURLToPath(new URL('./bear_bot.js', import.meta.url))] = process.argv;
const raw = fs.readFileSync(src);
const wasm = raw.readUInt32LE(0) === 0x6d736100 ? raw : Buffer.from(/const WASM_B64 = "([^"]+)"/.exec(raw.toString())[1], 'base64');
const wasmModule = await WebAssembly.compile(wasm), botSrc = fs.readFileSync(botFile, 'utf8');
const FRAME = 1000 / 60, MAX_MIN = +(process.env.BEAR_SIM_MAX || 240), MODE = process.env.BEAR_SIM_MODE || 'easy';
const store = (init = {}) => { const m = new Map(Object.entries(init)); return { getItem: (k) => m.has(k) ? m.get(k) : null, setItem: (k, v) => { m.set(k, String(v)); }, removeItem: (k) => { m.delete(k); }, key: (i) => [...m.keys()][i], get length() { return m.size; } }; };

/* one game with the bot loaded; from = {save, unix, mine} starts it from a save instead of a new one */
async function game(seed, quiet, from) {
  const G = { ms: 1000 + seed * 137, unix: from ? from.unix : 1797500000 + seed * 7919, save: from ? Uint8Array.from(Buffer.from(from.save, 'base64')) : null };
  let mem;
  const env = {
    js_buttons: () => win.__bot ? win.__bot.btn : 0, js_millis: () => Math.floor(G.ms) >>> 0, js_time: () => G.unix, js_tz: () => 7200,
    js_present: () => {}, js_tone: () => {}, js_voice: () => {},
    js_save: (p, n) => { G.save = new Uint8Array(mem.buffer, p, n).slice(); },
    js_load: (p) => { if (!G.save) return 0; new Uint8Array(mem.buffer, p, G.save.length).set(G.save); return G.save.length; },
    js_send_record: () => {}, js_world_record: () => 0, js_send_winter: () => {}, js_top_winter: () => 0, js_top_info: () => 0,
    js_send_bear: () => {}, js_backup_code: () => 0, js_restore: () => {}, js_restore_status: () => 3,
  };
  const ex = (await WebAssembly.instantiate(wasmModule, { env })).exports; mem = ex.memory;
  class FakeDate extends Date { static now() { return G.unix * 1000; } }
  const win = { name: 'bearbot1', __kx: ex, __botSlot: 1 };
  Object.assign(win, {
    window: win, location: { pathname: '/kalamees/staging/', href: '' }, localStorage: store(from && { 'bearbot.mine.1': from.mine }), sessionStorage: store(),
    document: { currentScript: null, hidden: false }, performance: { now: () => G.ms }, Date: FakeDate, TextDecoder, setTimeout, clearTimeout,
    console: { log: (l) => { if (!quiet) console.log(l); }, warn: console.warn, error: console.error },
  });
  G.win = win; G.ex = ex;
  G.frame = (dt = FRAME) => {
    G.ms += dt; G.unix += dt / 1000;
    if (win.__bot) { try { win.__bot.tick(); } catch (e) { console.error(e); win.__bot.fail(e); } }
    ex.web_frame();
  };
  ex.web_init();
  for (let i = 0; i < 5; i++) G.frame();
  await vm.runInContext(botSrc, vm.createContext(win));
  G.bot = win.__bot;
  return G;
}

/* a whole winter; toCave: stop when the bot sets out for the bear and give back the save */
async function winter(seed, quiet, toCave) {
  const G = await game(seed, quiet), { bot } = G, t0 = G.unix;
  bot.start(true, MODE);
  const D = bot.debug, left = D.TREES.map(() => 3), clock = (s) => Math.floor(s / 60) + ':' + (s % 60).toFixed(1).padStart(4, '0');
  let still = 0, px = 0, minFood = 100, minEnergy = 100, minStove = 1e9;
  for (let n = 0; bot.running && G.unix - t0 < MAX_MIN * 60; n++) {
    G.frame();
    if (toCave && bot.task === 'bear') { G.ex.web_suspend(); return { save: Buffer.from(G.save).toString('base64'), unix: G.unix, mine: G.win.localStorage.getItem('bearbot.mine.1') }; }
    if (n > 600 && n % 60 === 0) { minFood = Math.min(minFood, D.g('food')); minEnergy = Math.min(minEnergy, D.g('energy')); minStove = Math.min(minStove, D.g('stove')); }
    if (!process.env.BEAR_SIM_TREES || n % 3) continue;
    const x = D.g('x'); still = x === px && D.R.chop() < 0 ? still + 3 : x === px ? still : 0; px = x;
    for (let i = 0; i < 38; i++) { const l = D.tree(i).left; if (l <= 0 && left[i] > 0) console.log(`   ${clock(G.unix - t0)} fell ${D.TREES[i].x}${still > 20 ? ' stood ' + (still * FRAME / 1000).toFixed(1) + ' s' : ''}`); left[i] = l; }
  }
  if (toCave) throw new Error('the bot never set out for the bear: ' + bot.err);
  const s = bot.status();
  console.log('RESULT ' + JSON.stringify({ seed, ...(bot.result || { won: false }), seconds: Math.round(G.unix - t0), err: s.err, time: s.time, mode: s.mode, harsh_all: s.harsh_all, wc: s.wc_xp, hearts: s.hearts, arrows: s.arrows, minFood, minEnergy, minStove, fight: bot.fight }));
}

async function oneFight(from, seed, quiet) {
  let r = Math.imul(seed, 2654435761) >>> 0 || 1;           /* xorshift: this fight's frames */
  const rnd = () => { r ^= r << 13; r >>>= 0; r ^= r >>> 17; r ^= r << 5; r >>>= 0; return r / 4294967296; };
  const G = await game(seed, quiet, from), { bot } = G, D = bot.debug;
  const dv = new DataView(G.ex.memory.buffer);
  dv.setUint32(D.S0 + 584, r, true);                        /* S.rng: this fight's luck (the save's is the same every time) */
  const knob = (name, v) => { for (let i = 0, n = G.ex.dev_count(1); i < n; i++) { const m = new Uint8Array(G.ex.memory.buffer); let p = G.ex.dev_name(1, i), s = ''; while (m[p]) s += String.fromCharCode(m[p++]); if (s === name) G.ex.dev_set(1, i, v); } };
  if (process.env.BEAR_SIM_HEARTS) knob('hearts', +process.env.BEAR_SIM_HEARTS);
  if (process.env.BEAR_SIM_ARROWS) knob('arrows', +process.env.BEAR_SIM_ARROWS);
  const step = () => G.frame(8 + 25 * rnd() ** 2);
  for (let n = Math.floor(rnd() * 900); n > 0; n--) step();   /* the bear pads about: another moment each time */
  const h0 = D.g('hearts'), t0 = G.unix;
  let low = h0;
  bot.resume();
  while (bot.running && G.unix - t0 < 1200) { step(); low = Math.min(low, D.g('hearts')); }
  return { seed, won: !!(bot.result && bot.result.won), err: bot.err && String(bot.err), h0, hearts: D.g('hearts'), low, arrows: D.g('arrows'), secs: +(G.unix - t0).toFixed(1), fight: bot.fight };
}

const FIGHTS = +(process.env.BEAR_SIM_FIGHTS || 0), seed0 = +seedArg;
if (process.send) {                                          /* a worker of the fight mode */
  process.once('message', async ({ from, seeds }) => {
    for (const s of seeds) process.send(await oneFight(from, s, true));
    process.disconnect();
  });
} else if (FIGHTS) {
  const file = process.env.BEAR_SIM_SAVE;
  let from;
  if (file && fs.existsSync(file)) from = JSON.parse(fs.readFileSync(file, 'utf8'));
  else { from = await winter(seed0, true, true); if (file) fs.writeFileSync(file, JSON.stringify(from)); }
  if (FIGHTS === 1) console.log(JSON.stringify(await oneFight(from, seed0, !!process.env.QUIET)));
  else {
    const jobs = Math.min(8, os.cpus().length, FIGHTS), out = [];
    await Promise.all(Array.from({ length: jobs }, (_, j) => new Promise((done, bad) => {
      const w = fork(fileURLToPath(import.meta.url), process.argv.slice(2));
      w.on('message', (m) => out.push(m)); w.on('error', bad); w.on('exit', (c) => c ? bad(new Error('worker exit ' + c)) : done());
      w.send({ from, seeds: Array.from({ length: FIGHTS }, (_, i) => seed0 + i).filter((_, i) => i % jobs === j) });
    })));
    if (out.length !== FIGHTS) throw new Error(`only ${out.length} of ${FIGHTS} fights came back`);
    out.sort((a, b) => a.seed - b.seed);
    const count = (f) => out.reduce((o, r) => { const k = f(r); o[k] = (o[k] || 0) + 1; return o; }, {}), secs = out.map((r) => r.secs).sort((a, b) => a - b);
    for (const r of out) if (!r.won || r.low < r.h0) console.log(JSON.stringify(r));
    console.log('FIGHTS ' + JSON.stringify({ n: FIGHTS, won: out.filter((r) => r.won).length, errors: out.filter((r) => r.err).length, heartsLost: count((r) => r.h0 - r.low), heartsLeft: count((r) => r.won ? r.hearts : 'lost'), arrowsLeft: count((r) => r.arrows), secs: { min: secs[0], median: secs[secs.length >> 1], max: secs[secs.length - 1] } }));
  }
} else await winter(seed0, !!process.env.QUIET, false);
