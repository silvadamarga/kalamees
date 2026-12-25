#!/bin/bash
# The staging pages: tools/staging.sh OUT builds every open pull request of this repo (no forks) into OUT/pr-N/ and
# the checked-out commit into OUT/main/. OUT/index.html goes to the newest one, OUT/builds.json is the picker's list
# (web/staging_pick.js), with the text of each. A pull request is built as it would be merged into the checked-out
# commit, so it has the newest cheats too; one with conflicts is built from its branch alone and says so. Needs gh and
# the full git history. A pull request that doesn't build is marked in the list and stops nothing else.
set -euo pipefail
mkdir -p "$1"
OUT=$(cd "$1" && pwd)
cd "$(dirname "$0")/.."
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

build() {   # commit, folder, page title
  local src=$TMP/$2 to=$OUT/$2
  mkdir -p "$src" "$to"
  git archive "$1" | tar -x -C "$src"
  (cd "$src" && STAGING=1 ./build_web.sh)
  if [ -f "$src/build/wiki.html" ]; then cp "$src"/build/wiki*.html "$to/"; fi   # a branch from before the wiki has none
  cp "$src/build/sw.js" "$src"/build/icon-*.png "$to/"
  # one installed app for all of staging: /staging/ stays when a pull request closes
  sed -e "s|<title>[^<]*</title>|<title>$3</title>|" -e 's|href="manifest.webmanifest"|href="../manifest.webmanifest"|' \
    -e 's|^</body>|<script src="../pick.js"></script>\n</body>|' "$src/build/index.html" > "$TMP/$2.html"
  # each pull request its own save: two of them can give the same new SAVE_VERSION different fields. main keeps staging.
  if [ "$2" != main ]; then
    sed -i "s|STAGING ? 'staging\.'|STAGING ? 'staging.$2.'|" "$TMP/$2.html"
    grep -qF "'staging.$2.'" "$TMP/$2.html"
  fi
  grep -qF 'src="../pick.js"' "$TMP/$2.html"
  mv "$TMP/$2.html" "$to/index.html"
}

# html: GitHub renders the text and cleans it
gh api -H 'Accept: application/vnd.github.html+json' "repos/{owner}/{repo}/pulls?state=open&sort=updated&direction=desc&per_page=30" \
  --jq '[.[] | select(.head.repo.full_name == .base.repo.full_name) | {num: .number, sha: .head.sha, dir: "pr-\(.number)", title, url: .html_url, html: (.body_html // "")}]' > "$TMP/prs.json"

# one fetch for all: several at once trip over each other in CI's shallow clone
mapfile -t refs < <(jq -r '.[] | "refs/pull/\(.num)/head"' "$TMP/prs.json")
if [ ${#refs[@]} -gt 0 ]; then git fetch -q origin "${refs[@]}"; fi

declare -A pid
(build HEAD main "Kalamees staging: same as live") > "$TMP/main.log" 2>&1 & pid[main]=$!
conflict='[]'
while read -r num sha; do
  if tree=$(git merge-tree --write-tree HEAD "$sha"); then sha=$tree; else conflict=$(jq -c --arg d "pr-$num" '. + [$d]' <<< "$conflict"); fi
  while [ "$(jobs -rp | wc -l)" -ge "$(nproc)" ]; do sleep 0.2; done
  (build "$sha" "pr-$num" "Kalamees staging: PR #$num") > "$TMP/pr-$num.log" 2>&1 & pid[pr-$num]=$!
done < <(jq -r '.[] | "\(.num) \(.sha)"' "$TMP/prs.json")

ok='[]'
for d in "${!pid[@]}"; do
  if wait "${pid[$d]}"; then ok=$(jq -c --arg d "$d" '. + [$d]' <<< "$ok"); echo "staging: $d"
  else rm -rf "${OUT:?}/$d"; echo "::warning::staging: $d did not build"; cat "$TMP/$d.log"; fi
done
jq -e 'index("main")' <<< "$ok" > /dev/null   # main not building is a real failure

jq --argjson ok "$ok" --argjson conflict "$conflict" '[.[] | del(.sha)] + [{num: 0, dir: "main", title: "main"}]
  | map(.dir as $d | . + {ok: ($ok | index($d) != null), conflict: ($conflict | index($d) != null)})' "$TMP/prs.json" > "$OUT/builds.json"
cp web/staging.html "$OUT/index.html"
cp web/staging_pick.js "$OUT/pick.js"
cp "$OUT/main/sw.js" "$OUT"/main/icon-*.png "$OUT/"   # sw.js: a page still open from before the folders reloads into them
sed 's|"name": "Kalamees"|"name": "Kalamees staging"|; s|"short_name": "Kalamees"|"short_name": "Staging"|' web/manifest.webmanifest > "$OUT/manifest.webmanifest"
