#!/bin/sh
set -eu
mkdir -p build
build/cg-termux --source examples/android-aarch64/hello.c --assembly build/termux-smoke.S --cdir build/termux-smoke.json
grep -q 'movz w0' build/termux-smoke.S
grep -q '"architecture": "aarch64"' build/termux-smoke.json
if command -v clang >/dev/null 2>&1; then
  build/cg-termux --source examples/android-aarch64/hello.c --assembly build/termux-link.S --link --output build/termux-smoke
  test -x build/termux-smoke
  readelf -h build/termux-smoke >/dev/null 2>&1
fi
echo "Termux driver smoke tests passed"
