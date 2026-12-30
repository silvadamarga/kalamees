// Bots of different play styles (src/bot.inc) play many winters from the start, fast and without pictures, side by side.
// Needs ./build_dev.sh first. Nothing goes online.
//   node tools/bot.mjs [--n 20] [--hours 24] [--seed 1] [--mode harsh|normal|hardcore] [--style all|lumberjack|...]
//                      [--session 30 --away 240] [--hour 10] [--tune name=value,name=value] [--json]
// --n: winters for each style. All styles: the middle winter of each. One style: also its quickest and slowest.
// --session and --away: minutes played before a break, and minutes away. Without them it plays without a break.
// Any of these winters can be watched on build/bot.html with the same settings and seed.
import fs from 'fs';
import os from 'os';
import { Worker, isMainThread, parentPort, workerData } from 'worker_threads';
import '../dev/botrun.js';

const wasm = () => new WebAssembly.Module(fs.readFileSync(new URL('../build/dev.wasm', import.meta.url)));
if (!isMainThread) {
  const m = wasm();
  parentPort.on('message', async (o) => parentPort.postMessage(await BotRun.play(m, o)));
} else {
  const a = { n: '20', hours: '24', seed: '1', mode: 'harsh', style: 'all', session: '0', away: '0', hour: '10', tune: '' };
  for (let i = 2; i < process.argv.length; i++) {
    const k = process.argv[i].replace(/^--/, '');
    if (k === 'json') a.json = true;
    else if (k in a && process.argv[i + 1] !== undefined) a[k] = process.argv[++i];
    else { console.error(`don't know ${process.argv[i]}, see the top of tools/bot.mjs`); process.exit(2); }
  }
  const mode = ['normal', '', 'harsh', 'hardcore'].indexOf(a.mode), styles = await BotRun.styles(wasm());
  const pick = a.style === 'all' ? styles.map((_, i) => i) : [styles.findIndex((s) => s.name.toLowerCase() === a.style.toLowerCase())];
  if (mode < 0 || pick[0] < 0) { console.error(`--mode harsh, normal or hardcore; --style all, ${styles.map((s) => s.name.toLowerCase()).join(', ')}`); process.exit(2); }
  const tune = Object.fromEntries(a.tune.split(',').filter(Boolean).map((s) => { const [k, v] = s.split('='); return [k.trim(), Math.round(+v)]; }));
  const o = { mode, session: +a.session, away: +a.away, hour: +a.hour, hours: +a.hours, tune };
  const bad = (await BotRun.make(wasm(), { ...o, style: 0, seed: 1 })).badTune;
  if (bad.length) { console.error(`no such number in src/tune.h: ${bad.join(', ')}`); process.exit(2); }
  const todo = pick.flatMap((style) => Array.from({ length: +a.n }, (_, i) => ({ ...o, style, seed: +a.seed + i }))), out = [];
  await Promise.all(Array.from({ length: Math.min(todo.length, Math.max(1, os.availableParallelism() - 1)) }, () => new Promise((done, fail) => {
    const w = new Worker(new URL(import.meta.url));
    const next = () => { if (todo.length) w.postMessage(todo.shift()); else { w.terminate(); done(); } };
    w.on('message', (r) => { out.push(r); next(); }); w.on('error', fail);
    next();
  })));
  out.sort((x, y) => x.style - y.style || x.seed - y.seed);
  if (a.json) console.log(JSON.stringify(out));
  else {
    const hm = (m) => m === null ? '-' : m >= 60 ? `${Math.floor(m / 60)}h ${String(m % 60).padStart(2, '0')}m` : `${m}m`;
    console.log(`${a.n} winters each of up to ${a.hours} h, ${a.mode}${o.session ? `, ${o.session} min at a time and ${o.away} min away` : ', no breaks'}\n`);
    const of = pick.map((i) => out.filter((r) => r.style === i)), share = (rs, i) => `${Math.round(100 * rs.reduce((s, r) => s + r.cats[i].s, 0) / Math.max(1, rs.reduce((s, r) => s + r.played, 0)))}%`;
    const line = (name, cells) => console.log(name.padEnd(34) + cells.map((c) => String(c).padStart(12)).join(''));
    if (pick.length > 1) {              // a column for each style; * = not in every winter
      const sums = of.map((rs) => BotRun.sum(rs));
      line('first time, winter time', pick.map((i) => styles[i].name));
      sums[0].forEach((f, k) => line(f.name, sums.map((s) => hm(s[k].at) + (s[k].n && s[k].n < s[k].of ? '*' : ''))));
      console.log('\n* not in every winter');
      line('\nplaying time', pick.map((i) => styles[i].name));
      out[0].cats.forEach((c, i) => line(c.name, of.map((rs) => share(rs, i))));
    } else {
      const ms = (s) => s === null ? '-' : s < 600 ? `${Math.floor(s / 60)}m ${String(s % 60).padStart(2, '0')}s` : hm(Math.round(s / 60));
      console.log(`${styles[pick[0]].name}: ${styles[pick[0]].note}\n`);
      line('first time', ['got there', 'middle', 'quickest', 'slowest', 'played']);
      for (const f of BotRun.sum(out)) line(f.name, [`${f.n}/${f.of}`, hm(f.at), hm(f.min), hm(f.max), ms(f.played)]);
      line('\nplaying time', []);
      out[0].cats.forEach((c, i) => line(c.name, [share(out, i)]));
    }
    of.forEach((rs, i) => {
      const dead = rs.filter((r) => r.dead), stuck = rs.filter((r) => r.stuck);
      if (dead.length) console.log(`${styles[pick[i]].name} died in ${dead.length} of ${rs.length}, after ${hm(Math.min(...dead.map((r) => r.minutes)))} at the soonest: seeds ${dead.map((r) => r.seed).join(', ')}`);
      if (stuck.length) console.log(`${styles[pick[i]].name} stuck: ${stuck.map((r) => `seed ${r.seed} (${r.stuckAt})`).join(', ')}`);
    });
  }
}
