// Plays tools/werewolf_bot.js against a staging build's wasm with a fake clock and no network (from tools/bear_sim.mjs):
//   node tools/werewolf_sim.mjs <staging index.html | .wasm> [seed] [bot.js]
// WERE_SIM_MODE=harsh plays a harsh winter (easy without it). QUIET=1 prints only the result.
// The seed shifts the start time, which seeds the game's luck and the salmon's hours. WERE_SIM_MAX = game minutes at most (1500).
// WERE_SIM_RUNS=24 plays that many winters, seeds from [seed] on, several at once, and prints a table and the medians.
import fs from 'fs';
import vm from 'vm';
import os from 'os';
import { fork } from 'child_process';
import { fileURLToPath } from 'url';
const [, , src, seedArg = '1', botFile = fileURLToPath(new URL('./werewolf_bot.js', import.meta.url))] = process.argv;
const raw = fs.readFileSync(src);
const wasm = raw.readUInt32LE(0) === 0x6d736100 ? raw : Buffer.from(/const WASM_B64 = "([^"]+)"/.exec(raw.toString())[1], 'base64');
const wasmModule = await WebAssembly.compile(wasm), botSrc = fs.readFileSync(botFile, 'utf8');
const FRAME = 1000 / 60, MAX_MIN = +(process.env.WERE_SIM_MAX || 1500), MODE = process.env.WERE_SIM_MODE || 'easy';
const store = (init = {}) => { const m = new Map(Object.entries(init)); return { getItem: (k) => m.has(k) ? m.get(k) : null, setItem: (k, v) => { m.set(k, String(v)); }, removeItem: (k) => { m.delete(k); }, key: (i) => [...m.keys()][i], get length() { return m.size; } }; };

/* one game with the bot loaded; from = {save, unix, mine} starts it from a save instead of a new one */
async function game(seed, quiet) {
  const G = { ms: 1000 + seed * 137, unix: 1797500000 + seed * 7919, save: null };
  let mem;
  const own = {
    js_buttons: () => win.__bot ? win.__bot.btn : 0, js_millis: () => Math.floor(G.ms) >>> 0, js_time: () => G.unix, js_tz: () => 7200,
    js_save: (p, n) => { G.save = new Uint8Array(mem.buffer, p, n).slice(); },
    js_load: (p) => { if (!G.save) return 0; new Uint8Array(mem.buffer, p, G.save.length).set(G.save); return G.save.length; },
    js_restore_status: () => 3,
  };
  const env = new Proxy({}, { get: (_, k) => own[k] || (() => 0) });      /* no network, no picture, no sound */
  const ex = (await WebAssembly.instantiate(wasmModule, { env })).exports; mem = ex.memory;
  class FakeDate extends Date { static now() { return G.unix * 1000; } }
  const win = { name: 'bearbot1', __kx: ex, __botSlot: 1 };
  Object.assign(win, {
    window: win, location: { pathname: '/kalamees/staging/', href: '' }, localStorage: store(), sessionStorage: store(),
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


async function winter(seed, quiet) {
  const G = await game(seed, quiet), { bot } = G, t0 = G.unix, D = bot.debug;
  bot.start(true, MODE);
  let minFood = 100, minEnergy = 100, minStove = 1e9;
  for (let n = 0; bot.running && G.unix - t0 < MAX_MIN * 60; n++) {
    G.frame(bot.task === 'sleep' && D.g('asleep') ? 90 : FRAME);           /* coarse frames asleep: the game counts by the clock */
    if (n > 600 && n % 60 === 0) { minFood = Math.min(minFood, D.g('food')); minEnergy = Math.min(minEnergy, D.g('energy')); minStove = Math.min(minStove, D.g('stove')); }
  }
  const s = bot.status();
  return { seed, ...(bot.result || { won: false, marks: bot.marks }), err: s.err, time: s.time, mode: s.mode, hearts: s.hearts, hits: bot.hits, minFood, minEnergy, minStove, ...(bot.result ? {} : { status: s }) };
}

const RUNS = +(process.env.WERE_SIM_RUNS || 0), seed0 = +seedArg;
if (process.send) {
  process.once('message', async (seeds) => { for (const s of seeds) process.send(await winter(s, true)); process.disconnect(); });
} else if (RUNS) {
  const jobs = Math.min(8, os.cpus().length, RUNS), out = [];
  await Promise.all(Array.from({ length: jobs }, (_, j) => new Promise((done, bad) => {
    const w = fork(fileURLToPath(import.meta.url), process.argv.slice(2));
    w.on('message', (m) => { out.push(m); const k = m.marks || {}; console.log(`seed ${m.seed} ${m.won ? 'won ' + m.minutes : 'LOST ' + m.time + ' ' + m.err} | ` + Object.entries(k).map(([a, b]) => a + ' ' + b).join(', ') + ` | hearts ${m.hearts}` + (m.hits.length ? ' hit by ' + m.hits.map((h) => h.foe).join(',') : '')); });
    w.on('error', bad); w.on('exit', (c) => c ? bad(new Error('worker exit ' + c)) : done());
    w.send(Array.from({ length: RUNS }, (_, i) => seed0 + i).filter((_, i) => i % jobs === j));
  })));
  const mid = (f) => { const v = out.map(f).filter((x) => x !== undefined).sort((a, b) => a - b); return v.length ? [v[0], v[v.length >> 1], v[v.length - 1]] : []; };
  const keys = [...new Set(out.flatMap((r) => Object.keys(r.marks || {})))];
  console.log('RUNS ' + JSON.stringify({ n: out.length, won: out.filter((r) => r.won).length, 'min median max': Object.fromEntries(keys.map((k) => [k, mid((r) => (r.marks || {})[k])])) }));
} else console.log('RESULT ' + JSON.stringify(await winter(seed0, !!process.env.QUIET)));
