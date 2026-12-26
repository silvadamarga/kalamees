# Bear speedrun bot: handoff notes

Task (from the user): study the codebase, write a script that defeats the cave bear as fast as possible,
test it on https://silvadamarga.github.io/kalamees/staging/. User chose: **fair play, inputs only** (no cheats,
no dev_set/dev_action, no time skip). Reading state through the staging build's read-only dev hooks and
wasm memory is fine.

## Files

- `tools/bear_bot.js`: the bot (uncommitted). Syntax checks with `node --check`.
- Scratchpad (may be wiped): `C:\Users\C\AppData\Local\Temp\claude\s\121772324749\scratchpad\`
  - `serve.py`: tiny CORS server for the bot file. Run: `python serve.py C:/Users/C/IdeaProjects/kalamees/tools/bear_bot.js`
    (127.0.0.1:8765, sends `Access-Control-Allow-Private-Network`). It was started in the background and may still be running.
  - `fightsim.js`: offline sim of `bear_update` + bow vs the bot's fight policy. `node fightsim.js 9999 0.15`
    → 40/40 wins, ~1 heart lost on average, max 2, about 15 s. The policy without hysteresis lost 3 hearts every time.

## How the bot hooks in (verified working)

- The Chrome extension's `javascript_tool` runs in an **isolated world**: page globals are invisible to it. Run code in
  the page by appending a `<script>` element; pass results back through `document.documentElement.dataset.r`.
  The helpers used in the tab:
  ```js
  window.pg = (c) => { const s = document.createElement('script'); s.textContent = "try { document.documentElement.dataset.r = JSON.stringify((() => { " + c + " })()); } catch (e) { document.documentElement.dataset.r = 'ERR ' + e.message; }"; document.documentElement.appendChild(s); s.remove(); return document.documentElement.dataset.r; };
  window.loadBot = async () => { const code = await fetch('http://127.0.0.1:8765/bear_bot.js').then(r => r.text()); const s = document.createElement('script'); s.textContent = code; document.documentElement.appendChild(s); s.remove(); await new Promise(r => setTimeout(r, 800)); };
  ```
  (They live in the isolated world, so define them again in each new tab/page load.)
- The first load of the bot rewrites the page (fetch + `document.open/write`) with 5 patches: `STAGING = true`,
  `js_buttons` ORs in `window.__bot.btn`, the frame loop calls `window.__bot.tick()` first, `window.__kx = ex`, and
  `update.go()` disabled (no self-reload during a long run). The JS call that does the rewrite always times out
  (45 s CDP timeout); that is expected, the page is fine afterwards. Verified: `document.open` erases the old page's
  window listeners. Later loads see `window.__kx` and skip the rewrite (hot reload; stops the old bot first).
- Memory: `R0 = dev_msg() - 152` (offsets of R fields are in `R = {...}` in the bot; layout check passes).
  `&S.px` from the dev knob table; tree arrays found by their kind pattern, the live copy is the one just after `S.px`
  (two other copies are save buffers).
- API: `__bot.start()` (new winter: picks EASY via lowest `dev_info(11)` food rate, 5 hearts), `__bot.start(true, 'harsh')`
  (highest food rate, 3 hearts; see `BEAR_BOT_HARSH_PLAN.md`), `__bot.resume()`,
  `__bot.stop()`, `__bot.status()`, `__bot.log`, `__bot.debug.*` (tasks), `__bot.run(gen)`.
  Counters the hooks don't show (`bucket`, `tent`, `shedTier`, `radio`) persist in `localStorage['bearbot.mine']`.

## Dec 25: fixed route and a headless sim

- `node tools/bear_sim.mjs <staging index.html> [seed]` plays the bot against the real staging wasm with a fake clock, no
  network, about a minute a winter. Get the page with `curl -s https://silvadamarga.github.io/kalamees/staging/ -o staging.html`.
  It showed the old bot's 9 min stall in 7 of 8 seeds, as in slot 1. `BEAR_SIM_TREES=1` prints when each tree fell.
  It does not cover `inject()` (the page rewrite), tabs and slots, or uneven frame times.
- The critical path is: first spruces, + 30 min second spruces, first pines, + 45 min second pines, maple. These follow the
  fixed lists in `ROUTE`; home work waits until they are done. The third spruces and the birches still go by `plan()`,
  with about 7 min to spare before 1h18.
- All 10 birches count, the bog's (40, 96, 442) too: the second pines only start with `PINE2_XP`, which is out of reach if
  a birch is missed.
- The route step is saved in `bearbot.mine.N` as `route`; without it (an older run) `resume()` uses only `plan()`.
- The section below is the Dec 23 route, with 60 min regrowth for all trees. Kept for its XP sums.

- Only the fight: `BEAR_SIM_FIGHTS=200 BEAR_SIM_MODE=harsh BEAR_SIM_SAVE=<file> node tools/bear_sim.mjs <page>` plays 200 fights from
  one save in about 20 s, with uneven frames. The first call plays the winter to the cave and writes the save.
- The fight no longer follows the Dec 23 policy below. Its rules are in the comment above `fight()` in the bot.

## Route and why (numbers from src/game.c, src/tune.h)

