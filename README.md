# Kalamees

A pixel-art winter survival game about ice fishing, made for the Nintendo Game & Watch (through
[retro-go](https://github.com/sylverb/game-and-watch-retro-go)) and the browser.

You live in a dugout bunker between a forest and a frozen lake. Chop wood to keep the stove lit, fish
through the ice to keep yourself fed, and dig out new rooms as the winter goes on. The game runs on the
real clock: lines bite, potatoes grow and the stove burns down while the game is off.

**[Play it in the browser](https://antifire.quest/)** (works on phones too, and installs
as an app on Android).

![The bunker at night](docs/home.png) ![Jigging for perch on the lake](docs/lake.png)

## Features

- Woodcutting, fishing and cooking skills up to level 33
- Nine kinds of fish on the lake and the river, caught by jigging or with baited lines
- A bunker that grows room by room: workshop, fish cellar, woodshed, smoke sauna, still, radio room and a
  lower floor
- Crafting at the workbench: rod, sled, bow and arrows, skis
- Hunting in the woods, and a cave bear boss in the dark forest
- Weather forecasts and news on the radio, plus online records for the biggest fish and longest winters
- Normal, harsh and hardcore winters (hardcore: one life)
- English and Estonian

How the game's systems fit together, with the numbers behind them: **[GUIDE.md](GUIDE.md)**.
The cold day by day, weather, temperatures and balance: **[docs/WINTER.md](docs/WINTER.md)**.
Players get it on the wiki page, in **[Estonian](https://antifire.quest/wiki.html)** and **[English](https://antifire.quest/wiki-en.html)**, linked under the game.

## Controls

| Game & Watch | Keyboard | What it does |
|---|---|---|
| D-pad left / right | Arrows or A / D | Walk (tap twice to keep walking) |
| D-pad up / down | Arrows or W / S | Set a line, jig, climb ladders |
| A | X, K or Space | Act: chop, drill, cook, dig (tap twice to work faster) |
| B | Z or J | Stop, hold to shoot the bow, at home: what this room is for |
| TIME | T | Open the pack |
| GAME | G or Enter | Menu |

## Building

The browser build needs `clang` with the wasm32 target, `wasm-ld`, and Python 3 with numpy and Pillow.
No Emscripten.

```sh
./build_web.sh        # build/index.html, a single self-contained page
./build_dev.sh        # build/dev.html, the tuning dashboard, and build/bot.html, bots playing the early game side by side
```

The game is published at https://antifire.quest. The old address on GitHub Pages hands a winter over to it (`web/moved.html`).

For the Game & Watch, patch the game into a retro-go checkout and build it as usual:

```sh
python3 gw/patch_retro_go.py ~/game-and-watch-retro-go
cd ~/game-and-watch-retro-go && make -j4 GNW_TARGET=zelda EXTFLASH_SIZE_MB=4
```

A headless test runs the game with scripted buttons and a fake clock and writes screenshots:

```sh
node tools/sim.mjs build/kalamees.wasm script.json outdir && python3 tools/topng.py outdir
```

The tests load a save from every old version, play at random with the sanitizers on, and run the built game:

```sh
./build_web.sh && tests/run.sh
```

## How it's built

One game core in portable C (no malloc, no libc, integer maths only) with a thin platform layer for each
target. Art is drawn by Python scripts, then packed into an 8-bit palette with RLE sprites and LZSS
pictures, so the whole game stays small.

```
src/        game core: game.c (rules, UI, drawing), gfx.c, tune.h (all balance numbers), assets.c (generated)
web/        browser layer (WebAssembly) and the page
gw/         Game & Watch layer for retro-go
art/        art scripts, source PNGs and the asset exporter
lang/       Estonian translations
dev/        tuning dashboard
tools/      build helpers and the headless test
docs/       developer notes and screenshots
```

Detailed design and code notes for every system, the save format, the Game & Watch memory budget and the
online records backend are in **[docs/NOTES.md](docs/NOTES.md)**.
