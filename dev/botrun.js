/* One winter played by the bot (src/bot.inc), with its own clock: the same settings always give the same winter.
 * Used by dev/bot.html to watch one, by its background worker and by tools/bot.mjs to play many. It has no network
 * and no storage: nothing is saved, nothing goes online. */
globalThis.BotRun = class BotRun {
  static STEP = 20;                     /* ms a frame */
  static IDLE = 100;                    /* ...while the bot only sits and waits; the game takes no longer ones */
  /* o: seed, mode 0 normal 2 harsh 3 hardcore, style (a row of STYLE in bot.inc), session and away in minutes (0 = no breaks),
   * hour the winter starts at, tune {knob: value}; on: {present(ptr), tone(f, ms)} */
  static async make(wasm, o, on = {}) {
    const r = new BotRun();
    Object.assign(r, { o, on, frames: 0, ms: 0, skipped: 0, start: Date.UTC(2026, 11, 1, o.hour ?? 10) / 1000, bot: false, held: 0, buttons: 0 });
    const no = () => 0;
    const env = {
      js_buttons: () => (r.buttons = r.bot ? r.ex.bot_buttons() : r.held),
      js_millis: () => 1000 + r.ms, js_time: () => r.time(), js_tz: no,
      js_present: (p) => on.present && on.present(p), js_tone: (f, ms) => on.tone && on.tone(f, ms),
    };
    for (const i of WebAssembly.Module.imports(wasm)) if (!env[i.name]) env[i.name] = no;
    r.ex = (await WebAssembly.instantiate(wasm, { env })).exports;
    r.ex.web_init();
    const ks = [0, 1].map((l) => Object.fromEntries(Array.from({ length: r.ex.dev_count(l) }, (_, i) => [r.str(r.ex.dev_name(l, i)), i])));
    r.stateIdx = ks[1];
    r.badTune = Object.keys(o.tune || {}).filter((k) => !(k in ks[0]));
    for (const [k, v] of Object.entries(o.tune || {})) if (k in ks[0]) r.ex.dev_set(0, ks[0][k], v);
    r.ex.bot_start(o.seed, o.mode, o.style, o.session, o.away);
    r.bot = true;
    return r;
  }
  static async styles(wasm) {
    const r = await BotRun.make(wasm, { seed: 1, mode: 2, style: 0, session: 0, away: 0 });
    return Array.from({ length: r.ex.bot_styles() }, (_, i) => ({ name: r.str(r.ex.bot_style(i, 0)), note: r.str(r.ex.bot_style(i, 1)) }));
  }
  time() { return this.start + Math.floor(this.ms / 1000) + this.skipped; }
  str(p) { const u = new Uint8Array(this.ex.memory.buffer); let n = p; while (u[n]) n++; return new TextDecoder().decode(u.subarray(p, n)); }
  state(name) { return this.ex.dev_get(1, this.stateIdx[name]); }
  frame() { this.frames++; this.ms += this.bot && this.ex.bot_idle() ? BotRun.IDLE : BotRun.STEP; this.ex.web_frame(); if (this.bot) this.skipped += this.ex.bot_skip(); }
  get dead() { return !!this.ex.bot_info(0); }
  get minutes() { return this.ex.bot_info(4); }      /* the winter's age, breaks and all */
  get played() { return this.ex.bot_info(1); }       /* s with the game open */
  report() {
    const e = this.ex;
    return {
      seed: this.o.seed, style: this.o.style, dead: this.dead, minutes: this.minutes, played: this.played, breaks: e.bot_info(3),
      stuck: e.bot_info(2), stuckAt: this.str(e.bot_stuck_at()),
      firsts: Array.from({ length: e.bot_firsts() }, (_, i) => ({ name: this.str(e.bot_first_name(i)), at: e.bot_first(i, 0), played: e.bot_first(i, 1) })),
      cats: Array.from({ length: e.bot_cats() }, (_, i) => ({ name: this.str(e.bot_cat_name(i)), s: e.bot_cat_s(i) })),
      end: Object.fromEntries(['food', 'energy', 'hearts', 'stove', 'bones', 'rooms'].map((k) => [k, this.state(k)])),
    };
  }
  /* The whole winter at once, without pictures, up to o.hours of the winter. */
  static async play(wasm, o) {
    const r = await BotRun.make(wasm, o);
    r.ex.dev_draw(0);
    const end = o.hours * 60;
    while (!r.dead && r.minutes < end) for (let i = 0; i < 500 && !r.dead; i++) r.frame();
    return r.report();
  }
  /* Many winters in one table: the middle one, and the quickest and slowest, of those that got there. */
  static sum(reports) {
    const med = (a) => a.length ? a.slice().sort((x, y) => x - y)[Math.floor((a.length - 1) / 2)] : null;
    return reports[0].firsts.map((f, i) => {
      const got = reports.map((r) => r.firsts[i]).filter((x) => x.at >= 0), at = got.map((x) => x.at);
      return { name: f.name, n: got.length, of: reports.length, at: med(at), min: at.length ? Math.min(...at) : null, max: at.length ? Math.max(...at) : null, played: med(got.map((x) => x.played)) };
    });
  }
};
