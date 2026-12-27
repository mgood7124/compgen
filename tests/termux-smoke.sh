#!/bin/sh
set -eux
mkdir -p build
build/cg-termux --source examples/android-aarch64/hello.c --assembly build/termux-smoke.S --object build/termux-smoke.o --cdir build/termux-smoke.json
grep -q 'movz w0' build/termux-smoke.S
readelf -h build/termux-smoke.o | grep -q 'REL (Relocatable file)'
readelf -h build/termux-smoke.o | grep -q 'AArch64'
readelf -s build/termux-smoke.o | grep -q ' main'
readelf -S build/termux-smoke.o | grep -q '.text'
printf 'int main(void) { return 305419896; }\n' > build/termux-wide.c
build/cg-termux --source build/termux-wide.c --assembly build/termux-wide.S --object build/termux-wide.o
grep -q 'movk w0' build/termux-wide.S
readelf -s build/termux-wide.o | grep -q ' main'
grep -Eq '"architecture"[[:space:]]*:[[:space:]]*"aarch64"' build/termux-smoke.json
if [ "${TERMUX_NATIVE_LINK_TEST:-0}" = 1 ] && [ "$(uname -m)" = aarch64 ] && [ -n "${PREFIX:-}" ] && command -v clang >/dev/null 2>&1; then
  build/cg-termux --source examples/android-aarch64/hello.c --assembly build/termux-link.S --link --output build/termux-smoke
  test -x build/termux-smoke
  readelf -h build/termux-smoke >/dev/null 2>&1
fi
echo "Termux driver smoke tests passed"
