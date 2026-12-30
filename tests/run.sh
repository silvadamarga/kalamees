#!/bin/sh
# All tests: old saves, single rules, a player who presses anything, the page's save and the built game in the
# simulator. Needs clang, python3 and node, and build/kalamees.wasm from ./build_web.sh. Nothing goes online.
#   PLAY=20000 tests/run.sh     random frames per game (3000 without it)
set -e
cd "$(dirname "$0")/.."
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
python3 tests/fields.py missing src/game.c
python3 tests/fields.py have src/game.c "$TMP/have.h"
build() { clang -g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=all $2 \
  -DHAVE_H="\"$TMP/have.h\"" -o "$TMP/$1" "tests/$1.c" "$TMP/gfx.o" "$TMP/assets.o"; }
if [ ! -f build/kalamees.wasm ]; then echo "no build/kalamees.wasm: run ./build_web.sh first" >&2; exit 1; fi
# a damaged save's numbers may be anything; that they overflow does no harm, reading past a list does
for f in gfx assets; do clang -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -c -o "$TMP/$f.o" src/$f.c; done
build save_test -fno-sanitize=signed-integer-overflow,shift & A=$!
build play_test & B=$!
build rules_test & C=$!
wait $A; wait $B; wait $C

# side by side: one player for every core but one, 8 at most
N=$(($(nproc) - 1)); [ $N -ge 1 ] || N=1; [ $N -le 8 ] || N=8
PIDS=
"$TMP/save_test" > "$TMP/1" 2>&1 & PIDS="$PIDS $!"
node tests/wasm_test.mjs > "$TMP/2" 2>&1 & PIDS="$PIDS $!"
"$TMP/rules_test" > "$TMP/4" 2>&1 & PIDS="$PIDS $!"
node tests/page_test.mjs > "$TMP/5" 2>&1 & PIDS="$PIDS $!"
i=0
while [ $i -lt $N ]; do
  "$TMP/play_test" "${PLAY:-3000}" 0 $i $N > "$TMP/3.$i" 2>&1 & PIDS="$PIDS $!"
  i=$((i + 1))
done
BAD=0
for p in $PIDS; do wait "$p" || BAD=1; done
cat "$TMP/1" "$TMP/2" "$TMP/4" "$TMP/5" "$TMP"/3.*
[ $BAD = 0 ] && echo "all tests passed" || echo "TESTS FAILED"
exit $BAD
