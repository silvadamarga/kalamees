// The built game (build/kalamees.wasm) in the headless simulator, tools/sim.mjs: a new winter, then every save in
// tests/saves/. Each is played for a while, put away and opened again. Nothing goes online: sim.mjs has no network.
import fs from 'fs';
import os from 'os';
import path from 'path';
import { execFile } from 'child_process';

const wasm = process.argv[2] || 'build/kalamees.wasm';
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'kalamees-'));
const src = fs.readFileSync('src/game.c', 'utf8');
const VERSION = +src.match(/#define SAVE_VERSION (\d+)/)[1];
const script = path.join(tmp, 'script.json');
fs.writeFileSync(script, JSON.stringify({ speed: 60, steps: [
  { press: 'B', f: 10 }, { hold: 'R', f: 120 }, { press: 'A', f: 60 }, { press: 'D', f: 120 }, { press: 'U', f: 120 },
  { press: 'T', f: 20 }, { press: 'T', f: 20 }, { reload: 1 }, { hold: 'L', f: 200 }, { press: 'A', f: 200 },
  { skip: 3 * 3600 }, { press: 'A', f: 20 }, { wait: 300 }, { reload: 1 }, { wait: 30 },
] }));

let bad = 0;
async function play(name, file) {
  const env = { ...process.env, SAVE_OUT: path.join(tmp, `${name}.out`) };
  delete env.SAVE_IN;
  if (file) {   // sim.mjs reads a save behind 8 bytes: anything, then its length
    const save = fs.readFileSync(file), head = Buffer.alloc(8);
    head.writeUInt32LE(save.length, 4);
    env.SAVE_IN = path.join(tmp, `${name}.in`);
    fs.writeFileSync(env.SAVE_IN, Buffer.concat([head, save]));
  }
  const failed = await new Promise((done) => {
    execFile(process.execPath, ['tools/sim.mjs', wasm, script, tmp], { env }, (err, out, stderr) => done(err && (stderr || String(err))));
  });
  const wrong = [];
  if (failed) wrong.push(failed.trim().split('\n').slice(0, 6).join('\n  '));
  else {
    const out = fs.readFileSync(env.SAVE_OUT), t = out.readInt32LE(16), born = out.readInt32LE(20);
    if (out.readUInt16LE(4) !== VERSION) wrong.push(`the save is version ${out.readUInt16LE(4)}, not ${VERSION}`);
    if (out.length !== out.readUInt16LE(6) + 8) wrong.push(`${out.length} bytes, not the save and its 8 byte signature`);
    // the old saves are at minute 9000: less means a new winter was started over them. 3 hours were skipped.
    if (t < (file ? 9000 : 480) + 180 || born !== 480) wrong.push(`the winter is at minute ${t}, born ${born}`);
  }
  if (wrong.length) { bad++; console.log(`${name}: ${wrong.join('; ')}`); }
}

const saves = fs.readdirSync('tests/saves').filter((f) => f.endsWith('.sav'));
const todo = [['new winter'], ...saves.map((f) => [f, path.join('tests/saves', f)])];
const some = Math.min(4, os.availableParallelism());   // that many at a time
await Promise.all(Array.from({ length: some }, async () => { while (todo.length) await play(...todo.shift()); }));
fs.rmSync(tmp, { recursive: true });
console.log(`wasm: a new winter and ${saves.length} old saves, ${bad} wrong`);
process.exit(bad ? 1 : 0);
