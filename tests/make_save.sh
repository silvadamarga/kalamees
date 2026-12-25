#!/bin/sh
# Makes the test save of a SAVE_VERSION: tests/saves/vN.sav, and its line in tests/saves/fields.txt (what is in it).
#   tests/make_save.sh            with src/ as it is now: do this once after a new SAVE_VERSION
#   tests/make_save.sh COMMIT     with the game.c of an old commit
# It won't write over a save that is there: that one is what players have. Delete it first if you mean it.
set -e
cd "$(dirname "$0")/.."
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
SRC=$PWD/src
if [ -n "$1" ]; then git archive "$1" src | tar -x -C "$TMP"; SRC=$TMP/src; fi
V=$(sed -n 's/^#define SAVE_VERSION \([0-9]*\).*/\1/p' "$SRC/game.c")
OUT=tests/saves/v$V.sav
if [ -e "$OUT" ]; then echo "$OUT is there already" >&2; exit 1; fi
python3 tests/fields.py have "$SRC/game.c" "$TMP/have.h"
clang -w -no-pie -Wl,--unresolved-symbols=ignore-all -Itests -DGAME_C="\"$SRC/game.c\"" -DHAVE_H="\"$TMP/have.h\"" -o "$TMP/make" tests/make_save.c
"$TMP/make" "$TMP/save" > "$TMP/fields"
mv "$TMP/save" "$OUT"
touch tests/saves/fields.txt
{ grep -v "^v$V " tests/saves/fields.txt || true; echo "v$V$(cat "$TMP/fields")"; } | sort -V > "$TMP/all"
mv "$TMP/all" tests/saves/fields.txt
echo "$OUT"
