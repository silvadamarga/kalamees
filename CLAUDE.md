# Kalamees

A small ice fishing game: one portable C core (`src/game.c`) with a browser layer (`web/`) and a Game & Watch layer
(`gw/`). `docs/NOTES.md` is the design and code log; read the part about a system before you change it.

## Test pages go online
A normal build sends to the live server: a new player, their winter and a save backup. This also happens when
`build/index.html` is opened from `file://`. Browser tests on Dec 23 put 37 fake players in the hiscores this way.

- For browser tests run `STAGING=1 ./build_web.sh` and open `build/staging/index.html`. The page counts as staging only
  when its path contains `/staging/`. Otherwise block `*.supabase.co` in the test browser.
- `tools/sim.mjs` and other headless wasm tests that mock the network are safe.

## Build
- `./build_web.sh` builds the game and both wikis, `./build_dev.sh` the tuning dashboard and `build/bot.html` (bots playing the early game, offline; `tools/bot.mjs` in the terminal). Both should build without warnings.
- Generated, don't edit by hand: `src/assets.c` and `src/assets.h` (`art/export.py`), `src/lang_et.inc` (`tools/lang.py`
  from `lang/et.py`). The build scripts run these; commit the result with the change.

## Tests
- `tests/run.sh` (after `./build_web.sh`, about half a minute, nothing goes online): old saves, rules, random play, the built wasm.
  CI runs it on every pull request and before every deploy; a failure stops the deploy.
- `tools/gw_size.sh` (needs `gcc-arm-none-eabi`): does the game still fit the Game & Watch's RAM and flash. CI runs it on every pull request.
- A new field of `Save` needs a line in `tests/fields.h`. After a new `SAVE_VERSION` run `tests/make_save.sh` once and
  commit the save it makes. Never change the saves or values already there: they are what players have.

## Code
- The core uses no malloc, no libc and integer maths only.
- Balance numbers go in `src/tune.h`, one line each.
- New text on screen needs its Estonian in `lang/et.py`.

## Docs change with behaviour
When a rule or number changes, search for the old one and update every place that has it:
- `GUIDE.md`: how to play. Its numbers are typed by hand.
- `docs/NOTES.md`: how it works and why.
- `web/wiki.en.html` and `web/wiki.et.html`: both languages. `{{...}}` numbers fill themselves in from `src/tune.h`, the text doesn't.
- Hints and tips in `src/game.c`, with their Estonian in `lang/et.py`.

## Pull requests
Pull requests go to `main`. The live game is at https://antifire.quest and is published from home; merging to `main` updates only the pages on GitHub (`web/moved.html`, the wiki, staging). The
[staging page](https://silvadamarga.github.io/kalamees/staging/) opens the newest open pull request; the picker top left
changes to another one or to main, and the yellow tag names the one you are playing. The page also shows the pull request's
text, so write it for the people who play it.