Maple bow = 3 maple + 6 bones, Crafting 5 (192 XP), needs Woodcutting 20 (4332 XP). Only chopping gives WC XP.
Trees regrow 60 game min (= real min) after they fall; 3 logs each. Spruce 17 trees (10 XP/log), pine 11 (25, lv 10),
birch 10 (40, lv 15), maple 2 at 4526/4568 (60, lv 20). Plan: spruce ×3 waves (t0, t60, t120) + pine ×2 (t65, t125)
+ birch ×1 = 4380 XP, only 48 XP margin, so every log must be chopped. Expected lv 20 at ~t140, bear at ~t150 (~2.5 h).
Bones: 2 starting cooked perch + 10 jigged lake fish (1 bone each) = 12 → arrows ×3 (15) + 6 for the bow.
Crafting XP: bucket 10 + sled 25 + bow 30 + arrows 24 + sled2 60 + woodshed upgrade 50 = 199.

## The test run in progress when stopped (staging save, this Chrome profile)

- Old staging save backed up in `localStorage['botbackup.staging.save.v1']` before the bot started a new winter.
- Run reached 0h13 game time: wave 1 done at 0h05 (WC lv 7, 510 XP), workshop dug, sled 1, bow, bucket made,
  box 30 spruce, stove fed. Jigging at the hole at x 3042: pack 10/12 when stopped (needs 12, then cook + eat + arrows).
  It started ~2 min late because of the fixes below, so it is a test run, not a best time.
- The bot in the tab is probably still running (the user interrupted my polling, not the bot). Check `pg("return __bot.status()")`.

## Fixed so far

- Stand positions: `tree_at` takes the first tree within 14 px, so 588 pine shadowed 615 spruce; now each tree has
  `stand` with no other tree within 14 px (615, 588, 746, 772 use offset −11).
- Fight: retreat hysteresis (run east until `d >= 34 + 70*max(0, busy + 0.08 + 0.15 - 0.5)`). **Not yet loaded into
  the running tab**: hot reload with `await loadBot(); pg("__bot.resume(); return 1")` while it waits for trees.

## Verified on staging (Dec 23, later session)

- Spam A (`spamA()`, every 120 ms, re-tap if `R.boost()` is 400 ms old): boost held on 100% of jig frames.
- Holes: 10 fish each, then FISHED OUT for 60 min. `fish()` now walks the spots `HOLE_X + 48k` (k 0..11),
  takes the first with fish left or room to drill, and moves on when one runs out. A trip that catches
  nothing blocks fishing for 20 game min (`noFishUntil`), so `main` can't loop at an empty hole.
- Re-jig fires 1 frame after the landing (ACT_LAND, ~2.3 s, game-fixed). A lake jig took ~33 s with the boost.
- Running (`runTo` in `walkTo`, walks of 160+ px with energy 45+): 108 px/s vs 90, ~6 energy/s, stops within
  1 px of the target. The walk to the cave does not run (the fight's retreat needs energy over 20).

## Still unverified (watch these next)

1. `cookAll` / `eatAll` (pack navigation with LEFT to `pack_sel` 0, A to eat; raw fish must be cooked first) and arrows ×3.
2. Wave 2 at ~t60: trip trigger (`plan()` with regrow slack, `soon()`), pines joining when WC reaches 10.
3. `homeWork`: woodshed dig (4 sp + 6 pine), sled 2, woodshed upgrade, room/stove sinks when the box is full.
4. Birch after WC 15, then lv 20 → maple trip (tree index 38, stand 4513) → maple bow → cave (DOWN at 5224) → `fight()`.
5. Kill detection: msg `BEAR SUIT` / `THE BEAR IS DOWN` or banner `BEAR SPEEDRUN …`; speedrun time = `game_min - born`.

## Several bots at once (Dec 24)

- One bot per tab, each in its own save slot. Slot N uses `staging.botN.*` keys (save, player, settings) and
  `bearbot.mine.N`; slot 0 is the plain `staging.*` save, used only when the tab's `window.name` is `bearbot0`
  (or by a tab hooked by an older bot). The inject rewrites `NS = STAGING ? 'staging.' : ''` for this.
- Slot comes from `window.name` (`bearbotN`, survives the rewrite and reloads); an unnamed tab takes the lowest
  free slot from 1 up. Each tab writes a heartbeat `bearbot.hb.N` (90 s stale) and its status `bearbot.st.N`
  every 2 s from `tick`.
- `__bot.all()` in any tab lists every slot. `__bot.spawn(n)` opens n tabs and loads + starts the bot in each,
  but Chrome blocks the pop-ups until they are allowed for the site. Without that: open a staging tab, load
  the bot (it takes the next slot), `__bot.start()`.
- Dec 24, 5 slots at once: all 5 killed the bear, BEAR SPEEDRUN 2H 13M each (133 game min), 4-5 hearts left,
  5 arrows left. The whole route works end to end (cook/eat, arrows, waves 2-3, woodshed, birch, maple bow, fight).
- Verified: slots 1 and 2 in two tabs, both chopping, `all()` shows both, the hidden tab runs on worker frames.

## Notes

- The tab must stay visible (rAF stops when hidden; the bot then stalls, game time runs on).
- Staging sends nothing online. Do not run this on the live page.
- Nothing committed; user has not asked for a commit.
