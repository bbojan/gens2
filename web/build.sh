#!/usr/bin/env bash
# Builds the GENS 2 browser version into web/dist/.
# Needs Emscripten (emcc) on PATH. Serve web/dist/ with any static web server.
set -euo pipefail
cd "$(dirname "$0")"
ROOT=..
OUT=dist
mkdir -p "$OUT"

emcc src/*.c -O3 -flto -msimd128 -std=gnu11 -Wall -Wno-misleading-indentation \
  -o "$OUT/gens.js" \
  -sENVIRONMENT=web \
  -sALLOW_MEMORY_GROWTH=1 \
  -sINITIAL_MEMORY=64MB \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,FS,UTF8ToString \
  -sINVOKE_RUN=0 \
  --preload-file "$ROOT/Maps/World.ASE@/Maps/World.ASE" \
  --preload-file "$ROOT/Textures@/Textures" \
  -lm

cp shell/index.html shell/main.js "$OUT/"

# Map chooser: World.ASE (the default) is packed into gens.data above; every
# other map in Maps/ is copied to dist/maps/ and fetched only when chosen.
rm -rf "$OUT/maps"
mkdir -p "$OUT/maps"
{
  echo '['
  echo '  {"name": "World (default)", "id": "World", "path": "/Maps/World.ASE"}'
  find "$ROOT/Maps" -iname '*.ase' ! -path '*/.svn/*' | LC_ALL=C sort | while read -r f; do
    base=$(basename "$f"); id="${base%.*}"
    [ "$f" -ef "$ROOT/Maps/World.ASE" ] && continue
    cp "$f" "$OUT/maps/$base"
    echo "  ,{\"name\": \"Test map: $id\", \"id\": \"$id\", \"url\": \"maps/$base\", \"path\": \"/Maps/extra/$base\"}"
  done
  echo ']'
} > "$OUT/maps/maps.json"
# the slide deck, served at <site>/presentation/
rm -rf "$OUT/presentation"
cp -R presentation "$OUT/presentation"
echo "Built $OUT/ ($(du -sh "$OUT" | cut -f1))"
