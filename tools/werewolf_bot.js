/* Kalamees werewolf speedrun bot, for the staging page only (https://silvadamarga.github.io/kalamees/staging/main/).
 *
 * Grown out of tools/bear_bot.js, and it plays by the same rule: button presses only, never a cheat (no dev_set, no
 * dev_action, no time skip). It reads the game's state through the staging build's read-only dev hooks and its memory,
 * to see what a player would see on screen. It looks up the salmon's hours only once the radio room is dug, as the
 * radio tells them.
 *
 * What the werewolf takes (game.c, Dec 25):
 *   Woodcutting 20 and Crafting 5 for the maple bow; both bows need a cord: bark of the willow in the bog
 *   Fishing 15 and an hour with a salmon in the river (one in 4)
 *   the winter's first wolf: 1 silver, which tips 10 arrows
 *   the cave bear: 3 raw fish to wake it, then 4 silver arrows or 10 plain ones
 *   the werewolf: the raw salmon before the burrow, then 5 silver arrows
 * The wood goes as in the bear bot (ROUTE); the waits for the trees go into fishing. Then it fishes on to level 15 and
 * waits for the salmon. The bear is shot with plain arrows while it waits, if there is time, to keep the silver.
 * tools/werewolf_sim.mjs plays all of it headless.
 *
 * Start: window.__bot.start() runs a NEW WINTER on easy, window.__bot.start(true, 'harsh') a harsh one.
 * window.__bot.stop() stops it, window.__bot.status() tells where it is, window.__bot.resume() goes on after a reload.
 */
