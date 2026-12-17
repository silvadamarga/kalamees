# Kalamees source

One game core in portable C, two thin platform layers.

```
src/platform.h     the platform API (buttons, ms clock, unix clock, present, save/load, tone)
src/game.c         the whole game: rules, timers, skills, UI, drawing
src/gfx.c/.h       320x240 frame of palette indices, sprite/text drawing
src/assets.c/.h    GENERATED art + font (python3 art/export.py)
art/png/           source pictures (from kalamees-art scripts and the design canvas)
art/scripts/       Python (numpy/Pillow) scripts that drew the pictures
art/export.py      PNG -> 4-bit, RLE sprites, LZSS for world/starved screens
web/               browser layer (WebAssembly via plain clang) + page shell
gw/platform_gw.c   Game & Watch layer: sketch, not built yet
tools/             inline_html.py (single-file page), sim.mjs + topng.py (headless test)
build_web.sh       builds build/index.html
```

Rules the core follows so the port stays easy: no malloc, no libc, integer maths only,
fixed-size state, one save struct (~490 bytes). Time: one game minute = 60 s of the
device clock; everything keeps running while the game is off and fast-forwards on start.
Fishing (Silver's check-in pace): set lines are timed in real seconds, perch 20 min, pike 40 min at level 1
(-4% per level). Jigging: DOWN at an empty hole, stay there, a perch in ~2 min; any button or moving stops it
(not saved). All pace numbers are together under "pace" at the top of src/game.c.
A hole gives 8 fish, then is fished out for 1 h. Cooked perch = 1 h of food (pike 80 points, burnt 15 min).
Trees give 3 logs: spruce (WC 1) 10-20 s, 30 min heat; pine (WC 10) 10-20 s, 45 min; birch (WC 15) ~30 s, 1 h.
World is 2636 px: deep woods (0-640) | the picture (640-1996) | far ice (1996-2636, faster bites, bigger fish).
The picture is world_v6.png: world_v5 with the bunker widened by 76 px (art/widen_bunker.py) for the workbench.
The new areas reuse mirrored strips of the world picture, so they add no art bytes.
Bunker, left to right: stove, ladder, bed, workbench. A at the bed = sleep: food drains at 75%
(also while the game is off), any button wakes you. Sleep animation: art/sleep.py -> sleep.png.
Crafting: workbench at the right end of the bunker, the angler hammers for 2.4 s. Bones come from cooking (perch 1, pike 2).
Rod (bites -10%/tier), sled (+5 logs/tier), stove (logs +25% heat/tier), lures (bigger fish, pike -10%/tier).
Tier 1 needs spruce, tier 2 pine, tier 3 birch; Crafting level 1/3/6.

Size today: art 94.5 KB compressed, whole wasm 160 KB. World picture in RAM: 163 KB (678x240 bytes).
Test build with resources: add -DKALAMEES_TEST to the clang line (20 of each log, 40 bones).

Build the browser version: `./build_web.sh` (needs clang with wasm32 + wasm-ld, python3 with numpy and Pillow).
Headless check: `node tools/sim.mjs build/kalamees.wasm script.json outdir && python3 tools/topng.py outdir`.

Keys in the browser: arrows/WASD move, X/K = A, Z/J = B, T = TIME, G = GAME (twice = new winter),
F = fast time (60x) on/off, H = skip 1 h, N = skip 8 h, P = pause time.

Save format: Save in src/game.c is append-only. Add new fields at the end, bump SAVE_VERSION and give
them defaults in migrate(); saves from SAVE_OLDEST (5) upward load and upgrade. A save newer than the
build, or older than SAVE_OLDEST, starts a new winter.
First-run hints: one-time tips (S.tips bits), kept across winters; saves from before v6 skip them.
Death screen: days survived, best winter, catches, this winter's biggest perch and pike (* = biggest ever)
and the all-time biggest. Browser testing tools are hidden: hold B + TIME for 2 s to show or hide them.
