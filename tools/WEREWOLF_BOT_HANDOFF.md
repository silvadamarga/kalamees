# Werewolf speedrun bot: progress (Dec 25)

Task (from the user): a werewolf bot, based on the bear bot. Same rule as there: button presses only, no cheats, no time skip.

## State

Ported on Dec 25 to the game after PR #100 and #103 (`1d80cc2`). The bot plays whole winters headless, easy and harsh, and has
won two easy winters in the browser on `/staging/main/`. Harsh has not been run in the browser. Nothing is committed.

Browser, Dec 25, five easy winters at once in background tabs, no errors:

| Slot | Maple bow | Fishing 15 | Bear | Salmon | Werewolf |
|---|---|---|---|---|---|
| 43 | 1h32 | 1h51 | 1h52 | 2h45 | **2h46** |
| 45 | 1h32 | 1h45 | 1h49 | 2h48 | **2h49** |
| 41 | 1h34 | 1h59 | by 2h04 | due 3h41 | stopped by the user at 2h59 |
| 44 | 1h32 | 1h48 | 1h52 | due 4h41 | stopped by the user at 2h59 |
| 42 | 1h32 | about 1h50 | not yet | due 6h41 | stopped by the user at 2h59 |

Both winners ended with 3 of 5 hearts; the werewolf hit neither.

Headless on the new build, seeds 11 to 16, stopped at 240 min:

| Mode | Won | Maple bow | Werewolf (fastest, median, slowest of the won) |
|---|---|---|---|
| easy | 3 of 6 | 1h32 | 1h58, 2h32, 3h29 |
| harsh | 5 of 6 | 1h32 | 1h49, 2h26, 2h56 |

- The 4 others were still waiting for a salmon at 4h. No bot died or stopped with an error.
- Before the update, harsh on seeds 11 to 26 with a 420 min cap: 13 of 16 won, fastest 1h46, median 2h44, slowest 6h32.
- The salmon decides the time: Fishing 15 comes between 1h42 and 2h20, and some winters then have no salmon for hours.
- On easy the first wolf takes 1 or 2 hearts. On harsh the bot waits for the maple bow, and in these 6 winters nothing hit it.

## Files

- `tools/werewolf_bot.js`: the bot, for `/staging/main/`. API as the bear bot: `__bot.start()`, `__bot.start(true, 'harsh')`, `resume()`, `stop()`,
  `status()`, `all()`, `spawn(n)`. It shares the bear bot's save slots (`bearbot.hb.N`), so both can run in different tabs.
- `tools/werewolf_sim.mjs`: the headless sim.
  - Page: `curl -s https://silvadamarga.github.io/kalamees/staging/main/ -o staging.html` (`/staging/` itself is only a redirect now).
  - One winter with its log: `node tools/werewolf_sim.mjs staging.html 2`
  - Many at once: `WERE_SIM_RUNS=8 WERE_SIM_MAX=420 node tools/werewolf_sim.mjs staging.html 11`
  - `WERE_SIM_MODE=harsh` for harsh, `QUIET=1` for the result only.
- The bot was put together from `bear_bot.js` by scripts in the session's scratchpad. The two files above are the result: edit them directly.

## How it plays

1. The bear bot's wood route (`ROUTE`). After the first trip west it strips the willow (cord for the first bow) and digs the compost for worms.
2. The waits for trees go into fishing on the far ice: the kirp with A tapped, and baited lines beside it.
   Holes are left at 9 fish: the next one drilled lets the old one freeze over, so none has to rest for an hour.
3. The first wolf as soon as there are 5 arrows: 1 silver, 8 bones.
4. At home, raw fish hang on the lines over the stove (0.4 s each, cooking takes about 4 s). Only as many are cooked as bones are needed.
5. Woodcutting 20, maple bow, then on to Fishing 15.
6. The radio tells the salmon's next hour. If it is 7 to 170 min away, the bear is shot meanwhile with plain arrows.
   If the salmon comes first, bear and werewolf go in one visit: 4 + 5 of the 10 silver arrows.
7. Salmon before the burrow, back off to about 185 px, shoot while the werewolf howls.

## What changed in the game since the bear bot

- `bear_bot.js` and `bear_sim.mjs` no longer work with today's game: the memory layout moved, the sim lacks the import `js_send_were`,
  the first bow needs a cord, and the bear sleeps until 3 raw fish are laid. They were not changed.
- The layout offsets in the werewolf bot are for save version 48. The clang command that prints them is in the bot, above `R0`.

## What the update of Dec 25 (PR #100, #103) changed for the bot

- The willow stands at 40 in place of a birch, so every later tree index moved down by one (`MAPLE0` is the first maple).
- That birch was 120 xp: with all other wood 72 xp are missing for Woodcutting 20 until the spruces grow back a fourth time at 1h30.
  The last `ROUTE` step takes them on the way to the maples. The maple bow comes at 1h32, it was 1h22.
- The maple bow needs a cord too. The willow gives 6 fibres, enough for both.
- A walks up to the tree or the willow before it starts, so the bot waits for that.
- The compost pile is full only once, then it wants 5 bones or a fish. The bot digs it once.
- The frame state R moved by 4 bytes from offset 84 and by 8 from 104. The save did not change.

## Known problems, next steps

1. The wolf costs 1 to 2 hearts on easy.
2. No way back when the silver runs out: the bot stops with `out of silver`. Fallback: ore from the bear's cave, smelted in the smoke sauna.
   Not seen in any batch so far.
3. The wait for the salmon after Fishing 15.
4. A harsh winter in the browser.
