#!/usr/bin/env bash
# Renders the presentation screenshots with a native build of the engine.
# Needs a C compiler and cwebp. Output: web/presentation/img/*.webp
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$(cd .. && pwd)"
TMP="$(mktemp -d)"
OUT=presentation/img
mkdir -p "$OUT"

cc -O2 -DGENS_DATA_ROOT="\"$ROOT\"" -DGENS_LOG_FILE="\"$TMP/Gens2.log\"" -Isrc src/*.c tools/shot.c -lm -o "$TMP/shot"
sed "s#^shot \(.*\)#shot $TMP/\1.bmp#" tools/shots.txt | "$TMP/shot"

# The "before" picture of the back-face bug fixed during the port:
# the same engine with the test inverted.
sed 's/    return c > 0;/    return !(c > 0);/' src/render.c > "$TMP/render_bug.c"
mkdir -p "$TMP/bug"; cp src/*.c src/*.h "$TMP/bug/"; cp "$TMP/render_bug.c" "$TMP/bug/render.c"
cc -O2 -DGENS_DATA_ROOT="\"$ROOT\"" -DGENS_LOG_FILE="\"$TMP/Gens2.log\"" -Isrc "$TMP"/bug/*.c tools/shot.c -lm -o "$TMP/shot_bug"
printf 'mode 3\nreset\ntick 2\nshot %s/bug_backface.bmp\n' "$TMP" | "$TMP/shot_bug"

for f in "$TMP"/*.bmp; do
  n="$(basename "$f" .bmp)"
  sips -s format png "$f" --out "$TMP/$n.png" >/dev/null
  cwebp -quiet -q 82 "$TMP/$n.png" -o "$OUT/$n.webp"
done
rm -rf "$TMP"
ls "$OUT" | wc -l
