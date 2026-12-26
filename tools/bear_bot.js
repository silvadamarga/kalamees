/* Kalamees bear speedrun bot, for the staging page only (https://silvadamarga.github.io/kalamees/staging/).
 *
 * Paste into the browser console on the staging page (or load it from a local server). It plays a new
 * winter from its first minute to the first cave bear as fast as it can, with button presses only, the
 * way a player would: it never calls a cheat (no dev_set, no dev_action, no time skip). It only reads
 * the game's state through the staging build's read-only dev hooks and its memory, to see what a
 * player would see on screen.
 *
 * What makes a run long is the maple bow: it needs Woodcutting 20 (4332 XP) and Crafting 5. Stumps grow back
 * after 30 min (spruce), 45 (pine) and 60 (birch), so the time is set by the trees. The route:
 *   0h00   all 17 spruces (lv 7), workshop, sled; then woodshed, bow, bucket, fish for bones, arrows
 *   0h30   16 spruces again (lv 10), then all 11 pines (lv 13), in the order of ROUTE
 *   1h00   the spruces a third time (lv 15), then all 10 birches, the three in the bog too (lv 18)
 *   1h18   the pines again (lv 20), on to a maple, the maple bow at the bench, the cave: 10 arrows into the bear.
 * tools/bear_sim.mjs plays the whole of it headless in about a minute.
 * Everything else (cooking, digging rooms, feeding the stove) is there to make room on the sled.
 *
 * Start: window.__bot.start() runs a NEW WINTER on easy, window.__bot.start(true, 'harsh') a harsh one: the same
 * route with 3 hearts instead of 5, so there the fight decides.
 * window.__bot.stop() stops it, window.__bot.status() tells where it is.
 */
