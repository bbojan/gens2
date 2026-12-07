#!/usr/bin/env bash
# Builds the GENS 2 browser version into web/dist/.
# Needs Emscripten (emcc) on PATH. Serve web/dist/ with any static web server.
set -euo pipefail
cd "$(dirname "$0")"
ROOT=..
OUT=dist
mkdir -p "$OUT"

emcc src/*.c -O3 -flto -std=gnu11 -Wall -Wno-misleading-indentation \
  -o "$OUT/gens.js" \
  -sENVIRONMENT=web \
  -sALLOW_MEMORY_GROWTH=1 \
  -sINITIAL_MEMORY=64MB \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8 \
  -sINVOKE_RUN=0 \
  --preload-file "$ROOT/Maps/World.ASE@/Maps/World.ASE" \
  --preload-file "$ROOT/Textures@/Textures" \
  -lm

cp shell/index.html shell/main.js "$OUT/"
# the slide deck, served at <site>/presentation/
rm -rf "$OUT/presentation"
cp -R presentation "$OUT/presentation"
echo "Built $OUT/ ($(du -sh "$OUT" | cut -f1))"
