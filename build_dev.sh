#!/bin/sh
# Build the test dashboard: build/dev.wasm (core with -DKALAMEES_DEV) for dev/index.html,
# and build/dev.html, one self-contained file. Run tools/dev_server.py to use it with
# live rebuilds and "apply to tune.h"; build/dev.html also works on its own.
set -e
cd "$(dirname "$0")"
# wasm-ld: from lld; ROCm ships one too
command -v wasm-ld >/dev/null 2>&1 || { [ -x /opt/rocm/lib/llvm/bin/wasm-ld ] && PATH="$PATH:/opt/rocm/lib/llvm/bin"; }
mkdir -p build
[ "$1" = "--no-art" ] || python3 art/export.py
python3 tools/lang.py
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -Wno-unused-parameter \
  -DKALAMEES_DEV \
  -Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -Wl,-z,stack-size=65536 -Wl,--initial-memory=2097152 \
  -o build/dev.wasm src/game.c src/gfx.c src/assets.c web/platform_web.c
python3 tools/inline_html.py dev/index.html build/dev.wasm build/dev.html
python3 tools/inline_html.py dev/bot.html build/dev.wasm build/bot.html   # the bot that plays the early game
ls -l build/dev.wasm build/dev.html build/bot.html