(async () => {
'use strict';
if (!/\/kalamees\/staging\//.test(location.pathname)) throw new Error('bear bot: staging page only');
/* the bot's own source, so spawn() can put it into the tabs it opens (set while this script runs, before any await) */
if (document.currentScript && document.currentScript.textContent) window.__botSrc = document.currentScript.textContent;

/* ---------------------------------------------------------------- 0. one save slot per tab
 * Several bots can run at once, one per tab. Each tab plays its own winter in its own save: slot 0 keeps the
 * staging page's save (staging.kalamees.save.v1), slot N uses staging.botN.kalamees.save.v1. The slot lives in
 * window.name ('bearbot3'), which survives the page rewrite and reloads, and which spawn() sets on the tabs it
 * opens (sessionStorage would not do: window.open copies it from the opener). A tab without one takes the
 * lowest slot from 1 up that no live tab holds; each tab marks its slot with a heartbeat in localStorage.
 * For the plain staging save, set window.name = 'bearbot0' in the tab before loading the bot. */
const HB = (n) => 'bearbot.hb.' + n;
/* the tab's id outlives a reload (sessionStorage), so a reloaded tab gets its own slot back at once */
const tabId = (() => { try { let t = sessionStorage.getItem('bearbot.tab'); if (!t) sessionStorage.setItem('bearbot.tab', t = Math.random().toString(36).slice(2)); return t; } catch (e) { return window.__botTab || (window.__botTab = Math.random().toString(36).slice(2)); } })();
const slotFree = (n) => { try { const h = JSON.parse(localStorage.getItem(HB(n)) || 'null'); return !h || h.tab === tabId || Date.now() - h.at > 90000; } catch (e) { return true; } };
let SLOT = /^bearbot(\d+)$/.test(window.name) ? +window.name.slice(7) : -1;
if (window.__kx && window.__botSlot === undefined) window.__botSlot = SLOT = 0;   /* hooked by an older bot: the plain staging save */
else if (SLOT < 0 || !slotFree(SLOT)) { SLOT = 1; while (!slotFree(SLOT)) SLOT++; }   /* slot 0 only by name: a tab of an older bot holds it without a heartbeat */
window.name = 'bearbot' + SLOT;
localStorage.setItem(HB(SLOT), JSON.stringify({ tab: tabId, at: Date.now() }));
if (window.__kx && window.__botSlot !== undefined && window.__botSlot !== SLOT)
  throw new Error('bear bot: this tab was hooked for slot ' + window.__botSlot + ', not ' + SLOT + ': reload the tab first');

/* ---------------------------------------------------------------- 1. hook into the page
 * The page keeps its wasm exports in a closure, so the bot loads the page again with four small
 * changes: the exports on window, a per-frame call into the bot, the bot's buttons added to the
 * keyboard's, and the page's self-update reload turned off (it would end a long run). */
async function inject() {
  const html = await fetch(location.href, { cache: 'no-cache' }).then((r) => r.text());
  let p = html;
  const rep = (a, b) => { if (p.split(a).length !== 2) throw new Error('bear bot: page changed, no ' + a); p = p.replace(a, () => b); };
  rep('const STAGING = /\\/staging\\//.test(location.pathname)', 'const STAGING = true');
  rep("NS = STAGING ? 'staging.' : ''", "NS = " + JSON.stringify(SLOT ? 'staging.bot' + SLOT + '.' : 'staging.'));
  window.__botSlot = SLOT;
  rep('js_buttons: () => held | padHeld | tapped,', 'js_buttons: () => held | padHeld | tapped | (window.__bot ? window.__bot.btn : 0),');
  /* A hidden tab gets no requestAnimationFrame, but game time is the wall clock: the bot froze while the
   * winter went on (Dec 24 run, about 35 min lost). While hidden, a worker's interval drives the frames
   * instead. Worker timers escape Chrome's hidden-tab throttling (main-thread timers drop to one a minute).
   * game_frame caps dt at 100 ms and catches up by the clock, so the frame rate does not change game time. */
  rep('const loop = () => { ex.web_frame(); tapped = 0; requestAnimationFrame(loop); };',
      'const frame1 = () => { if (window.__bot) { try { window.__bot.tick(); } catch (e) { console.error("BEARBOT", e); window.__bot.fail(e); } } ex.web_frame(); tapped = 0; };'
      + ' const loop = () => { frame1(); requestAnimationFrame(loop); };'
      + ' { const w = new Worker(URL.createObjectURL(new Blob(["setInterval(() => postMessage(0), 16)"], { type: "text/javascript" })));'
      + ' w.onmessage = () => { if (document.hidden) { window.__hiddenFrames = (window.__hiddenFrames || 0) + 1; frame1(); } }; window.__tickWorker = w; }');
  rep('ex = instance.exports; mem = ex.memory;', 'ex = instance.exports; mem = ex.memory; window.__kx = ex;');
  rep('go() {', 'go() { return;');
  const raf = window.requestAnimationFrame;                 /* stop the old page's frame loop */
  window.requestAnimationFrame = () => 0;
  await new Promise((r) => setTimeout(r, 250));
  const top = setTimeout(() => {}, 0);
  for (let i = 0; i <= top; i++) { clearTimeout(i); clearInterval(i); }
  window.requestAnimationFrame = raf;
  document.open(); document.write(p); document.close();
  for (let i = 0; i < 200 && !window.__kx; i++) await new Promise((r) => setTimeout(r, 50));
  if (!window.__kx || !window.__kx.dev_get) throw new Error('bear bot: no dev hooks (not a staging build?)');
}
if (window.__bot) window.__bot.stop();
if (!window.__kx) await inject();
const ex = window.__kx;

/* ---------------------------------------------------------------- 2. reading the game */
const BTN = { L: 1, R: 2, U: 4, D: 8, A: 16, B: 32, GAME: 64, TIME: 128 };
const u8 = () => new Uint8Array(ex.memory.buffer);
const dv = () => new DataView(ex.memory.buffer);
const cstr = (p) => { const m = u8(); let e = p; while (m[e]) e++; return new TextDecoder().decode(m.slice(p, e)); };
const KNOB = {};
for (let i = 0, n = ex.dev_count(1); i < n; i++) KNOB[cstr(ex.dev_name(1, i))] = i;
const g = (name) => { if (!(name in KNOB)) throw new Error('no knob ' + name); return ex.dev_get(1, KNOB[name]); };
/* R, the game's frame state, is a static struct; R.msg is at offset 320 of it (wasm32 layout of game.c as of
 * PR #89, Dec 25; clang --target=wasm32 -Xclang -fdump-record-layouts prints it). checkLayout() below catches a change. */
const R0 = ex.dev_msg() - 320;
const R = {
  now: () => dv().getUint32(R0 + 0, true),
  pxf: () => dv().getInt32(R0 + 20, true),
  autoDir: () => dv().getInt8(R0 + 25),
  boost: () => dv().getUint32(R0 + 28, true),
  run: () => u8()[R0 + 41],                       /* R.run: three quick taps set you running on by yourself */   /* R.boost_ms: last A tap that sped up chopping or jigging */
  act: () => u8()[R0 + 48],
  phase: () => u8()[R0 + 49],
  chop: () => dv().getInt32(R0 + 76, true),
  chopTo: () => u8()[R0 + 80],                   /* R.chop_to: a tree fell, walking on to the next of its kind (PR #81) */
  nestPop: () => u8()[R0 + 269],                 /* R.nest_pop: the bird's nest popup is open (PR #81) */
  jigX: () => dv().getInt16(R0 + 456, true),
  banner: () => cstr(R0 + 458),
  showPack: () => u8()[R0 + 536], craftOpen: () => u8()[R0 + 537], craftSel: () => u8()[R0 + 538],
  packSel: () => u8()[R0 + 539], packCard: () => u8()[R0 + 541], shopOpen: () => u8()[R0 + 542],
  arrState: () => u8()[R0 + 544],
  bearX: () => dv().getInt32(R0 + 640, true) >> 8,
  bearUntil: () => dv().getUint32(R0 + 652, true),
  beastsOk: () => u8()[R0 + 656],
  sitting: () => u8()[R0 + 658],
  bearMad: () => u8()[R0 + 684],
  away: () => u8()[R0 + 700],
  menuOpen: () => u8()[R0 + 756], menuSel: () => u8()[R0 + 757],
  charOpen: () => u8()[R0 + 759], info: () => u8()[R0 + 761], intro: () => u8()[R0 + 762], codePop: () => u8()[R0 + 763],
  nameOpen: () => u8()[R0 + 764], radioOpen: () => 0,
};
const msg = () => cstr(ex.dev_msg());
function checkLayout() {
  const a = R.now(), b = Math.floor(performance.now()) >>> 0;
  if (Math.abs(a - b) > 5000) throw new Error('bear bot: R layout? now ' + a + ' vs ' + b);
  if (Math.abs((R.pxf() >> 8) - g('x')) > 1) throw new Error('bear bot: R layout? pxf ' + (R.pxf() >> 8) + ' vs ' + g('x'));
}
checkLayout();

/* ---------------------------------------------------------------- 3. the world (game.c) */
const SPRUCE = 0, BIRCH = 1, PINE = 2, MAPLE = 3;
const KIND = [
  { name: 'spruce', req: 1, xp: 10, ms: 15000 }, { name: 'birch', req: 15, xp: 40, ms: 30000 },
  { name: 'pine', req: 10, xp: 25, ms: 15000 }, { name: 'maple', req: 20, xp: 60, ms: 35000 }];
/* TREE_POS, in its order (tree(i) keeps the same order) */
const TREES = [
  [1820, BIRCH], [1872, PINE], [1924, BIRCH], [1982, SPRUCE], [2040, PINE], [2104, BIRCH], [2164, PINE], [2226, SPRUCE], [2288, BIRCH], [2350, PINE],
  [2440, PINE], [2482, SPRUCE], [2522, SPRUCE], [2566, SPRUCE], [2606, PINE], [2650, SPRUCE], [2690, SPRUCE],
  [40, BIRCH], [96, BIRCH], [588, PINE], [746, PINE], [442, BIRCH],
  [1152, SPRUCE], [1210, PINE], [1268, SPRUCE], [1326, SPRUCE], [1390, PINE], [1450, SPRUCE], [1512, SPRUCE], [1574, PINE], [1636, SPRUCE], [1700, SPRUCE],
  [510, SPRUCE], [562, BIRCH], [615, SPRUCE], [665, BIRCH], [720, SPRUCE], [772, BIRCH],
  [4526, MAPLE], [4568, MAPLE]].map(([x, k]) => ({ x, k }));
/* where to stand for A: tree_at() takes the first tree within 14 px, so no other tree may be that close.
 * walkTo(stand, 1) can stop 1 px off, so keep 2 px of margin both ways: at 761 for the birch at 772 the
 * bot once stood at 760, 14 px from the pine at 746, and got ONLY A STUMP on every trip (Dec 24 run). */
const STAND_MARGIN = 2;
for (const t of TREES) {
  for (const off of [-12, -11, -9, -7, -5, -3, 0, 3, 5, 7, 9, 11, 12]) {
    if (Math.abs(off) > 14 - STAND_MARGIN) continue;
    if (TREES.every((u) => u === t || Math.abs(u.x - (t.x + off)) > 14 + STAND_MARGIN)) { t.stand = t.x + off; break; }
  }
  if (t.stand === undefined) throw new Error('bear bot: no place to stand at ' + t.x);
}
const HATCH = 2856, STOVE = 2790, BENCH_SPOT = 2720, BED = 2885, CORE_X = 2744, RADIO_FACE = 2909;
const ROOM_W = [72, 72, 72, 72, 56];
const HOLE_X = 3044, CAVE_X = 5224, CAVE_W0 = 4628, CAVE_W1 = 5316;
const WALK = 88;                                   /* px a second, a little under the game's ~90 */
const lv = (xp) => Math.min(33, Math.floor(Math.sqrt(Math.floor(xp / 12))) + 1);
const XP20 = 12 * 19 * 19;
const bunkerLeft = (rooms) => CORE_X - ROOM_W.slice(0, rooms).reduce((a, b) => a + b, 0);
/* the workbench list (CRAFT_ORDER) and the recipes, [tier] */
const CRAFT_ORDER = ['bucket', 'spoon', 'rod', 'sled', 'bow', 'arrows', 'tips', 'kirp', 'skis', 'tent', 'pack', 'cellar', 'shed', 'smoke', 'still'];
const RECIPE = {
  bucket: [{ lv: 1, sp: 1, xp: 10 }, { lv: 3, p: 4, bones: 4, xp: 40 }],
  sled: [{ lv: 1, sp: 6, xp: 25 }, { lv: 3, p: 6, xp: 60 }, { lv: 6, b: 6, xp: 120 }],
  bow: [{ lv: 1, sp: 4, xp: 30 }, { lv: 5, m: 3, bones: 6, xp: 80 }],
  arrows: [{ lv: 1, sp: 1, bones: 2, xp: 8 }],
  tent: [{ lv: 1, b: 4, xp: 60 }],
  shed: [{ lv: 2, sp: 8, xp: 50 }, { lv: 5, p: 8, xp: 100 }],
  smoke: [{ lv: 4, p: 6, xp: 60 }],
  still: [{ lv: 5, b: 6, xp: 80 }],
};
const ROOMS = [{ name: 'workshop', sp: 6 }, { name: 'woodshed', sp: 10 }, { name: 'cellar', sp: 8, p: 2 }, { name: 'smokehouse', p: 4, b: 6 }, { name: 'puskar room', p: 4, b: 8 }];
const RAW = new Set([1, 3, 8, 11, 14, 17, 20, 23, 26, 29, 32]);

/* The save's tree arrays: found by their kinds (Tree is {int8 left, uint8 kind, uint8 nest, pad, int32 back};
 * nest was a pad byte before PR #81, so it is not checked). */
function findTrees(first, n) {
  const m = u8(), kinds = TREES.slice(first, first + n).map((t) => t.k), hits = [];
  for (let a = 0; a + n * 8 < m.length; a += 4) {
    let ok = true;
    for (let j = 0; j < n && ok; j++) {
      const o = a + j * 8;
      ok = m[o + 1] === kinds[j] && m[o + 3] === 0 && (m[o] <= 3 || m[o] >= 0xfd);
    }
    if (ok) hits.push(a);
  }
  /* the save blob has copies too (the load buffer, the last save): the live one is in S, just after S.px */
  const live = hits.filter((a) => a > S_PX && a - S_PX < 4096);
  if (live.length !== 1) throw new Error('bear bot: tree array ' + first + ' found ' + hits.length + ' times, ' + live.length + ' in S');
  return live[0];
}
/* &S.px from the dev knob table: Knob is {name, group, help, p, ...}, found by its name pointer */
const S_PX = (() => {
  const name = ex.dev_name(1, KNOB.x), d = dv(), found = [];
  for (let a = 0; a + 16 < d.byteLength; a += 4) if (d.getUint32(a, true) === name && d.getUint32(a + 4, true) === ex.dev_group(1, KNOB.x)) found.push(d.getUint32(a + 12, true));
  if (found.length !== 1 || d.getInt16(found[0], true) !== g('x')) throw new Error('bear bot: no S.px');
  return found[0];
})();
/* S, the save, starts 52 before S.px (same build and same way to print the layout as R above) */
const S0 = S_PX - 52, MODES = ['normal', 'easy', 'harsh'];
if (dv().getInt32(S0 + 20, true) !== g('born') || dv().getInt8(S0 + 55) !== g('hearts')) throw new Error('bear bot: S layout?');
const winterMode = () => MODES[u8()[S0 + 976]];          /* S.mode */
const bearHits = () => u8()[S0 + 1024];                  /* S.bear_hits: they stay when you leave the cave */
const harshAll = () => u8()[S0 + 1652];                  /* S.hard_all: harsh from the start, the menu's mode row never touched */
const TREE_AT = [findTrees(0, 17), findTrees(17, 21)];
const treeAddr = (i) => i < 17 ? TREE_AT[0] + i * 8 : TREE_AT[1] + (i - 17) * 8;
function tree(i) {
  if (i >= 38) return { left: mapleLeft[i - 38], back: 0 };
  const a = treeAddr(i);
  return { left: dv().getInt8(a), back: dv().getInt32(a + 4, true) };
}
const mapleLeft = [3, 3];

/* everything the bot looks at, once a frame */
function st() {
  const s = {
    x: g('x'), under: g('under'), t: g('game_min'), born: g('born'), hp: g('hearts'), energy: g('energy'), food: g('food'),
    asleep: g('asleep'), wc: g('wc_xp'), craft: g('craft_xp'), sp: g('box_spruce'), p: g('box_pine'), b: g('box_birch'), m: g('box_maple'),
    bones: g('bones'), rooms: g('rooms'), sled: g('sled'), sledTier: g('tier_sled'), bow: g('bow'), arrows: g('arrows'),
    npack: g('pack'), stove: g('stove'), dead: ex.dev_info(0), zone: ex.dev_info(1), sledCap: ex.dev_info(10),
    act: R.act(), chop: R.chop(), jig: R.jigX(), now: R.now(),
  };
  s.box = s.sp + s.p + s.b + s.m;
  s.boxCap = s.rooms > 1 ? 60 + 30 * shedTier : 30;
  s.wlv = lv(s.wc); s.clv = lv(s.craft);
  return s;
}

/* ---------------------------------------------------------------- 4. the bot's own memory */
/* what the dev hooks don't show (bucket, tent, woodshed tier, radio room), kept over a reload of this script */
const MINE = SLOT ? 'bearbot.mine.' + SLOT : 'bearbot.mine';
let { shedTier = 0, bucket = 0, tent = 0, radio = 0, route = 99 } = JSON.parse(localStorage.getItem(MINE) || '{}');
const keep = () => localStorage.setItem(MINE, JSON.stringify({ shedTier, bucket, tent, radio, route }));
const log = [];
function say(...a) {
  const s = st(), line = `[${fmt(s.t - s.born)}] ` + a.join(' ');
  log.push(line); if (log.length > 400) log.shift();
  console.log('BEARBOT' + SLOT + ' ' + line);
}
const fmt = (min) => `${Math.floor(min / 60)}h${String(min % 60).padStart(2, '0')}`;

/* ---------------------------------------------------------------- 5. pressing buttons
 * Tasks are generators; tick() runs the current one a step every frame. They set bot.btn. */
const bot = { btn: 0, gen: null, running: false, err: null, task: '', log };
function* frames(n = 1) { bot.btn = 0; for (let i = 0; i < n; i++) yield; }
function* tap(b, hold = 2) { bot.btn = b; for (let i = 0; i < hold; i++) yield; bot.btn = 0; yield; yield; }
/* Keep tapping A while chopping or jigging: each tap keeps the work at 200 % for TUN.spam_ms (450 ms).
 * Tap as soon as the work starts (the A that starts it gives no boost) and then every SPAM_MS, well inside
 * the window, so the boost never lapses. A press is 1 frame down, 1 up: the next one can come 2 frames later. */
const SPAM_MS = 120;
let spamLast = 0;
function* spamA() {
  if (R.now() - spamLast >= SPAM_MS || R.now() - R.boost() >= 400) { spamLast = R.now(); bot.btn = BTN.A; yield; bot.btn = 0; yield; return; }
  bot.btn = 0; yield;
}
function* waitMs(ms) { const t = R.now(); bot.btn = 0; while (R.now() - t < ms) yield; }
function* until(cond, ms = 15000) { const t = R.now(); bot.btn = 0; while (!cond()) { if (R.now() - t > ms) return false; yield; } return true; }
function* idle(ms = 8000) { return yield* until(() => R.act() === 0, ms); }
/* Running (Silver, Dec 23): three quick taps the same way run on by themselves at TUN.run_pct (120 %) of the
 * walk; it costs TUN.run_energy (6) points a second and stops by itself at TUN.run_stop (20), where the walk
 * goes on. The route waits on regrowing trees and sleeps them off, so energy is mostly spare; still, only
 * run a long way with energy to spare. A tap the other way stops it short of x; the hold below does the rest. */
/* Below energy_tired (20) the walk slows, half speed at 0, and a new winter starts at 66: the first trip ran
 * it down to 20 with the game's own stop. So start only with energy to spare and stop well before that. */
const RUN_MIN_PX = 160, RUN_MIN_ENERGY = 60, RUN_KEEP_ENERGY = 45, RUN_STOP_PX = 10;
let saveRun = false;                                   /* the second pines wait for regrowth anyway: keep the running for the maples */
function* runTo(x) {
  if (saveRun) return;
  const left = () => x - R.pxf() / 256;
  if (Math.abs(left()) < RUN_MIN_PX || g('energy') < RUN_MIN_ENERGY || st().act) return;
  const dir = left() > 0 ? BTN.R : BTN.L, back = dir === BTN.R ? BTN.L : BTN.R;
  if (R.autoDir()) { yield* tap(back, 1); yield* waitMs(480); }
  for (let k = 0; k < 3; k++) { bot.btn = dir; yield; bot.btn = 0; yield; }
  if (!R.autoDir()) return;                                  /* busy or a wall: walk it */
  for (let guard = 0; guard < 60 * 120; guard++) {
    const d = left() * (dir === BTN.R ? 1 : -1);
    if (!R.autoDir() || st().act) break;                     /* stopped by itself (a wall, an action) */
    if (d <= RUN_STOP_PX || g('energy') < RUN_KEEP_ENERGY) { bot.btn = back; yield; break; }  /* one frame the other way stops it */
    bot.btn = 0; yield;
  }
  bot.btn = 0; yield;   /* the hold that follows goes on the same way, not the stop tap's: no double tap */
}
/* walk to x: hold the way there; a long walk is a single press, so no double tap starts by mistake */
function* walkTo(x, tol = 2, run = true) {
  if (run) yield* runTo(x);
  let last = 0, best = Infinity, bestT = R.now();
  for (let guard = 0; guard < 60 * 120; guard++) {
    const px = R.pxf() / 256, d = x - px;
    if (Math.abs(d) <= tol) break;
    if (Math.abs(d) < best - 0.5) { best = Math.abs(d); bestT = R.now(); }
    else if (R.now() - bestT > 1500 && !st().act) { say('walk stuck at', Math.round(px), 'going to', x); break; }   /* a wall */
    const dir = d > 0 ? BTN.R : BTN.L;
    if (last && dir !== last) { yield* frames(1); yield* waitMs(480); bestT = R.now(); }   /* turning back: no double tap */
    if (R.autoDir()) { yield* tap(dir === BTN.R ? BTN.L : BTN.R, 1); yield* waitMs(480); bestT = R.now(); }
    last = dir; bot.btn = dir; yield;
    if (st().act) { bot.btn = 0; yield* idle(); bestT = R.now(); }
  }
  bot.btn = 0; yield;
}
function* wake() { if (g('asleep')) { yield* tap(BTN.L); yield* frames(2); } }
function* goOut() {
  yield* wake();
  if (!g('under')) return;
  if (g('under') === 2) { yield* walkTo(HATCH, 3); yield* tap(BTN.U); yield* idle(); }
  yield* walkTo(HATCH, 3); yield* tap(BTN.U); yield* idle();
}
function* goIn() {
  yield* wake();
  if (g('under')) return;
  yield* walkTo(HATCH, 3); yield* tap(BTN.D); yield* idle();
}

/* ---------------------------------------------------------------- 6. at home */
function canPay(s, r) {
  return s.sp >= (r.sp || 0) && s.p >= (r.p || 0) && s.b >= (r.b || 0) && s.m >= (r.m || 0) && s.bones >= (r.bones || 0) && s.clv >= (r.lv || 1);
}
function* craft(item) {
  const s0 = st();
  yield* walkTo(BENCH_SPOT, 3);
  yield* tap(BTN.A);
  if (!(yield* until(() => R.craftOpen(), 1000))) { say('bench did not open for', item); return false; }
  const want = CRAFT_ORDER.indexOf(item);
  for (let guard = 0; guard < 20 && R.craftSel() !== want; guard++) {
    const n = CRAFT_ORDER.length, cur = R.craftSel(), down = (want - cur + n) % n <= n / 2;
    yield* tap(down ? BTN.D : BTN.U);
  }
  yield* tap(BTN.A);
  yield* frames(2);
  if (R.craftOpen()) { yield* tap(BTN.B); say('could not make', item, '(' + msg() + ')'); return false; }
  yield* idle(15000);                                   /* craft_ms 4800 since PR #81 */
  const ok = st().craft > s0.craft;
  say(ok ? 'made' : 'failed', item, ok ? `(crafting ${st().clv})` : msg());
  return ok;
}
/* the next tier of an item that the bot wants and can pay now */
function nextCraft(s, sink) {
  const reserveBones = s.bow < 2 ? 6 : 0;
  const tiers = { sled: s.sledTier, bow: s.bow, bucket, shed: shedTier, tent };
  const order = ['sled', 'bow', 'bucket', 'arrows', 'shed'];
  if (sink) order.push('tent');
  for (const it of order) {
    const list = RECIPE[it], t = it === 'arrows' ? 0 : tiers[it];
    if (t >= list.length) continue;
    if (it === 'bow' && t === 1) continue;                 /* the maple bow is made on purpose */
    if (it === 'shed' && s.rooms < 2) continue;
    if (it === 'arrows' && (s.arrows >= 15 || s.bones - 2 < reserveBones || s.bow < 1)) continue;
    const r = list[t];
    if (canPay(s, r)) return it;
  }
  return null;
}
function* crafts(sink) {
  if (st().rooms < 1) yield* dig(false);                 /* the bench is in the workshop: dig it first */
  if (st().rooms < 1) return;
  for (let guard = 0; guard < 12; guard++) {
    const s = st(), it = nextCraft(s, sink);
    if (!it) return;
    const ok = yield* craft(it);
    if (!ok) return;
    if (it === 'bucket') bucket++;
    if (it === 'shed') shedTier++;
    if (it === 'tent') tent++;
    keep();
  }
}
function* dig(sinkOnly, upTo = 9) {
  for (let guard = 0; guard < 6; guard++) {
    const s = st();
    const r = ROOMS[s.rooms];
    if (!r || s.rooms >= upTo || !canPay(s, r)) break;
    if (s.rooms >= 2 && !sinkOnly) break;           /* past the woodshed only to make room */
    yield* walkTo(bunkerLeft(s.rooms) + 9, 3);
    yield* tap(BTN.A); yield* frames(3);
    yield* tap(BTN.A); yield* frames(3);
    yield* idle(9000);
    yield* until(() => g('rooms') > s.rooms, 3000);
    if (g('rooms') <= s.rooms) { say('dig failed:', msg()); break; }
    say('dug the', r.name);
    if (!sinkOnly && s.rooms >= 1) break;
  }
  const s = st();
  if (sinkOnly && !radio && s.sp >= 6 && s.p >= 4) {     /* the radio room (6 spruce, 4 pine): logs out of the box */
    yield* walkTo(RADIO_FACE, 2);
    yield* tap(BTN.A); yield* frames(3); yield* tap(BTN.A); yield* frames(3); yield* idle(9000);
    if (st().sp < s.sp) { radio = 1; keep(); say('dug the radio room'); } else say('radio dig failed:', msg());
  }
}
/* burn logs in the stove until n more fit in the box (DOWN there puts in the plainest wood; it was UP before Dec 24) */
function* burn(n) {
  let done = 0;
  for (let guard = 0; guard < n + 5 && done < n; guard++) {
    const s = st();
    if (s.sp + s.p <= 0) break;
    yield* walkTo(STOVE, 3);
    const before = s.box;
    yield* tap(BTN.D); yield* frames(2); yield* idle();
    if (st().box >= before) { say('stove:', msg()); break; }
    done++;
  }
  if (done) say('fed the stove', done, 'logs');
  return done;
}
function* homeWork() {
  for (let round = 0; round < 6; round++) {
    yield* dig(false);
    yield* crafts(false);
    let s = st();
    if (!s.sled && s.box <= s.boxCap - Math.min(10, s.sledCap)) break;
    /* the sled still has logs (the box was full), or nearly full: make room */
    yield* dig(true);
    yield* crafts(true);
    s = st();
    const need = s.sled - (s.boxCap - s.box);
    if (need > 0) yield* burn(need);
    s = st();
    if (!s.sled) break;
    if (s.box >= s.boxCap) { say('box full, stove full: logs stay on the sled'); break; }
    yield* goOut(); yield* goIn();                      /* climbing down unloads the sled */
  }
}
function edible(k) { return k && !RAW.has(k); }
function* cookAll() {
  for (let guard = 0; guard < 20; guard++) {
    let raw = 0;
    for (let i = 0; i < g('pack'); i++) if (RAW.has(ex.dev_item(i, 0))) raw++;
    if (!raw || g('stove') <= 0) return;
    yield* walkTo(STOVE, 3);
    /* since PR #81 one A cooks every raw fish in the pack, TUN.cook_ms (5440) each, and A does not stop it */
    yield* tap(BTN.A); yield* frames(2); yield* idle(8000 + 7000 * raw);
  }
}
function* eatAll() {
  if (!g('pack')) return;
  yield* tap(BTN.TIME); yield* frames(2);
  yield* tap(BTN.L);
  for (let guard = 0; guard < 20 && R.packSel() > 0; guard++) yield* tap(BTN.L);
  for (let guard = 0; guard < 30; guard++) {
    if (!g('pack') || !edible(ex.dev_item(0, 0)) || R.packSel() !== 0 || !R.showPack()) break;
    const n = g('pack');
    yield* tap(BTN.A); yield* frames(2); yield* idle();
    if (g('pack') >= n) break;
  }
  if (R.showPack()) yield* tap(BTN.TIME);
  say('ate; bones', g('bones'));
}
function* sleep() {
  yield* goIn();
  if (g('asleep')) return;
  yield* walkTo(BED, 3);
  yield* tap(BTN.A); yield* frames(2);
}

/* ---------------------------------------------------------------- 7. bones: jig at a lake hole */
/* A hole gives TUN.hole_catches (10) fish, then is FISHED OUT for an hour; holes must be hole_gap (48) apart.
 * So jig at the first spot east of the lake's edge (holes start at x 3028) whose hole still has fish, or
 * where a new one may go, and move on to the next spot when it runs out. */
const HOLE_GAP = 48, HOLE_END = 3572;                 /* short of the far ice */
function holeNear(x, r) { for (let i = 0; i < g('holes'); i++) if (Math.abs(ex.dev_hole(i, 0) - x) < r) return i; return -1; }
/* Holes lie a few px off where the bot meant to drill (it stops within 2 px), so measure from the real ones:
 * fixed 48 px spots gave TOO CLOSE (Dec 25 run). */
function fishSpot(skip) {
  const bad = (x) => skip.some((u) => Math.abs(u - x) < 24), open = [];
  for (let i = 0; i < g('holes'); i++) { const x = ex.dev_hole(i, 0); if (x >= HOLE_X - 13 && x <= HOLE_END && !ex.dev_hole(i, 5) && !ex.dev_hole(i, 1) && !bad(x)) open.push(x); }   /* has fish, no line in it */
  if (open.length) return Math.min(...open);
  for (let x = HOLE_X; x <= HOLE_END; x += 2) if (!bad(x) && holeNear(x, HOLE_GAP + 3) < 0) return x;   /* room to drill */
  return null;
}
let noFishUntil = -1;                                  /* game min: a trip that caught nothing, so don't go straight back */
function* fish() {
  if (st().t < noFishUntil) { yield* sleep(); yield* waitMs(4000); return; }   /* the holes refill: wait, and yield */
  const pack0 = g('pack');
  yield* goOut();
  const skip = [], t0 = R.now();
  let full = false;
  spamLast = 0;
  while (R.now() - t0 < 12 * 60000 && g('pack') < 12 && !full) {
    const x = fishSpot(skip);
    if (x === null) { say('no hole with fish left'); break; }
    yield* walkTo(x, 2);
    if (holeNear(x, 13) < 0) { yield* tap(BTN.A); yield* frames(2); yield* idle(); }
    if (holeNear(x, 13) < 0) { say('could not drill at', x, msg()); skip.push(x); continue; }
    say('jigging at', x);
    let quiet = 0, fails = 0, pressed = false;   /* pressed: the msg is the answer to our DOWN, not an old one */
    while (R.now() - t0 < 12 * 60000) {
      if (R.nestPop()) { say('a bottle on the kirp'); yield* tap(BTN.B); yield* frames(2); continue; }   /* its popup eats the buttons */
      const s = st();
      if (s.npack >= 12) break;
      if (s.jig) { quiet = 0; fails = 0; yield* spamA(); continue; }
      if (!s.act) {
        if (++quiet > 3) {                     /* landed and idle: jig again at once */
          const m = pressed ? msg() : '';
          if (/FISHED OUT/.test(m)) { say('fished out at', x); skip.push(x); break; }
          if (/PACK FULL/.test(m)) { full = true; break; }
          if (++fails > 3) { say('jig will not start at', x, m); skip.push(x); break; }
          yield* walkTo(x, 6, false);
          yield* tap(BTN.D); quiet = 0; pressed = true;
        }
      } else quiet = 0;
      bot.btn = 0; yield;
    }
  }
  bot.btn = 0;
  if (g('pack') <= pack0) { noFishUntil = st().t + 20; say('caught nothing: no fishing for 20 min'); }
  say('pack', g('pack'));
}

/* ---------------------------------------------------------------- 8. wood: plan a trip */
function chopSecs(k, wlv) {
  const pct = Math.max(40, 100 - 4 * (wlv - KIND[k].req));
  const swings = Math.max(1, Math.round(KIND[k].ms / 3 * pct / 100 / 800));
  return swings * 0.42 + 0.1;
}
/* Farthest first along the woods, west of home, filling the free room on the sled; a tree that grows back
 * by the time the bot would get there counts (up to 40 s early). */
function plan(s, slack = 40) {
  const cap0 = s.sledCap - s.sled;
  let cap = cap0, xp = s.wc, pos = s.under ? HATCH : s.x, time = s.under ? 2 : 0, logs = 0;
  const visit = [];
  const order = TREES.map((t, i) => i).filter((i) => i < 38).sort((a, b) => TREES[a].x - TREES[b].x);
  for (const i of order) {
    if (cap <= 0) break;
    const t = TREES[i], tr = tree(i), stand = t.stand;
    if (lv(xp) < KIND[t.k].req) continue;
    const arrive = time + Math.abs(pos - stand) / WALK;
    const ready = tr.left > 0 ? 0 : (tr.back - s.t) * 60 + 30;
    if (ready > arrive + slack) continue;
    const n = Math.min(tr.left > 0 ? tr.left : 3, cap);
    time = Math.max(arrive, ready) + n * chopSecs(t.k, lv(xp));
    xp += n * KIND[t.k].xp; cap -= n; logs += n; pos = stand; visit.push(i);
  }
  return { visit, logs, cap0, xp, secs: time + Math.abs(pos - HATCH) / WALK };
}
/* Trees grow back when the game minute turns. tick() notes when it last did, so this is good to a frame. */
let minNow = -1, minAt = 0;
function clock() { const t = g('game_min'); if (t !== minNow) { minAt = minNow < 0 ? R.now() - 30000 : R.now(); minNow = t; } }
function secsToReady(i) { const tr = tree(i); return tr.left > 0 ? 0 : Math.max(0, (tr.back - minNow) * 60 - (R.now() - minAt) / 1000); }
/* logs that grow back within m minutes and are not in the plan */
function soon(s, p, m) {
  let n = 0;
  for (let i = 0; i < 38; i++) {
    if (p.visit.includes(i) || lv(p.xp) < KIND[TREES[i].k].req) continue;
    const tr = tree(i);
    if (tr.left <= 0 && tr.back - s.t <= m) n += 3;
  }
  return n;
}
function* chopTree(i) {
  const t = TREES[i];
  yield* walkTo(t.stand, 1);
  yield* until(() => tree(i).left > 0, 120000);        /* grows back on the minute: wait here a little */
  if (tree(i).left <= 0) { say('still a stump at', t.x); return; }
  /* PR #81: A by a bird's nest (20 px) takes the nest, not the tree, and opens a popup that eats A for a
   * second. B shuts it. Only press B when something is open: in the woods a bare B shoots an arrow. */
  for (let k = 0; k < 3; k++) {
    if (R.nestPop()) { yield* tap(BTN.B); yield* frames(2); }
    yield* tap(BTN.A); yield* frames(2);
    if (R.chop() >= 0) break;
    if (R.nestPop()) say('took a nest at', t.x, '(bones ' + g('bones') + ')');
    else break;
  }
  if (R.nestPop()) { yield* tap(BTN.B); yield* frames(2); }
  if (R.chop() < 0) { say('no chop at', t.x, msg()); return; }
  spamLast = 0;
  const was20 = g('wc_xp') >= XP20;
  while (R.chop() >= 0 && (was20 || g('wc_xp') < XP20)) yield* spamA();         /* a nest taken meanwhile: its popup eats A for a second, then A shuts it */
  /* PR #81 (chop_walk_px): a fallen tree walks you on to the next of its kind. The bot keeps its own route:
   * B stops that walk (the game's own B:STOP, no arrow is shot while it walks). */
  for (let k = 0; k < 3 && R.chopTo(); k++) { yield* tap(BTN.B); yield* frames(2); }
  if (i >= 38) mapleLeft[i - 38] = Math.max(0, mapleLeft[i - 38] - 3);
}
/* Woodcutting 20 out in the woods: straight on to the maples, not home first */
function* maplesNow() {
  const s = st();
  if (s.wc < XP20 || s.bow >= 2 || s.m >= 3 || s.sled + 3 > s.sledCap) return false;
  saveRun = false;
  bot.task = 'maple'; say('woodcutting 20: straight to the maples');
  yield* chopTree(38);
  return true;
}
function* trip(p) {
  yield* goOut();
  for (const i of p.visit) {
    const s = st();
    if (s.sled >= s.sledCap) break;
    if (lv(s.wc) < KIND[TREES[i].k].req) continue;
    yield* chopTree(i);
    if (yield* maplesNow()) break;
  }
  const s = st();
  say(`trip done: sled ${s.sled}, woodcutting ${s.wlv} (${s.wc} xp)`);
  yield* goIn();
}

/* The trips that decide the time. The end waits for the second pine wave (all 11 are needed for level 20), and that
 * for the last pine of the first wave + 45 min. That comes after 16 of the second wave's 17 spruces (level 10), each
 * 30 min after its first fall. So the first spruces, the second spruces and the first pines go in the order
 * below, at once and with nothing done at home in between but the first sled. The third spruces and the
 * birches have about 10 min to spare: plan() does them. The last two trips are the second pines.
 * The order comes from a search over a model of the walking, chopping and regrowth times (Dec 25).
 * A trip takes the trees in order till the sled is full; a tree cut in part is done by the next one. */
const treeAtX = (x) => { const i = TREES.findIndex((t) => t.x === x); if (i < 0) throw new Error('no tree at ' + x); return i; };
const ROUTE = [
  /* 0h00: the first spruces */
  [1636, 1982, 2226, 2650], [2650, 2690, 2482, 2522, 2566], [1512, 1700, 1268, 1450, 1326], [1152, 720, 615, 510],
  /* 0h30: the second spruces (510 last, not needed for level 10) and the first pines */
  [1982, 1636, 2226], [2566, 2522, 2482, 2690, 2650], [1268, 1326, 1450, 1512, 1700], [1152, 615, 720, 1390, 2040],
  [2606, 2350, 2440], [1872, 1574, 1210, 746, 588], [2164, 510],
  /* 1h18: the second pines, ending on the way to the maples */
  [1390, 2606, 2040, 2350], [588, 746, 1210, 1574, 1872, 2440, 2164]].map((r) => r.map(treeAtX));
const R_PINE2 = 11;                                    /* the first step of the second pines */
const PINE2_XP = XP20 - 33 * 25;                       /* from here the second pines are enough */
/* s until the next route trip should leave home; null: no route trip now, plan() decides */
function routeHold(s) {
  if (route >= ROUTE.length || (route >= R_PINE2 && s.wc < PINE2_XP)) return null;
  const pos = s.under ? HATCH : s.x, walk = (i) => Math.abs(pos - TREES[i].stand) / WALK + (s.under ? 3 : 0);
  const soonest = Math.min(...ROUTE[route].map(secsToReady)), first = ROUTE[route].find((i) => secsToReady(i) <= soonest + 110);   /* not one the last trip has cut */
  return Math.max(0, secsToReady(first) - walk(first) - 4);
}
function* routeTrip() {
  const n = route, visit = ROUTE[n];
  saveRun = n >= R_PINE2;
  say(`route ${n + 1}/${ROUTE.length}: ${visit.map((i) => TREES[i].x).join(',')}`);
  yield* goOut();
  for (const i of visit) {
    const s = st();
    if (s.sled >= s.sledCap) break;
    if (lv(s.wc) < KIND[TREES[i].k].req || secsToReady(i) > 110) continue;
    yield* chopTree(i);
    if (yield* maplesNow()) break;
  }
  route = n + 1; keep(); saveRun = false;
  const s = st();
  say(`trip done: sled ${s.sled}, woodcutting ${s.wlv} (${s.wc} xp)`);
  yield* goIn();
  if (n === 0) { yield* dig(false, 1); if (st().sledTier < 1) yield* craft('sled'); }
  if (st().sled) { say('box full on the route'); yield* homeWork(); }
}
/* before a route wave: room in the box for all of its logs, so no trip has to stop for that */
function* makeRoom(free) {
  let s = st();
  if (s.boxCap - s.box >= free) return;
  yield* goIn(); yield* crafts(true);
  s = st(); if (s.boxCap - s.box < free) { yield* dig(true); yield* crafts(true); }
  s = st(); const n = Math.min(free - (s.boxCap - s.box), s.sp + s.p - 4);
  if (n > 0) yield* burn(n);
}

/* ---------------------------------------------------------------- 9. the bear
 * From bear_update (game.c): it smells you at 120 px, comes at 70 px/s, stops 34 px away and swipes 500 ms after it
 * got there, then every 1400 ms. An arrow stops it for 250 ms. A shot holds the bot still for its draw + 400 ms.
 * Running gains 38 px a second on it, mostly too little for 10 arrows before the east wall: the old fight took its
 * hits there, 182 of 200 lost a heart or two. Running through it does not help: it stops within its reach, so that
 * takes 0.63 s and the swipe 0.5. The rope does: from the press on you are outside, it calms down and pads off, and
 * the arrows in it stay. So with 3 hearts the bot goes up as it comes past the rope, unless the hits still
 * needed fit in before the wall, and comes back when they do. With 5 hearts it stays and shoots: faster.
 * 200 fights in tools/bear_sim.mjs (BEAR_SIM_FIGHTS) check it. */
const BEAR_REACH = 34, BEAR_CHARGE = 70, RUN_PX = 108;
const SHOT_REACH = 138, SHOT_FULL = 192;                 /* px: a 60 % draw reaches 141, a full one 215; a calm bear may walk off meanwhile */
const SHOT_END = 42;                                     /* px: the bear is still this far off when a shot is over, also if it missed */
const DARK_X_GUARD = 4396;
const bearNeeds = () => Math.max(0, 10 - bearHits());
const shotBusy = (draw) => (draw + 400 + 70) / 1000;     /* s a shot holds the bot still, with a few frames for the turn */
/* Can r more arrows go in before the wall, room px behind the bot, with the bear d px off? The last one only has to hit
 * before the swipe lands. */
function canFinish(d, room, r) {
  let stall = 0.25;
  for (let guard = 0; guard < 40; guard++) {
    if (r <= 0) return true;
    if (r === 1 && stall + Math.max(0, d - BEAR_REACH) / BEAR_CHARGE + 0.5 > 0.36 + d / 330 + 0.2) return true;
    const goal = SHOT_END + BEAR_CHARGE * (shotBusy(370) - stall);
    if (d >= goal) { d -= BEAR_CHARGE * (shotBusy(370) - stall); r--; stall = 0.1; continue; }   /* the sting is partly over by then */
    const need = (goal - d + 8) * RUN_PX / (RUN_PX - BEAR_CHARGE);   /* 8: starting and turning */
    if (need > room) return false;
    room -= need; d = goal; stall = 0;
  }
  return false;
}
let faceTo = 0;                                          /* the way the last press turned the bot */
/* run that way: three taps, then it goes on by itself; call it every frame */
function* runWay(dir) {
  if (R.autoDir() === (dir === BTN.R ? 1 : -1) && R.run()) { bot.btn = 0; yield; return; }
  bot.btn = 0; yield;
  for (let k = 0; k < 3; k++) { bot.btn = dir; yield; bot.btn = 0; yield; }
  faceTo = dir;
}
function* shoot(dir, ms) {
  if (faceTo !== dir || R.autoDir()) { bot.btn = 0; yield; yield* tap(dir, 1); faceTo = dir; }
  const t0 = R.now();
  bot.btn = BTN.B; yield; yield;
  while (R.now() - t0 < ms) yield;
  bot.btn = 0; yield;
  yield* idle(3000);
}
/* Up the rope: from the press on you count as outside, so the bear can't swipe during the climb. */
function* leaveCave(why) {
  bot.fight.doing = 'leave'; say('out of the cave:', why);
  for (let guard = 0; guard < 60 * 40 && g('under'); guard++) {
    const d = CAVE_X - st().x;
    if (Math.abs(d) <= 7 && !st().act) { bot.btn = 0; yield; yield* tap(BTN.U); yield* idle(5000); }
    else if (Math.abs(d) > 24) yield* runWay(d > 0 ? BTN.R : BTN.L);
    else if (R.autoDir()) { bot.btn = 0; yield; }           /* running on: it comes past the rope */
    else { bot.btn = d > 0 ? BTN.R : BTN.L; faceTo = bot.btn; yield; }
  }
  return !g('under');
}
/* 'won', 'lost' (knocked out: arrows and bones gone) or 'arrows' (out of them, and out of the cave) */
function* fight() {
  yield* goOut();
  yield* walkTo(CAVE_X, 3, false);   /* walk: the fight runs, and running needs energy over 20 */
  if (!bot.fight) bot.fight = { t0: R.now(), hp: g('hearts'), hits: [], shots: 0, left: 0, doing: '' };
  const f = bot.fight;
  for (;;) {
    /* back for the rest: when it has padded off far enough (18 px a second, back to its den) */
    if (bearHits()) yield* until(() => { const d = Math.abs(R.bearX() - CAVE_X); return d > 128 && (d > 190 || canFinish(d - 10, CAVE_W1 - CAVE_X, bearNeeds())); }, 60000);
    yield* tap(BTN.D); yield* idle(5000);
    if (!g('under')) throw new Error('could not climb into the cave');
    say('in the cave; hearts', g('hearts'), 'arrows', g('arrows'), 'energy', g('energy'));
    faceTo = 0;
    const out = yield* fightInside(f);
    if (out !== 'again') return out;
  }
}
function* fightInside(f) {
  const hp0 = g('hearts'), careful = hp0 <= 3;
  for (let guard = 0; guard < 60 * 180; guard++) {
    const s = st();
    if (/BEAR SPEEDRUN/.test(R.banner()) || bearHits() >= 10) {
      f.secs = +((R.now() - f.t0) / 1000).toFixed(1);
      say('THE BEAR IS DOWN.', R.banner(), `(${f.secs} s, ${f.shots} shots, ${f.hits.length} hits taken)`); bot.btn = 0; return 'won';
    }
    if (!s.under || s.x < DARK_X_GUARD) { say('knocked out:', msg()); return 'lost'; }
    if (s.act) { bot.btn = 0; yield; continue; }
    /* the last heart, lost in here: out, it calms down, the arrows in it stay; then in again with room */
    if (s.hp === 1 && hp0 > 1) return (yield* leaveCave('one heart left')) ? (f.left++, 'again') : 'lost';
    if (!s.arrows && !R.arrState()) return (yield* leaveCave(`no arrows, ${bearNeeds()} to go`)) ? (f.left++, 'arrows') : 'lost';
    const bx = R.bearX(), east = s.x >= bx, d = Math.abs(s.x - bx), mad = R.bearMad();
    const toBear = east ? BTN.L : BTN.R, away = east ? BTN.R : BTN.L;
    if (!mad && d > SHOT_FULL) { f.doing = 'near'; bot.btn = toBear; faceTo = toBear; yield; continue; }
    const stall = mad ? Math.max(0, (R.bearUntil() - R.now()) | 0) / 1000 : 0.25;   /* roaring or stung: it stands */
    const draw = d - BEAR_CHARGE * Math.max(0, 0.36 - stall) > SHOT_REACH ? 610 : 370;
    const busy = (draw + 400 + 70) / 1000, goal = SHOT_END + BEAR_CHARGE * Math.max(0, busy - stall);
    if (s.arrows && d >= goal) { f.doing = 'shot'; f.shots++; yield* shoot(toBear, draw); continue; }
    /* too near for a shot: run off to where there is room for one */
    if (careful && Math.abs(s.x - CAVE_X) <= 6 && !canFinish(d, CAVE_W1 - s.x, bearNeeds())) {
      if (yield* leaveCave(`${bearNeeds()} hits to go, the bear ${d} px off`)) { f.left++; return 'again'; }
    }
    if (east ? s.x < CAVE_W1 - 2 : s.x > CAVE_W0 + 2) { f.doing = 'run'; yield* runWay(away); continue; }
    if (!s.arrows) { bot.btn = 0; yield; continue; }
    f.doing = 'cornered'; f.shots++; yield* shoot(toBear, 370);
  }
  return 'lost';
}

/* ---------------------------------------------------------------- 10. the run */
function* newWinter(mode) {
  yield* frames(5);
  if (R.intro()) yield* tap(BTN.B);
  if (R.away()) yield* tap(BTN.A);
  if (!R.menuOpen()) { yield* tap(BTN.GAME); yield* frames(2); }   /* a first start begins in the menu */
  if (!R.menuOpen()) throw new Error('menu did not open');
  while (R.menuSel() !== 1) yield* tap(BTN.D);
  const rates = [];
  for (let k = 0; k < 3; k++) { rates.push(ex.dev_info(11)); yield* tap(BTN.A); }
  const best = rates.indexOf(mode === 'harsh' ? Math.max(...rates) : Math.min(...rates));   /* the easy winter drains least (60%), the harsh one most (150%) */
  for (let k = 0; k < best; k++) yield* tap(BTN.A);
  say('winter mode picked, food rate', ex.dev_info(11), 'of', rates.join('/'));
  while (R.menuSel() !== 0) yield* tap(BTN.U);
  yield* tap(BTN.U);                                             /* round to the last row: NEW WINTER */
  yield* tap(BTN.A); yield* frames(2); yield* tap(BTN.A); yield* frames(10);
  if (R.menuOpen()) yield* tap(BTN.B);
  if (R.intro()) yield* tap(BTN.B);
  const s = st();
  if (s.t - s.born > 1 || s.sp !== 2 || s.bones) throw new Error('no new winter? ' + JSON.stringify(s));
  if (winterMode() !== mode || (mode === 'harsh') !== !!harshAll() || s.hp !== (mode === 'harsh' ? 3 : 5)) throw new Error(`not a ${mode} winter? ${winterMode()}, hearts ${s.hp}`);
  shedTier = bucket = tent = radio = route = 0; keep(); mapleLeft[0] = mapleLeft[1] = 3;
  say('NEW WINTER,', mode + ', hearts', s.hp);
}
function bonesNeeded(s) {
  const arrowsNeed = Math.max(0, 15 - s.arrows);
  return (s.bow < 2 ? 6 : 0) + 2 * Math.ceil(arrowsNeed / 5);
}
function* main(fresh, mode) {
  if (fresh) yield* newWinter(mode);
  const startT = st().born;
  let homeAt = -1;                                       /* the route step the home work was last done at */
  for (let step = 0; step < 100000; step++) {
    let s = st();
    if (s.dead) throw new Error('the winter ended');
    /* the finish: lv 20 -> a maple tree -> the maple bow -> the cave */
    if (s.wc >= XP20) {
      if (s.bow < 2 && s.m < 3) {
        if (s.sled) { yield* goIn(); yield* homeWork(); }
        bot.task = 'maple'; say('woodcutting 20: to the maples');
        yield* goOut(); yield* chopTree(38);
        if (st().sled < 3) yield* chopTree(39);
        yield* goIn(); yield* homeWork();
        continue;
      }
      if (s.bow < 2) {
        yield* goIn();
        if (s.clv < 5) { yield* crafts(true); if (st().clv < 5) { say('crafting', st().clv, 'needs 5: waiting'); yield* sleep(); yield* waitMs(30000); continue; } }
        if (s.bones < 6) { yield* cookAll(); yield* eatAll(); }
        if (st().bones < 6) { yield* fish(); yield* goIn(); yield* cookAll(); yield* eatAll(); continue; }
        if (!(yield* craft('bow'))) throw new Error('maple bow failed: ' + msg());
        continue;
      }
      if (s.arrows < bearNeeds()) {
        yield* goIn(); yield* crafts(false);
        if (st().arrows < bearNeeds()) { yield* cookAll(); yield* eatAll(); yield* crafts(false); }
        if (st().arrows < bearNeeds()) { yield* fish(); yield* goIn(); yield* cookAll(); yield* eatAll(); yield* crafts(false); }
        continue;
      }
      bot.task = 'bear';
      const end = yield* fight(), won = end === 'won';
      if (end === 'arrows') continue;                    /* out of the cave to make more; the arrows in the bear stay */
      const e = st();
      say(won ? 'DONE' : 'fight lost', 'game time', fmt(e.t - startT));
      bot.result = { won, minutes: e.t - startT, banner: R.banner() };
      return;
    }
    /* wood */
    const hold = routeHold(s);
    if (hold !== null && hold <= 0) { bot.task = 'route'; yield* routeTrip(); continue; }
    const p = plan(s);
    const more = soon(s, p, 10);
    /* p.xp >= XP20: a short trip that ends the wood is worth more than any tree still growing (slot 1, Dec 25: 9 min lost) */
    if (hold === null && p.logs > 0 && (p.logs >= p.cap0 || more === 0 || p.logs >= 9 || p.xp >= XP20)) {
      bot.task = 'trip';
      say(`trip: ${p.logs} logs at ${p.visit.map((i) => TREES[i].x).join(',')}`);
      yield* trip(p);
      yield* homeWork();
      continue;
    }
    if ((s.sled && s.under) || homeAt !== route) { homeAt = route; yield* goIn(); yield* homeWork(); }
    /* waiting for trees: bones, then sleep */
    s = st();
    const wait = hold === null ? nextReady(s) : Math.floor(hold / 60);
    if (s.bones + edibleCount() < bonesNeeded(s) && s.rooms >= 1 && wait > 8 && s.t >= noFishUntil) {
      bot.task = 'fish';
      yield* fish(); yield* goIn(); yield* cookAll(); yield* eatAll(); yield* homeWork();
      continue;
    }
    if (edibleCount() && s.bones < bonesNeeded(s)) { yield* goIn(); yield* cookAll(); yield* eatAll(); yield* crafts(false); continue; }
    if (hold !== null && hold > 90) yield* makeRoom(route < R_PINE2 ? 80 : 40);
    bot.task = 'sleep';
    if (!g('asleep')) { say(`waiting ${wait} min for trees; woodcutting ${s.wlv}, crafting ${s.clv}, bones ${s.bones}, arrows ${s.arrows}`); yield* sleep(); }
    yield* waitMs(hold === null ? 4000 : Math.min(4000, Math.max(50, hold * 1000)));
  }
}
function edibleCount() { let n = 0; for (let i = 0; i < g('pack'); i++) if (ex.dev_item(i, 0)) n++; return n; }
function nextReady(s) {
  let m = 1e9;
  for (let i = 0; i < 38; i++) { const tr = tree(i); if (lv(s.wc) >= KIND[TREES[i].k].req) m = Math.min(m, tr.left > 0 ? 0 : tr.back - s.t); }
  return m;
}

/* ---------------------------------------------------------------- 11. control */
/* every 2 s: the slot's heartbeat, and this tab's status for all() in any tab */
let beatAt = 0;
function beat() {
  const t = Date.now(); if (t - beatAt < 2000) return; beatAt = t;
  try {
    localStorage.setItem(HB(SLOT), JSON.stringify({ tab: tabId, at: t }));
    const s = bot.status(); delete s.last;
    localStorage.setItem('bearbot.st.' + SLOT, JSON.stringify({ at: t, slot: SLOT, ...s, result: bot.result || null, last: log[log.length - 1] || '' }));
  } catch (e) {}
}
/* the bear's hits: when, how far off it stood and what the bot was doing (bot.fight) */
function watchFight() {
  const f = bot.fight; if (!f) return;
  const hp = g('hearts'); if (hp < f.hp) { f.hits.push({ s: +((R.now() - f.t0) / 1000).toFixed(2), x: g('x'), d: g('x') - R.bearX(), doing: f.doing, arrows_in: bearHits() }); }
  f.hp = hp;
}
/* harsh drains food and the stove 2.5 times as fast as easy; neither gets near these on this route, so say it once if one does */
let warned = 0;
function warnLow() {
  const low = g('food') < 30 ? 1 : g('stove') < 60 ? 2 : 0;
  if (low && !(warned & low)) { warned |= low; say('WARNING', low === 1 ? 'food ' + g('food') : 'stove ' + g('stove') + ' min'); }
}
bot.tick = function () {
  beat(); clock(); watchFight();
  if (!this.running || !this.gen) { this.btn = 0; return; }
  warnLow();
  if (R.away()) { this.btn = this.btn ? 0 : BTN.A; return; }        /* the welcome-back screen */
  const r = this.gen.next();
  if (r.done) { this.running = false; this.btn = 0; say('bot finished'); }
};
bot.fail = function (e) { this.err = e; this.running = false; this.btn = 0; say('ERROR', e && e.message); };
bot.start = function (fresh = true, mode = 'easy') {
  if (mode !== 'easy' && mode !== 'harsh') throw new Error("bear bot: mode is 'easy' or 'harsh'");
  this.err = null; this.result = null; this.fight = null; this.gen = main(fresh, mode); this.running = true; say('started');
};
bot.resume = function () { this.start(false); };
bot.stop = function () { this.running = false; this.btn = 0; say('stopped'); };
bot.status = function () {
  const s = st();
  return { task: this.task, running: this.running, err: this.err && String(this.err), time: fmt(s.t - s.born), mode: winterMode(), harsh_all: !!harshAll(), x: s.x, under: s.under,
    woodcutting: s.wlv, wc_xp: s.wc, crafting: s.clv, box: [s.sp, s.p, s.b, s.m], sled: s.sled + '/' + s.sledCap, bones: s.bones, arrows: s.arrows,
    bow: s.bow, hearts: s.hp, energy: s.energy, food: s.food, rooms: s.rooms, stove: s.stove, msg: msg(), last: log.slice(-6) };
};
bot.debug = { st, R, S0, g, tree, plan, TREES, msg, ex, lv, walkTo, chopTree, tap, frames, goIn, goOut, homeWork, fish, cookAll, eatAll, craft, crafts, dig, burn, fight, sleep, BTN };
bot.run = function (gen) { this.err = null; this.gen = gen; this.running = true; };
bot.slot = SLOT;
/* spawn(n, true, 'harsh'): open n more tabs, each with its own slot, load this bot into them and start a new winter in each.
 * Chrome blocks the tabs unless pop-ups are allowed for the site (address bar icon, once). The tabs may stay in
 * the background: a worker drives their frames. Returns the slots it started. */
bot.spawn = async function (n = 1, fresh = true, mode = 'easy') {
  const src = window.__botSrc;
  if (!src) throw new Error('bear bot: no source kept; load the bot with a <script> element');
  const used = new Set([SLOT]), out = [];
  for (let k = 0; k < n; k++) {
    let s = 1; while (used.has(s) || !slotFree(s)) s++;
    used.add(s);
    const w = window.open(location.href.split('#')[0], 'bearbot' + s);
    if (!w) throw new Error('bear bot: pop-up blocked; allow pop-ups for this site and call spawn again');
    for (let i = 0; i < 200 && !(w.document && w.document.readyState === 'complete' && w.location.pathname === location.pathname); i++) await new Promise((r) => setTimeout(r, 100));
    try { w.sessionStorage.setItem('bearbot.tab', Math.random().toString(36).slice(2)); } catch (e) {}   /* not the opener's copied id */
    const el = w.document.createElement('script'); el.textContent = src; w.document.documentElement.appendChild(el); el.remove();
    for (let i = 0; i < 600 && !(w.__bot && w.__bot.slot === s); i++) await new Promise((r) => setTimeout(r, 100));
    if (!w.__bot) { console.warn('BEARBOT spawn: slot ' + s + ' did not load'); continue; }
    w.__bot.start(fresh, mode); out.push(s);
    console.log('BEARBOT spawn: slot ' + s + ' started');
  }
  return out;
};
/* all(): every slot's last status (any tab can call it); stale = its tab stopped sending */
bot.all = function () {
  const rows = [];
  for (let i = 0; i < localStorage.length; i++) {
    const k = localStorage.key(i); if (!/^bearbot\.st\.\d+$/.test(k)) continue;
    try { const r = JSON.parse(localStorage.getItem(k)); r.stale = Date.now() - r.at > 30000; rows.push(r); } catch (e) {}
  }
  return rows.sort((a, b) => a.slot - b.slot).map(({ slot, stale, task, running, err, mode, time, woodcutting, crafting, arrows, hearts, result, last }) =>
    ({ slot, stale, task, running, err, mode, time, woodcutting, crafting, arrows, hearts, result, last }));
};
window.__bot = bot;
console.log('BEARBOT ready (slot ' + SLOT + '): __bot.start() begins a NEW WINTER in this slot; __bot.spawn(n) opens n more; __bot.all() lists them');
})();
