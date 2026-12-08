#!/bin/sh
# Build the noui WASM component-rendering demo.
# Requires Zig 0.14+ (tested with 0.17). No libc / Emscripten runtime needed.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DOCS=$(dirname "$HERE")
OUT="$DOCS/static/wasm/noui-demo.wasm"

zig cc \
  -target wasm32-freestanding \
  -nostdlib \
  -O2 \
  -Wl,--no-entry \
  -Wl,--export-memory \
  -o "$OUT" \
  "$HERE/noui-demo.c"

echo "built $OUT ($(wc -c < "$OUT") bytes)"