(async () => {
'use strict';
if (!/\/kalamees\/staging\//.test(location.pathname)) throw new Error('werewolf bot: staging page only');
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
  throw new Error('werewolf bot: this tab was hooked for slot ' + window.__botSlot + ', not ' + SLOT + ': reload the tab first');

/* ---------------------------------------------------------------- 1. hook into the page
 * The page keeps its wasm exports in a closure, so the bot loads the page again with four small
 * changes: the exports on window, a per-frame call into the bot, the bot's buttons added to the
 * keyboard's, and the page's self-update reload turned off (it would end a long run). */
async function inject() {
  const html = await fetch(location.href, { cache: 'no-cache' }).then((r) => r.text());
  let p = html;
  const rep = (a, b) => { if (p.split(a).length !== 2) throw new Error('werewolf bot: page changed, no ' + a); p = p.replace(a, () => b); };
  rep('const STAGING = /\\/staging\\//.test(location.pathname)', 'const STAGING = true');
  const ns = /NS = STAGING \? 'staging\.[^']*' : ''/.exec(p);        /* main's page has 'staging.', a pull request's 'staging.pr-N.' */
  if (!ns) throw new Error('werewolf bot: page changed, no NS');
  if (SLOT) rep(ns[0], "NS = " + JSON.stringify('staging.bot' + SLOT + '.'));
  window.__botSlot = SLOT;
  rep('js_buttons: () => held | padHeld | tapped,', 'js_buttons: () => held | padHeld | tapped | (window.__bot ? window.__bot.btn : 0),');
  /* A hidden tab gets no requestAnimationFrame, but game time is the wall clock: the bot froze while the
   * winter went on (Dec 24 run, about 35 min lost). While hidden, a worker's interval drives the frames
   * instead. Worker timers escape Chrome's hidden-tab throttling (main-thread timers drop to one a minute).
   * game_frame caps dt at 100 ms and catches up by the clock, so the frame rate does not change game time. */
  rep('const loop = () => { ex.web_frame(); tapped = 0; requestAnimationFrame(loop); };',
      'const frame1 = () => { if (window.__bot) { try { window.__bot.tick(); } catch (e) { console.error("WEREBOT", e); window.__bot.fail(e); } } ex.web_frame(); tapped = 0; };'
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
  if (!window.__kx || !window.__kx.dev_get) throw new Error('werewolf bot: no dev hooks (not a staging build?)');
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
/* R, the game's frame state, is a static struct; R.msg is at offset 328 of it. Layout of game.c as of save version 48
 * (PR #100, Dec 25); this prints it:
 *   clang --target=wasm32 -ffreestanding -DKALAMEES_DEV -Xclang -fdump-record-layouts -fsyntax-only src/game.c
 * checkLayout() and the check of the save's version and size below catch a change. */
const R0 = ex.dev_msg() - 328;
const r8 = (o) => u8()[R0 + o], r32 = (o) => dv().getUint32(R0 + o, true), rx = (o) => dv().getInt32(R0 + o, true) >> 8;
const R = {
  now: () => r32(0), pxf: () => dv().getInt32(R0 + 20, true), autoDir: () => dv().getInt8(R0 + 25),
  boost: () => r32(28),                          /* R.boost_ms: last A tap that sped up chopping or jigging */
  run: () => r8(41),                             /* R.run: three quick taps set you running on by yourself */
  act: () => r8(48), chop: () => dv().getInt32(R0 + 76, true),
  chopTo: () => r8(80),                          /* R.chop_to: a tree fell, walking on to the next of its kind */
  nestPop: () => r8(277),                        /* the popup of a bird's nest or a bottle is open */
  jigX: () => dv().getInt16(R0 + 464, true), banner: () => cstr(R0 + 466),
  showPack: () => r8(544), craftOpen: () => r8(545), craftSel: () => r8(546), packSel: () => r8(547), packCard: () => r8(549), shopOpen: () => r8(550),
  arrState: () => r8(552),
  wolfX: () => rx(616), bearX: () => rx(648), bearUntil: () => r32(660), wereX: () => rx(664), wereUntil: () => r32(676),
  wolfMad: () => r8(681), bearMad: () => r8(708), wereMad: () => r8(712), wereWake: () => r32(716), bearWake: () => r32(744),
  away: () => r8(760), menuOpen: () => r8(816), menuSel: () => r8(817), charOpen: () => r8(819), info: () => r8(821), intro: () => r8(822),
};
const msg = () => cstr(ex.dev_msg());
function checkLayout() {
  const a = R.now(), b = Math.floor(performance.now()) >>> 0;
  if (Math.abs(a - b) > 5000) throw new Error('werewolf bot: R layout? now ' + a + ' vs ' + b);
  if (Math.abs((R.pxf() >> 8) - g('x')) > 1) throw new Error('werewolf bot: R layout? pxf ' + (R.pxf() >> 8) + ' vs ' + g('x'));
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
  [96, BIRCH], [588, PINE], [746, PINE], [442, BIRCH],
  [1152, SPRUCE], [1210, PINE], [1268, SPRUCE], [1326, SPRUCE], [1390, PINE], [1450, SPRUCE], [1512, SPRUCE], [1574, PINE], [1636, SPRUCE], [1700, SPRUCE],
  [510, SPRUCE], [562, BIRCH], [615, SPRUCE], [665, BIRCH], [720, SPRUCE], [772, BIRCH],
  [4526, MAPLE], [4568, MAPLE]].map(([x, k]) => ({ x, k }));
const MAPLE0 = TREES.findIndex((t) => t.k === MAPLE);
/* where to stand for A: tree_at() takes the nearest standing tree within 32 px (PR #103), so keep any other tree over 14 px off.
 * walkTo(stand, 1) can stop 1 px off, so keep 2 px of margin both ways: at 761 for the birch at 772 the
 * bot once stood at 760, 14 px from the pine at 746, and got ONLY A STUMP on every trip (Dec 24 run). */
const STAND_MARGIN = 2;
for (const t of TREES) {
  for (const off of [-12, -11, -9, -7, -5, -3, 0, 3, 5, 7, 9, 11, 12]) {
    if (Math.abs(off) > 14 - STAND_MARGIN) continue;
    if (TREES.every((u) => u === t || Math.abs(u.x - (t.x + off)) > 14 + STAND_MARGIN)) { t.stand = t.x + off; break; }
  }
  if (t.stand === undefined) throw new Error('werewolf bot: no place to stand at ' + t.x);
}
const HATCH = 2856, STOVE = 2790, BENCH_SPOT = 2720, BED = 2885, CORE_X = 2744, RADIO_FACE = 2909;
const ROOM_W = [72, 72, 72, 72, 56];
const FAR_X = 3756, FAR_END = 4380;                /* the far ice: more bream there */
const RIVER_HOLES = [1040, 992, 944, 896];
const WILLOW = 40, COMPOST = 246;
const CAVE_X = 5224, CAVE_W0 = 4628, CAVE_W1 = 5316, BAIT_AT = 4728, LAIR = 4660;
const WOLF_HOME = 4716;
const WALK = 88;                                   /* px a second, a little under the game's ~90 */
const lv = (xp) => Math.min(33, Math.floor(Math.sqrt(Math.floor(xp / 12))) + 1);
const XP20 = 12 * 19 * 19, FISH15 = 12 * 14 * 14;
const bunkerLeft = (rooms) => CORE_X - ROOM_W.slice(0, rooms).reduce((a, b) => a + b, 0);
/* the workbench list (CRAFT_ORDER) and the recipes, [tier] */
const CRAFT_ORDER = ['bucket', 'spoon', 'rod', 'sled', 'cord', 'net', 'bow', 'arrows', 'tips', 'kirp', 'skis', 'tent', 'pack', 'cellar', 'shed', 'still'];
const RECIPE = {
  bucket: [{ lv: 1, sp: 1 }, { lv: 3, p: 4, bones: 4 }],
  rod: [{ lv: 1, sp: 4, bones: 2 }, { lv: 3, p: 4, bones: 6 }, { lv: 6, b: 4, bones: 12 }],
  sled: [{ lv: 1, sp: 6 }, { lv: 3, p: 6 }],
  cord: [{ lv: 1 }],
  bow: [{ lv: 1, sp: 4 }, { lv: 5, m: 3, bones: 6 }],
  arrows: [{ lv: 1, sp: 1, bones: 2 }],
  tips: [{ lv: 1 }],
  tent: [{ lv: 1, b: 4 }],
  pack: [{ lv: 3, b: 3, bones: 4 }, { lv: 6, b: 6, bones: 8 }],
  shed: [{ lv: 2, sp: 8 }, { lv: 5, p: 8 }],
};
const ROOMS = [{ name: 'workshop', sp: 6 }, { name: 'woodshed', sp: 10 }, { name: 'cellar', sp: 8, p: 2 }, { name: 'smokehouse', p: 4, b: 6 }, { name: 'puskar room', p: 4, b: 8 }];
const RAW = new Set([1, 3, 8, 11, 14, 17, 20, 23, 26, 29, 32]), RIVER_RAW = new Set([8, 26]), IT_SALMON = 29, IT_BURNT = 5;

/* The save's tree arrays: found by their kinds (Tree is {int8 left, uint8 kind, uint8 nest, nest_l, int32 back}). */
function findTrees(first, n) {
  const m = u8(), kinds = TREES.slice(first, first + n).map((t) => t.k), hits = [];
  for (let a = S_PX; a < S_PX + 4096; a += 4) {      /* in S, just after S.px */
    let ok = true;
    for (let j = 0; j < n && ok; j++) {
      const o = a + j * 8;
      ok = m[o + 1] === kinds[j] && m[o + 3] <= 1 && (m[o] <= 3 || m[o] >= 0xfd);
    }
    if (ok) hits.push(a);
  }
  if (hits.length !== 1) throw new Error('werewolf bot: tree array ' + first + ' found ' + hits.length + ' times');
  return hits[0];
}
/* &S.px from the dev knob table: Knob is {name, group, help, p, ...}, found by its name pointer */
const S_PX = (() => {
  const name = ex.dev_name(1, KNOB.x), d = dv(), found = [];
  for (let a = 0; a + 16 < d.byteLength; a += 4) if (d.getUint32(a, true) === name && d.getUint32(a + 4, true) === ex.dev_group(1, KNOB.x)) found.push(d.getUint32(a + 12, true));
  if (found.length !== 1 || d.getInt16(found[0], true) !== g('x')) throw new Error('werewolf bot: no S.px');
  return found[0];
})();
/* S, the save, starts 52 before S.px */
const S0 = S_PX - 52, MODES = ['normal', 'easy', 'harsh'];
const s8 = (o) => u8()[S0 + o], s16 = (o) => dv().getUint16(S0 + o, true), s32 = (o) => dv().getInt32(S0 + o, true);
if (s32(20) !== g('born') || s8(55) !== g('hearts') || s16(4) !== 48 || s16(6) !== 3472) throw new Error('werewolf bot: S layout? save version ' + s16(4) + ', size ' + s16(6));
const winterMode = () => MODES[s8(976)], harshAll = () => s8(1652);
const TREE_AT = [findTrees(0, 17), findTrees(17, 20)];
const treeAddr = (i) => i < 17 ? TREE_AT[0] + i * 8 : TREE_AT[1] + (i - 17) * 8;
function tree(i) {
  if (i >= MAPLE0) return { left: mapleLeft[i - MAPLE0], back: 0 };
  const a = treeAddr(i);
  return { left: dv().getInt8(a), back: dv().getInt32(a + 4, true) };
}
const mapleLeft = [3, 3];
/* arrows lying about: {x, ug: in the cave, n, sil} */
function lying() {
  const out = [];
  for (let i = 0, n = s8(3196); i < n; i++) { const at = s16(3100 + i * 4); out.push({ x: at & 0x3fff, ug: !!(at & 0x4000), n: s8(3102 + i * 4), sil: s8(3103 + i * 4) }); }
  return out;
}
const items = () => Array.from({ length: g('pack') }, (_, i) => ex.dev_item(i, 0));

/* everything the bot looks at, once a frame */
function st() {
  const s = {
    x: g('x'), under: g('under'), t: g('game_min'), born: g('born'), hp: g('hearts'), energy: g('energy'), food: g('food'),
    asleep: g('asleep'), wc: g('wc_xp'), craft: g('craft_xp'), fish: g('fish_xp'), sp: g('box_spruce'), p: g('box_pine'), b: g('box_birch'), m: g('box_maple'),
    bones: g('bones'), rooms: g('rooms'), sled: g('sled'), sledTier: g('tier_sled'), rod: g('tier_rod'), bow: g('bow'), arrows: g('arrows'), sil: g('silver_arrows'),
    silver: g('silver'), fibres: g('fibres'), cord: g('cord'), worms: g('worms'), tent: g('tent'),
    npack: g('pack'), stove: g('stove'), dead: ex.dev_info(0), zone: ex.dev_info(1), sledCap: ex.dev_info(10),
    bucket: s8(1586), shedTier: s8(1673), packTier: s8(1674), radio: s8(1092), ndry: g('drying'),
    fur: s8(1002), suit: s8(1025), bait: s8(1027), bearHits: s8(1024), bearDead: s32(1028), wolfDead: s32(1016), were: g('werewolf'), wereHits: g('were_hits'),
    act: R.act(), chop: R.chop(), jig: R.jigX(), now: R.now(),
  };
  s.box = s.sp + s.p + s.b + s.m;
  s.boxCap = s.rooms > 1 ? 60 + 30 * s.shedTier : 30;
  s.wlv = lv(s.wc); s.clv = lv(s.craft); s.flv = lv(s.fish);
  for (let k = 0, s0 = 3026; k < 6; k++) s.jars = (s.jars || 0) + (s8(s0 + k) > 0);      /* a legendary fish in its jar takes a place */
  s.packCap = 12 + 3 * s.packTier - (g('tmap') > 0) - s.jars;
  s.salmon = items().includes(IT_SALMON);
  s.raw = items().filter((k) => RAW.has(k) && k !== IT_SALMON).length;
  s.bearDown = s.bearDead !== 0 && (s.were === 1 || s.t - s.bearDead < 240);
  return s;
}
/* The salmon is in the river in one hour of the clock in four (salmon_hour in game.c). The radio tells its next hours;
 * without the radio room the bot does not look. {wait, left}: game min till it comes (0: it is there) and till it goes. */
const wxHash = (h) => { h ^= h >>> 16; h = Math.imul(h, 0x7feb352d); h ^= h >>> 15; h = Math.imul(h, 0x846ca68b); h ^= h >>> 16; return h >>> 0; };
function salmonNext(s) {
  if (s.radio !== 1) return null;
  const clock = s.t + s32(1100), p0 = Math.floor(clock / 60), chance = Math.floor(100 * (g('lures') & 32 ? 133 : 100) / 4);
  for (let a = 0; a < 24; a++) {
    const p = p0 + a + 1;
    if (s32(3060) !== p && wxHash((s32(1096) ^ Math.imul(p, 0x6C8E9CF5)) | 0) % 10000 < chance) return { wait: Math.max(0, (p0 + a) * 60 - clock), left: (p0 + a + 1) * 60 - clock };
  }
  return { wait: 1e6, left: 0 };
}

/* ---------------------------------------------------------------- 4. the bot's own memory */
const MINE = 'werebot.mine.' + SLOT;
let { route = 99, routeWillow = 1 } = JSON.parse(localStorage.getItem(MINE) || '{}');
const keep = () => localStorage.setItem(MINE, JSON.stringify({ route, routeWillow }));
const log = [];
function say(...a) {
  const s = st(), line = `[${fmt(s.t - s.born)}] ` + a.join(' ');
  log.push(line); if (log.length > 400) log.shift();
  console.log('WEREBOT' + SLOT + ' ' + line);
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
  yield* goIn(); yield* walkTo(BENCH_SPOT, 3);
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
  yield* idle(15000);
  const ok = st().craft > s0.craft;
  say(ok ? 'made' : 'failed', item, ok ? `(crafting ${st().clv})` : msg());
  return ok;
}
const tierNow = (s, it) => ({ sled: s.sledTier, rod: s.rod, bow: s.bow, bucket: s.bucket, shed: s.shedTier, pack: s.packTier, tent: s.tent })[it] || 0;
/* arrows to have before the bear: 10 hits with plain ones, and some to miss with */
const ARROWS_WANT = 20;
/* the next thing for the bench that the bot wants and can pay now */
function nextCraft(s) {
  const lateBow = s.bow < 2 && s.wc >= XP20 - 1000 ? 6 : 0;       /* bones to keep for the maple bow */
  for (const it of ['sled', 'cord', 'bow', 'rod', 'bucket', 'arrows', 'shed', 'pack']) {
    const list = RECIPE[it], t = tierNow(s, it), r = list[t];
    if (!r) continue;
    if (it === 'cord' && (s.bow > 1 || s.cord || s.fibres < 3)) continue;
    if (it === 'bow' && (t === 1 || !s.cord)) continue;           /* the maple bow is made on purpose */
    if (it === 'shed' && s.rooms < 2) continue;
    if (it === 'arrows' && (s.bow < 1 || s.arrows >= (s.fur || s.bow > 1 ? ARROWS_WANT : 5))) continue;
    if (r.bones && s.bones - r.bones < lateBow) continue;
    if (canPay(s, r)) return it;
  }
  return null;
}
/* bones the bench could use soon */
function bonesWanted(s) {
  let n = 0;
  if (s.rod < 3) n += [2, 6, s.b >= 4 && s.clv >= 6 ? 12 : 0][s.rod];
  if (s.bow === 1 && s.wc >= XP20 - 1500) n += 6;
  if (s.bow) n += 2 * Math.ceil(Math.max(0, (s.fur ? ARROWS_WANT : 5) - s.arrows) / 5);
  if (s.packTier < 1 && s.b >= 3) n += 4;
  return n;
}
function* crafts() {
  if (st().rooms < 1) yield* dig(false, 1);
  if (st().rooms < 1) return;
  for (let guard = 0; guard < 14; guard++) {
    const it = nextCraft(st());
    if (!it || !(yield* craft(it))) return;
  }
}
/* rooms at the left end, in the game's order; sink: also those only good for making room in the box */
function* dig(sink, upTo = 9) {
  for (let guard = 0; guard < 6; guard++) {
    const s = st(), r = ROOMS[s.rooms];
    if (!r || s.rooms >= upTo || !canPay(s, r)) break;
    if (s.rooms >= 3 && !sink) break;
    if (s.rooms === 2 && !sink && s.sp < 20) break;
    yield* walkTo(bunkerLeft(s.rooms) + 9, 3);
    yield* tap(BTN.A); yield* frames(3); yield* tap(BTN.A); yield* frames(3);
    yield* idle(9000); yield* until(() => g('rooms') > s.rooms, 3000);
    if (g('rooms') <= s.rooms) { say('dig failed:', msg()); break; }
    say('dug the', r.name);
  }
  const s = st();
  if (upTo > 3 && !s.radio && s.rooms >= 2 && s.sp >= 6 && s.p >= 4 && (sink || s.sledTier > 1)) {   /* the radio room: it tells the salmon's hours */
    yield* walkTo(RADIO_FACE, 2);
    yield* tap(BTN.A); yield* frames(3); yield* tap(BTN.A); yield* frames(3); yield* idle(9000);
    yield* until(() => st().radio === 1, 2000);
    if (st().radio === 1) say('dug the radio room'); else say('radio dig failed:', msg());
  }
}
/* burn logs in the stove until n more fit in the box (DOWN there puts in the plainest wood) */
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
  yield* goIn();
  for (let round = 0; round < 6; round++) {
    yield* dig(false); yield* crafts();
    let s = st();
    if (!s.sled && s.box <= s.boxCap - Math.min(10, s.sledCap)) break;
    yield* dig(true); yield* crafts();                  /* logs still on the sled, or nearly full: make room */
    s = st();
    const need = s.sled - (s.boxCap - s.box);
    if (need > 0) yield* burn(need);
    s = st();
    if (!s.sled) break;
    if (s.box >= s.boxCap) { say('box full, stove full: logs stay on the sled'); break; }
    yield* goOut(); yield* goIn();                      /* climbing down unloads the sled */
  }
}
/* the pack: eat up to n fish that can be eaten, never the raw salmon */
const edible = (k) => k > 0 && k !== IT_SALMON && (!RAW.has(k) || RIVER_RAW.has(k));
function* eat(n, ok = edible) {
  if (n <= 0 || !items().some(ok)) return;
  yield* tap(BTN.TIME);
  if (!R.showPack()) return;
  if (!R.packCard()) yield* tap(BTN.L);
  let done = 0;
  for (let guard = 0; guard < 40 && done < n; guard++) {
    const i = items().findIndex(ok);
    if (i < 0) break;
    for (let k = 0; k < 20 && R.packSel() !== i; k++) yield* tap(R.packSel() > i ? BTN.L : BTN.R);
    const c = g('pack');
    yield* tap(BTN.A); yield* frames(1); yield* idle();
    if (g('pack') >= c) { say('could not eat:', msg()); break; }
    done++;
  }
  for (let k = 0; k < 3 && R.showPack(); k++) yield* tap(BTN.B);
}
const hungDone = () => { for (let i = 0; i < g('drying'); i++) if (!RAW.has(s8(3264 + 8 * i))) return true; return false; };
/* raw fish to keep for the bear */
const baitWant = (s) => s.flv >= 15 && s.bow > 1 && !s.bearDown ? Math.max(0, 3 - s.bait) : 0;
/* The catch, once home: cook as many as there are bones wanted, hang the rest on the lines over the stove (0.4 s a fish,
 * cooking takes 4 s), cook what does not fit there; then eat for the bones, or put them in the cellar. */
function* tendFish() {
  if (!g('pack') && !hungDone()) return;
  yield* goIn();
  const keepRaw = () => baitWant(st());
  let s = st();
  if (s.raw > keepRaw() && !s.salmon && s.stove > 0) {
    const cooked = () => items().filter((k) => k && !RAW.has(k)).length;
    const cook = function* (left) {                       /* A cooks them one after another; another button ends it after this one */
      if (st().raw <= left) return;
      yield* walkTo(STOVE, 3); yield* tap(BTN.A); yield* frames(2);
      for (let guard = 0; guard < 60 * 120 && R.act() === 4; guard++) { bot.btn = st().raw === left + 1 && left > 0 ? (guard % 4 === 0 ? BTN.B : 0) : 0; yield; }
      bot.btn = 0; yield; yield;
      for (let k = 0; k < 2 && R.info(); k++) yield* tap(BTN.B);
    };
    const want = Math.max(0, bonesWanted(s) - s.bones - cooked());
    if (want > 0) yield* cook(Math.max(keepRaw(), s.raw - want));
    for (let guard = 0; guard < 14 && st().raw > keepRaw() && g('drying') < 12 && !hungDone(); guard++) {
      const n = g('drying');
      yield* walkTo(STOVE, 3); yield* tap(BTN.U); yield* frames(1); yield* idle();
      if (g('drying') <= n) { say('could not hang:', msg()); break; }
    }
    yield* cook(keepRaw());
  }
  s = st();
  const food = () => items().filter((k) => edible(k)).length;
  yield* eat(Math.max(bonesWanted(s) - s.bones, s.food < 50 ? 4 : 0));
  if (hungDone() && g('pack') < 5) { yield* walkTo(STOVE, 3); yield* tap(BTN.U); yield* frames(3); say('took the dried fish down'); }
  if (food() >= 6 && st().rooms >= 3) { yield* walkTo(bunkerLeft(3) + 36, 5); yield* tap(BTN.A); yield* frames(3); }
  yield* eat(food());
}
function* sleep() {
  yield* goIn();
  if (g('asleep')) return;
  yield* walkTo(BED, 3);
  yield* tap(BTN.A); yield* frames(2);
}
/* 2 min of sleep bring the energy back to 80 */
function* rest(min = 45) {
  if (g('energy') >= min) return;
  yield* sleep();
  yield* until(() => g('energy') >= 80 || woodHold(st()) <= 0, 200000);
}

/* ---------------------------------------------------------------- 7. fishing
 * The kirp in the far ice (10 % bream there, 3 % by the shore), tapping A. A hole is fished out after 10 fish and then
 * rests for an hour in one of only 10 places. So leave it at 9: the next hole drilled lets the oldest one freeze over.
 * Baited lines (und) in holes beside it bring a big fish each half hour, for a few seconds of work. */
const NEIGH0 = 4016, NEIGH1 = 4128;                     /* the neighbour and his hole */
const HOLE_GAP = 51;                                   /* the game wants 48; the bot stops a px or two off */
const holes = () => Array.from({ length: g('holes') }, (_, i) => ({ x: ex.dev_hole(i, 0), fish: ex.dev_hole(i, 1), flag: ex.dev_hole(i, 2), left: ex.dev_hole(i, 3), n: ex.dev_hole(i, 4), rest: ex.dev_hole(i, 5) }));
const maxLines = (s) => 2 + (s.flv >= 5) + (s.flv >= 20) + (s.flv >= 30);
function lakeSpot(skip, fresh) {                       /* a hole to jig in, or where to drill one */
  const hs = holes(), x0 = g('x');
  const open = hs.filter((h) => h.x >= FAR_X && !h.fish && !h.rest && h.n < 9 && !skip.includes(h.x)).sort((a, b) => b.n - a.n);
  if (open.length && !fresh) return open[0].x;
  let best = null;
  for (let x = FAR_X + 6; x <= FAR_END; x += 3) if ((x < NEIGH0 || x > NEIGH1) && !skip.includes(x) && hs.every((h) => Math.abs(h.x - x) >= HOLE_GAP) && (best === null || Math.abs(x - x0) < Math.abs(best - x0))) best = x;
  return best;
}
function riverSpot(skip) {
  const hs = holes(), open = hs.find((h) => h.x >= 858 && h.x <= 1062 && !h.fish && !h.rest && h.n < 9 && !skip.includes(h.x));
  if (open) return open.x;
  const x = RIVER_HOLES.find((r) => !skip.includes(r) && hs.every((h) => Math.abs(h.x - r) >= HOLE_GAP - 2));
  return x === undefined ? null : x;
}
const holeAt = (x) => holes().find((h) => Math.abs(h.x - x) < 13);
function* drillAt(x) {
  yield* walkTo(x, 2);
  if (!holeAt(x)) { yield* tap(BTN.A); yield* frames(2); yield* idle(); }
  const h = holeAt(x);
  if (!h) say('could not drill at', x, msg());
  return h || null;
}
function* closePop() { for (let k = 0; k < 4 && R.nestPop(); k++) { yield* tap(BTN.B); yield* frames(2); } }
/* A baited line: land what bit, bait it again; set new ones while there are lines and small raw fish for them. */
const BAITS = new Set([1, 11, 17]);
const lineBit = () => holes().find((h) => h.flag && h.fish && h.x >= 2900);
function* lines() {
  for (let h; g('pack') < st().packCap && (h = lineBit());) {
    yield* walkTo(h.x, 3); yield* tap(BTN.U); yield* frames(2); yield* idle();
    say('landed a line:', msg());
    if (holeAt(h.x) && holeAt(h.x).flag) return;
  }
  for (let guard = 0; guard < 5; guard++) {
    const s = st();
    if (s.fish >= FISH15 - 150 || holes().filter((h) => h.fish).length >= maxLines(s) || s.npack >= s.packCap || !items().some((k) => BAITS.has(k))) return;
    const idleHole = holes().find((h) => h.x >= FAR_X && !h.fish && !h.rest && h.n > 0 && h.n < 9), x = lakeSpot([], !!idleHole);
    if (x === null || !(yield* drillAt(x))) return;
    const n = holes().filter((h) => h.fish).length;
    yield* tap(BTN.U); yield* frames(2); yield* idle();
    if (holes().filter((h) => h.fish).length <= n) { say('no line:', msg()); return; }
    say('baited line at', x);
  }
}
/* Jig till done(s) or the pack is full. */
function* fishing(river, done) {
  yield* goOut();
  const skip = [], n0 = st().fish, t0 = R.now();
  spamLast = 0;
  outer: while (R.now() - t0 < 90 * 60000) {
    yield* closePop();
    let s = st();
    if (done(s) || s.energy < 24) break;
    if (s.npack >= s.packCap) {
      if (!river) break;
      yield* eat(s.raw - 3, (k) => RIVER_RAW.has(k) || (k && !RAW.has(k)));   /* river fish can be eaten raw */
      if (st().npack >= s.packCap) break;
    }
    if (!river) { yield* lines(); if (st().npack >= st().packCap) break; }
    const x = river ? riverSpot(skip) : lakeSpot(skip);
    if (x === null) { say('no place for a hole'); break; }
    const h = yield* drillAt(x);
    if (!h) { skip.push(x); continue; }
    let fails = 0, quiet = 0, landed = false, look = R.now();
    for (;;) {
      if (R.nestPop()) { yield* closePop(); continue; }
      s = st();
      if (s.jig) {
        quiet = fails = 0;
        const fresh = landed; landed = false;
        if (fresh || R.now() - look > 1000) {
          look = R.now();
          const now = holeAt(h.x);
          if (done(s) || (fresh && (s.energy < 24 || !now || now.n >= 9 || (!river && (lineBit() || (holes().filter((o) => o.fish).length < maxLines(s) && s.fish < FISH15 - 150 && items().some((k) => BAITS.has(k)))))))) {
            yield* tap(BTN.B); yield* frames(1); continue outer;
          }
        }
        yield* spamA(); continue;
      }
      bot.btn = 0;
      if (s.act) { landed = s.act === 3; quiet = 0; yield; continue; }
      if (++quiet > 3) {
        if (done(s) || s.npack >= s.packCap) continue outer;
        const now = holeAt(h.x);
        if (!now || now.n >= 9 || now.rest || now.fish) continue outer;
        if (++fails > 3) { say('jig will not start at', h.x, msg()); skip.push(h.x); continue outer; }
        yield* walkTo(now.x, 6, false); yield* tap(BTN.D); quiet = 0;
      }
      yield;
    }
  }
  bot.btn = 0;
  const s = st();
  say(`fished ${river ? 'the river' : 'the far ice'}: +${s.fish - n0} xp in ${((R.now() - t0) / 60000).toFixed(1)} min, fishing ${s.flv} (${s.fish}), pack ${s.npack}`);
}
/* Out in the bog anyway: bark for the cords of both bows (6 fibres), worms for the kirp (each halves
 * a bite's wait). The pile is dug out once: after that it wants 5 bones or a fish, and an hour (PR #103). */
let wormsAt = -99;
function* bogErrand() {
  let s = st();
  if (s.bow < 2 && !s.cord && s.fibres < 3 && !s16(902)) {
    yield* walkTo(WILLOW, 8); yield* tap(BTN.A); yield* frames(2);
    yield* until(() => R.act() !== 0 || !R.chopTo(), 2000); yield* idle();   /* A walks up to it first */
    say('willow: fibres', g('fibres'));
  }
  s = st();
  if (wormsAt < 0 && s.fish < FISH15) {
    yield* walkTo(COMPOST + 20, 3); yield* tap(BTN.A); yield* frames(2); yield* idle(12000);
    wormsAt = st().t; say('worms', g('worms'));
  }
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
  const order = TREES.map((t, i) => i).filter((i) => i < MAPLE0).sort((a, b) => TREES[a].x - TREES[b].x);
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
  for (let i = 0; i < MAPLE0; i++) {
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
    yield* until(() => R.chop() >= 0 || !R.chopTo(), 2000);   /* A walks to the tree first (PR #103) */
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
  if (i >= MAPLE0) mapleLeft[i - MAPLE0] = Math.max(0, mapleLeft[i - MAPLE0] - 3);
}
/* Woodcutting 20 out in the woods: straight on to the maples, not home first */
function* maplesNow() {
  const s = st();
  if (s.wc < XP20 || s.bow >= 2 || s.m >= 3 || s.sled + 3 > s.sledCap) return false;
  saveRun = false;
  bot.task = 'maple'; say('woodcutting 20: straight to the maples');
  yield* chopTree(MAPLE0);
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
  if (st().x < 520) yield* bogErrand();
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
  [1390, 2606, 2040, 2350, 2440], [588, 746, 1210, 1574, 1872, 2164],
  /* 1h31: 72 xp are still missing since the willow took a birch's place (PR #103): fourth spruces, on to the maples */
  [2482, 2522, 2566, 2650, 2690]].map((r) => r.map(treeAtX));
const R_PINE2 = 11;                                    /* the first step of the second pines */
const PINE2_XP = XP20 - 33 * 25 - 8 * 10;              /* from here the second pines and 8 logs of the last spruces are enough */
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
  if (n === 3) yield* bogErrand();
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
  yield* goIn(); yield* crafts();
  s = st(); if (s.boxCap - s.box < free) { yield* dig(true); yield* crafts(); }
  s = st(); const n = Math.min(free - (s.boxCap - s.box), s.sp + s.p - 4);
  if (n > 0) yield* burn(n);
}

/* ---------------------------------------------------------------- 9. the wolf, the bear and the werewolf
 * Bear and werewolf fight alike (bear_update, were_update in game.c): they come at you, stop 34 px away and strike a
 * moment later; an arrow stops them for a while. A shot holds the bot still for its draw + 0.3 s. The bot runs a little
 * faster than both. So: shoot while there is room for a whole shot, else run east; and with 3 hearts or fewer go up the
 * rope when the hits still needed do not fit in before the wall: from the press on nothing can strike, and the hits stay.
 * See the comment there and tools/BEAR_BOT_HARSH_PLAN.md for how the bear bot came to this. */
const REACH = 34, RUN_PX = 108;
const SHOT_REACH = 138, SHOT_FULL = 192;                 /* px: a 60 % draw of the maple bow reaches 141, a full one 215 */
const SHOT_END = 42;                                     /* px: it is still this far off when a shot is over, also if it missed */
const DARK_X_GUARD = 4396;
const bearNeeds = (s = st()) => { const left = Math.max(0, 10 - s.bearHits); return s.sil * 3 >= left ? Math.ceil(left / 3) : Math.max(0, left - 2 * s.sil); };
const wereNeeds = (s = st()) => Math.max(0, 5 - s.wereHits);
const BEAR = { name: 'bear', x: R.bearX, mad: R.bearMad, until: R.bearUntil, charge: 70, rear: 0.5, sting: 0.1, needs: bearNeeds, dead: (s) => s.bearDown, ammo: (s) => s.arrows };
const WERE = { name: 'werewolf', x: R.wereX, mad: R.wereMad, until: R.wereUntil, charge: 80, rear: 0.36, sting: 0.28, needs: wereNeeds, dead: (s) => s.were === 2, ammo: (s) => s.sil };
const shotBusy = (draw) => (draw + 400 + 70) / 1000;     /* s a shot holds the bot still, with a few frames for the turn */
/* Can r more arrows go in before the wall, room px behind the bot, with the animal d px off? The last one only has to hit
 * before the blow lands. */
function canFinish(foe, d, room, r) {
  let stall = 0.25;
  for (let guard = 0; guard < 40; guard++) {
    if (r <= 0) return true;
    if (r === 1 && stall + Math.max(0, d - REACH) / foe.charge + foe.rear > 0.36 + d / 330 + 0.2) return true;
    const goal = SHOT_END + foe.charge * (shotBusy(370) - stall);
    if (d >= goal) { d -= foe.charge * (shotBusy(370) - stall); r--; stall = foe.sting; continue; }
    const need = (goal - d + 8) * RUN_PX / (RUN_PX - foe.charge);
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
/* walk over the arrows that lie about, within far px */
function* pickUp(far = 400) {
  yield* until(() => !R.arrState(), 1500);
  for (let guard = 0; guard < 12; guard++) {
    const s = st(), l = lying().filter((q) => q.ug === !!s.under && Math.abs(q.x - s.x) < far && !q.bad).sort((a, b) => Math.abs(a.x - s.x) - Math.abs(b.x - s.x));
    if (!l.length || s.arrows >= 90) break;
    const n = s.arrows;
    yield* walkTo(l[0].x, 1, false);
    if (st().arrows <= n) break;
  }
  faceTo = 0;
}
/* The wolf (3 arrows): the first from as far as the bow reaches; then it comes at 120 px/s, faster than you run, so stand and shoot. */
function* huntWolf() {
  bot.task = 'wolf'; bot.foe = { name: 'wolf', x: R.wolfX }; faceTo = 0;
  yield* goOut();
  const hp0 = g('hearts');
  yield* walkTo(st().x < WOLF_HOME ? WOLF_HOME - 330 : WOLF_HOME + 330, 20);
  for (let guard = 0; guard < 60 * 120 && !st().fur; guard++) {
    const s = st();
    if (!s.under && s.x < 4000) { say('the wolf won:', msg()); break; }
    if (s.under) { say('knocked out:', msg()); break; }
    if (s.act) { bot.btn = 0; yield; continue; }
    if (!s.arrows) { yield* until(() => !R.arrState(), 1500); if (!st().arrows) { yield* pickUp(250); if (!st().arrows) break; } continue; }
    const d = R.wolfX() - s.x, dir = d > 0 ? BTN.R : BTN.L, a = Math.abs(d), mad = R.wolfMad(), far = s.bow > 1 ? 195 : 140;
    if (a > far && !mad) { bot.doing = 'near'; bot.btn = dir; faceTo = dir; yield; continue; }
    if (mad && a > far) { bot.btn = 0; yield; continue; }
    bot.doing = 'shot';
    yield* shoot(dir, s.bow > 1 ? (a > 125 ? 610 : 370) : (a > 95 ? 1010 : 610));
  }
  if (st().fur) { say(`THE WOLF IS DOWN, silver ${g('silver')}, hearts ${hp0} to ${g('hearts')}`); yield* pickUp(); }
  bot.foe = null;
  return !!st().fur;
}
/* Up the rope: from the press on you count as outside, so nothing can strike during the climb. */
function* leaveCave(why) {
  bot.doing = 'leave'; say('out of the cave:', why);
  for (let guard = 0; guard < 60 * 40 && g('under'); guard++) {
    const d = CAVE_X - st().x;
    if (Math.abs(d) <= 7 && !st().act) { bot.btn = 0; yield; yield* tap(BTN.U); yield* idle(5000); }
    else if (Math.abs(d) > 24) yield* runWay(d > 0 ? BTN.R : BTN.L);
    else if (R.autoDir()) { bot.btn = 0; yield; }           /* running on: it comes past the rope */
    else { bot.btn = d > 0 ? BTN.R : BTN.L; faceTo = bot.btn; yield; }
  }
  return !g('under');
}
function* enterCave() {
  if (g('under') && g('x') >= DARK_X_GUARD) return;
  yield* goOut(); yield* walkTo(CAVE_X, 3, g('energy') > 70);
  yield* tap(BTN.D); yield* idle(5000);
  if (!g('under')) throw new Error('could not climb into the cave');
  faceTo = 0;
}
/* before the den: lay what it wants, then run off to where the first shot goes from */
function* backOff() {
  for (let guard = 0; guard < 600 && g('x') < LAIR + 184; guard++) yield* runWay(BTN.R);
  if (R.autoDir()) yield* tap(BTN.L, 1);
  bot.btn = 0; yield;
  yield* waitMs(480); yield* tap(BTN.L, 1); faceTo = BTN.L;
}
function* layBait() {
  yield* walkTo(BAIT_AT, 5);
  for (let guard = 0; guard < 8 && st().bait < 3; guard++) { yield* tap(BTN.A); yield* frames(1); yield* idle(3000); }
  if (st().bait < 3) { say('no bait laid:', msg()); return false; }
  say('3 fish laid: backing off');
  yield* backOff();
  yield* until(() => !R.bearWake(), 6000);
  return true;
}
function* laySalmon() {
  yield* walkTo(BAIT_AT, 5);
  for (let guard = 0; guard < 4 && !st().were; guard++) { yield* tap(BTN.A); yield* frames(1); yield* idle(3000); }
  if (!st().were) { say('no salmon laid:', msg()); return false; }
  say('the salmon is laid: backing off');
  yield* backOff();
  /* the arrow may only leave once it is out, or a plain one is taken: draw so that it leaves right after */
  yield* until(() => !R.wereWake() || ((R.wereWake() - R.now()) | 0) < 480, 6000);
  if (g('x') - LAIR <= SHOT_FULL + 6) yield* shoot(BTN.L, 610);
  return true;
}
/* Down in the cave till foe is dead: 'won', 'lost' (knocked out: all you carried is gone) or 'out' (up the rope, to come back) */
function* fightInside(foe) {
  const hp0 = g('hearts'), careful = hp0 <= 3;
  bot.foe = foe;
  for (let guard = 0; guard < 60 * 180; guard++) {
    const s = st();
    if (foe.dead(s)) { bot.btn = 0; return 'won'; }
    if (!s.under || s.x < DARK_X_GUARD) { say('knocked out:', msg()); return 'lost'; }
    if (s.act) { bot.btn = 0; yield; continue; }
    if (s.hp === 1 && hp0 > 1) return (yield* leaveCave('one heart left')) ? 'out' : 'lost';
    if (!foe.ammo(s) && !R.arrState()) return (yield* leaveCave(`out of arrows for the ${foe.name}, ${foe.needs()} to go`)) ? 'out' : 'lost';
    const fx = foe.x(), east = s.x >= fx, d = Math.abs(s.x - fx), mad = foe.mad();
    const toFoe = east ? BTN.L : BTN.R, away = east ? BTN.R : BTN.L;
    if (!mad && d > SHOT_FULL) { bot.doing = 'near'; bot.btn = toFoe; faceTo = toFoe; yield; continue; }
    const stall = mad ? Math.max(0, (foe.until() - R.now()) | 0) / 1000 : 0.25;   /* roaring or stung: it stands */
    const draw = d - foe.charge * Math.max(0, 0.36 - stall) > SHOT_REACH ? 610 : 370;
    const goal = SHOT_END + foe.charge * Math.max(0, shotBusy(draw) - stall);
    if (foe.ammo(s) && d >= goal) { bot.doing = 'shot'; yield* shoot(toFoe, draw); continue; }
    if (careful && Math.abs(s.x - CAVE_X) <= 6 && !canFinish(foe, d, CAVE_W1 - s.x, foe.needs())) {
      if (yield* leaveCave(`${foe.needs()} hits to go, the ${foe.name} ${d} px off`)) return 'out';
    }
    if (east ? s.x < CAVE_W1 - 2 : s.x > CAVE_W0 + 2) { bot.doing = 'run'; yield* runWay(away); continue; }
    if (!foe.ammo(s)) { bot.btn = 0; yield; continue; }
    bot.doing = 'cornered'; yield* shoot(toFoe, 370);
  }
  return 'lost';
}
/* One visit to the cave: the bear if it is not down, then the werewolf if there is a salmon (or it is out already) and
 * enough silver. Returns when nothing more can be done down there. */
function* cave() {
  bot.task = 'cave';
  for (let round = 0; round < 12; round++) {
    let s = st();
    if (s.were === 2) return 'done';
    if (!s.bearDown && s.were === 0) {
      if (s.arrows < bearNeeds(s) || (!s.bearHits && s.bait < 3 && s.raw < 3 - s.bait)) break;
      if (s.bearHits && !s.under) yield* until(() => { const d = Math.abs(R.bearX() - CAVE_X); return d > 128 && (d > 190 || canFinish(BEAR, d - 10, CAVE_W1 - CAVE_X, bearNeeds())); }, 60000);
      yield* enterCave();
      say('in the cave for the bear; hearts', g('hearts'), 'arrows', g('arrows'), 'silver', g('silver_arrows'), 'energy', g('energy'));
      if (st().bait < 3 && !st().bearHits && !(yield* layBait())) break;
      const t0 = R.now(), end = yield* fightInside(BEAR);
      if (end === 'lost') return 'lost';
      if (end === 'out') { if (!st().arrows) break; continue; }
      say(`THE BEAR IS DOWN (${((R.now() - t0) / 1000).toFixed(1)} s), arrows ${g('arrows')}, silver ${g('silver_arrows')}, hearts ${g('hearts')}`);
      bot.foe = null;
      s = st();
      if (!(s.salmon && s.sil >= 7)) yield* pickUp(800);
      continue;
    }
    if (s.were === 0 ? !(s.salmon && s.sil >= 5) : s.sil < 1) break;
    yield* enterCave();
    if (!st().were) { if (!(yield* laySalmon())) break; }
    const t0 = R.now(), end = yield* fightInside(WERE);
    if (end === 'lost') return 'lost';
    if (end === 'won') { say(`THE WEREWOLF IS DOWN (${((R.now() - t0) / 1000).toFixed(1)} s).`, R.banner(), 'hearts', g('hearts'), 'silver arrows left', g('silver_arrows')); return 'done'; }
  }
  bot.foe = null;
  if (g('under') && g('x') >= DARK_X_GUARD) yield* leaveCave('done here');
  return 'out';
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
  while (R.menuSel() !== 0) yield* tap(BTN.U);
  yield* tap(BTN.U);                                             /* round to the last row: NEW WINTER */
  yield* tap(BTN.A); yield* frames(2); yield* tap(BTN.A); yield* frames(10);
  if (R.menuOpen()) yield* tap(BTN.B);
  if (R.intro()) yield* tap(BTN.B);
  const s = st();
  if (s.t - s.born > 1 || s.sp !== 2 || s.bones) throw new Error('no new winter? ' + JSON.stringify(s));
  if (winterMode() !== mode || (mode === 'harsh') !== !!harshAll() || s.hp !== (mode === 'harsh' ? 3 : 5)) throw new Error(`not a ${mode} winter? ${winterMode()}, hearts ${s.hp}`);
  route = 0; keep(); mapleLeft[0] = mapleLeft[1] = 3; wormsAt = -99;
  say('NEW WINTER,', mode + ', hearts', s.hp);
}
/* the wood: {p} a trip of plan() worth making now, or null */
function woodTrip(s) {
  if (s.wc >= XP20 || routeHold(s) !== null) return null;
  const p = plan(s);
  return p.logs > 0 && (p.logs >= p.cap0 || p.logs >= 9 || p.xp >= XP20 || soon(s, p, 10) === 0) ? p : null;
}
/* seconds until the wood wants the bot; Infinity: not for now */
function woodHold(s) {
  if (s.wc >= XP20) return Infinity;
  const h = routeHold(s);
  if (h !== null) return h;
  return woodTrip(s) ? 0 : 60;
}
function* main(fresh, mode) {
  if (fresh) yield* newWinter(mode);
  const marks = bot.marks = {}, mark = (k) => { if (!(k in marks)) { marks[k] = g('game_min') - g('born'); say('---', k); } };
  let homeAt = -1, idleSaid = -99;
  for (let step = 0; step < 100000; step++) {
    let s = st();
    if (s.dead) throw new Error('the winter ended');
    if (s.fur) mark('wolf'); if (s.wc >= XP20) mark('wc20'); if (s.fish >= FISH15) mark('fishing15'); if (s.bow > 1) mark('maple bow');
    if (s.salmon) mark('salmon'); if (s.suit) mark('bear');
    if (s.were === 2) {
      mark('werewolf'); bot.result = { won: true, minutes: s32(3468), bear: s32(1668), banner: R.banner(), marks };
      say('DONE, werewolf after', fmt(s32(3468))); return;
    }
    /* the maple bow: straight after Woodcutting 20 */
    if (s.wc >= XP20 && s.bow < 2) {
      if (s.m < 3) {
        if (s.sled) { yield* goIn(); if (st().sled) yield* homeWork(); if (st().m >= 3) continue; }
        bot.task = 'maple'; say('woodcutting 20: to the maples');
        yield* goOut(); yield* chopTree(MAPLE0); if (st().sled < 3) yield* chopTree(MAPLE0 + 1);
        yield* goIn(); continue;
      }
      yield* goIn();
      if (!s.cord) {                                      /* its string */
        if (s.fibres >= 3) { if (!(yield* craft('cord'))) throw new Error('cord failed: ' + msg()); continue; }
        if (s16(902)) throw new Error('no cord for the maple bow, and the willow is bare');
        bot.task = 'willow'; yield* goOut(); yield* bogErrand(); yield* goIn(); continue;
      }
      if (s.bones >= 6 && s.clv >= 5) { bot.task = 'maple bow'; if (!(yield* craft('bow'))) throw new Error('maple bow failed: ' + msg()); continue; }
      yield* tendFish(); yield* crafts();
      if (st().bones < 6 && items().some((k) => RAW.has(k))) continue;
      if (st().bones < 6) { bot.task = 'fish'; yield* fishing(false, (q) => q.raw + q.bones >= 7); yield* tendFish(); continue; }
      if (st().clv < 5) { say('crafting', s.clv, 'needs 5'); yield* fishing(false, () => false); yield* tendFish(); }
      continue;
    }
    /* wood on time */
    const hold = woodHold(s), route0 = routeHold(s);
    if (hold <= 0) {
      if (route0 !== null) { bot.task = 'route'; yield* routeTrip(); }
      else { bot.task = 'trip'; const p = woodTrip(s); say(`trip: ${p.logs} logs at ${p.visit.map((i) => TREES[i].x).join(',')}`); yield* trip(p); yield* homeWork(); }
      continue;
    }
    if (homeAt !== route || (s.sled && s.under)) { homeAt = route; yield* goIn(); yield* homeWork(); yield* tendFish(); yield* crafts(); continue; }
    /* the end: the salmon in the pack */
    if (s.were === 1 || (s.salmon && s.bow > 1)) { yield* finale(); continue; }
    /* the first wolf, once there is a bow */
    /* with 3 hearts only with the maple bow: the spruce one is so slow that the wolf bites twice */
    if (!s.fur && s.bow > (s.hp > 3 ? 0 : 1) && s.arrows >= 5 && s.hp >= 2 && hold > 150) { yield* huntWolf(); continue; }
    if (s.energy < 45 && hold > 60) { bot.task = 'rest'; yield* rest(); continue; }
    if (s.fish < FISH15) {
      if (hold < 45) { bot.task = 'wait'; yield* sleep(); yield* waitMs(500); continue; }
      bot.task = 'fish';
      let last = 0, stop = false;
      yield* fishing(false, (q) => { if (R.now() - last > 900) { last = R.now(); stop = q.fish >= FISH15 || woodHold(q) <= 0; } return stop; });
      if (woodHold(st()) <= 0 && st().npack < 9) continue;           /* the trees first; the fish keep */
      yield* tendFish(); yield* homeWork();
      continue;
    }
    /* Fishing 15: the salmon */
    const sn = salmonNext(s);
    if (!sn) { yield* goIn(); yield* dig(true); if (!st().radio) { say('no logs for the radio room'); yield* fishing(true, (q) => q.salmon); } continue; }
    if (sn.wait * 60 <= 24) {
      if (sn.left < 1) { yield* waitMs(3000); continue; }
      bot.task = 'salmon'; say(`the salmon is in the river for ${sn.left} min`);
      let last = 0, gone = false;
      yield* fishing(true, (q) => { if (q.salmon) return q.raw >= 3 - q.bait || q.bearDown; if (R.now() - last > 900) { last = R.now(); const n = salmonNext(q); gone = n && n.wait > 1; } return gone; });
      if (!st().salmon) { yield* rest(); if (g('pack') > 4) yield* tendFish(); }
      continue;
    }
    if (Math.abs(idleSaid - s.t - sn.wait) > 3) { idleSaid = s.t + sn.wait; say(`the radio: a salmon in ${sn.wait} min`); }
    /* time to spare: the bear with plain arrows, but not so early that a new one moves in before the salmon */
    if (s.bow > 1 && !s.bearDown && sn.wait > 7 && sn.wait < 170 && s.hp >= 3) {
      if (s.arrows < 15) { yield* goIn(); yield* tendFish(); yield* crafts(); s = st(); }
      if (s.arrows < 13) { yield* fishing(false, (q) => q.raw >= 11); yield* tendFish(); continue; }
      if (s.raw < 3 - s.bait) { yield* fishing(false, (q) => q.raw >= 3); continue; }
      yield* rest(60);
      if ((yield* cave()) === 'lost') say('lost to the bear');
      continue;
    }
    if (yield* readySilver()) continue;
    if (s.npack > 3) { yield* tendFish(); if (st().npack < s.npack) continue; }
    bot.task = 'sleep'; yield* sleep(); yield* waitMs(4000);
  }
}
/* tips on the arrows: 10 at once if there are that many. True if it made something */
function* readySilver(min = 10) {
  const s = st();
  if (!s.silver || s.sil >= 9) return false;
  yield* goIn();
  if (s.arrows - s.sil < min) {
    if (s.bones >= 2 && s.sp >= 1) return yield* craft('arrows');
    if (min > 5) return false;
  }
  return yield* craft('tips');
}
function* finale() {
  bot.task = 'finale';
  let s = st();
  const need = (s.were === 1 ? wereNeeds(s) : 5) + (s.bearDown || s.were === 1 ? 0 : 4);
  if (s.sil < need && s.silver) { if (yield* readySilver()) return; yield* tendFish(); if (yield* readySilver(1)) return; }
  s = st();
  if (s.sil < 1 || (s.were === 0 && s.sil < 5)) {
    if (!s.fur && s.arrows >= 3) { yield* huntWolf(); return; }
    if (!s.fur) { yield* fishing(false, (q) => q.raw >= 6); yield* tendFish(); yield* crafts(); return; }
    throw new Error('out of silver: ' + s.sil + ' arrows');
  }
  if (!s.bearDown && s.were === 0) {
    if (s.raw < 3 - s.bait && !s.bearHits) { yield* fishing(false, (q) => q.raw >= 3); return; }
  }
  if ((yield* cave()) === 'lost') say('LOST in the cave:', msg());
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
/* hearts lost: when, how far off the animal stood and what the bot was doing (bot.fights) */
let lastHp = 9;
function watchFight() {
  const hp = g('hearts');
  if (hp < lastHp && bot.foe) bot.hits.push({ foe: bot.foe.name, x: g('x'), d: g('x') - bot.foe.x(), doing: bot.doing });
  lastHp = hp;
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
  if (mode !== 'easy' && mode !== 'harsh') throw new Error("werewolf bot: mode is 'easy' or 'harsh'");
  this.err = null; this.result = null; this.hits = []; this.foe = null; this.gen = main(fresh, mode); this.running = true; say('started');
};
bot.resume = function () { this.start(false); };
bot.stop = function () { this.running = false; this.btn = 0; say('stopped'); };
bot.status = function () {
  const s = st();
  return { task: this.task, running: this.running, err: this.err && String(this.err), time: fmt(s.t - s.born), mode: winterMode(), harsh_all: !!harshAll(), x: s.x, under: s.under,
    woodcutting: s.wlv, wc_xp: s.wc, fishing: s.flv, fish_xp: s.fish, crafting: s.clv, box: [s.sp, s.p, s.b, s.m], sled: s.sled + '/' + s.sledCap, bones: s.bones, arrows: s.arrows, silver_arrows: s.sil,
    silver: s.silver, bow: s.bow, salmon: s.salmon, bear: s.bearDown ? 'down' : s.bearHits + ' hits', werewolf: s.were === 2 ? 'dead' : s.wereHits + ' hits', hearts: s.hp, energy: s.energy, food: s.food,
    rooms: s.rooms, stove: s.stove, msg: msg(), last: log.slice(-6) };
};
bot.debug = { st, R, S0, g, tree, plan, TREES, msg, ex, lv, holes, salmonNext, walkTo, chopTree, tap, frames, goIn, goOut, homeWork, tendFish, fishing, eat, craft, crafts, dig, burn, huntWolf, cave, sleep, BTN };
bot.run = function (gen) { this.err = null; this.gen = gen; this.running = true; };
bot.slot = SLOT;
/* spawn(n, true, 'harsh'): open n more tabs, each with its own slot, load this bot into them and start a new winter in each.
 * Chrome blocks the tabs unless pop-ups are allowed for the site (address bar icon, once). The tabs may stay in
 * the background: a worker drives their frames. Returns the slots it started. */
bot.spawn = async function (n = 1, fresh = true, mode = 'easy') {
  const src = window.__botSrc;
  if (!src) throw new Error('werewolf bot: no source kept; load the bot with a <script> element');
  const used = new Set([SLOT]), out = [];
  for (let k = 0; k < n; k++) {
    let s = 1; while (used.has(s) || !slotFree(s)) s++;
    used.add(s);
    const w = window.open(location.href.split('#')[0], 'bearbot' + s);
    if (!w) throw new Error('werewolf bot: pop-up blocked; allow pop-ups for this site and call spawn again');
    for (let i = 0; i < 200 && !(w.document && w.document.readyState === 'complete' && w.location.pathname === location.pathname); i++) await new Promise((r) => setTimeout(r, 100));
    try { w.sessionStorage.setItem('bearbot.tab', Math.random().toString(36).slice(2)); } catch (e) {}   /* not the opener's copied id */
    const el = w.document.createElement('script'); el.textContent = src; w.document.documentElement.appendChild(el); el.remove();
    for (let i = 0; i < 600 && !(w.__bot && w.__bot.slot === s); i++) await new Promise((r) => setTimeout(r, 100));
    if (!w.__bot) { console.warn('WEREBOT spawn: slot ' + s + ' did not load'); continue; }
    w.__bot.start(fresh, mode); out.push(s);
    console.log('WEREBOT spawn: slot ' + s + ' started');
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
  return rows.sort((a, b) => a.slot - b.slot).map(({ slot, stale, task, running, err, mode, time, woodcutting, fishing, silver_arrows, hearts, result, last }) =>
    ({ slot, stale, task, running, err, mode, time, woodcutting, fishing, silver_arrows, hearts, result, last }));
};
window.__bot = bot;
console.log('WEREBOT ready (slot ' + SLOT + '): __bot.start() begins a NEW WINTER in this slot; __bot.spawn(n) opens n more; __bot.all() lists them');
})();
