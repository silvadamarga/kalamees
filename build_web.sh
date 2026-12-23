#!/bin/sh
# Build the browser version: build/kalamees.wasm and a single-file build/index.html.
# Needs clang with the wasm32 target and wasm-ld (lld). No Emscripten required.
set -e
cd "$(dirname "$0")"
# wasm-ld: from lld; ROCm ships one too
command -v wasm-ld >/dev/null 2>&1 || { [ -x /opt/rocm/lib/llvm/bin/wasm-ld ] && PATH="$PATH:/opt/rocm/lib/llvm/bin"; }
mkdir -p build
# The staging page has cheats: the dev hooks are built in. The Pages workflow builds the PR in a folder named stg.
DEV=
case "${STAGING:-0}:$PWD" in 1:*|*/stg) DEV=-DKALAMEES_DEV; echo "staging build, with cheats" ;; esac
python3 art/export.py
python3 tools/lang.py
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -Wno-unused-parameter $DEV \
  -Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -Wl,-z,stack-size=65536 -Wl,--initial-memory=2097152 \
  -o build/kalamees.wasm src/game.c src/gfx.c src/assets.c web/platform_web.c
python3 tools/inline_html.py web/shell.html build/kalamees.wasm build/index.html web/sw.js build/sw.js
python3 tools/wiki.py build   # the wiki linked under the game, Estonian and English
cp web/manifest.webmanifest web/icon-192.png web/icon-512.png build/   # Android install (fullscreen landscape app)
if [ "${STAGING:-0}" = 1 ]; then mkdir -p build/staging; cp build/index.html build/wiki*.html build/manifest.webmanifest build/sw.js build/icon-*.png build/staging/; fi
ls -l build
