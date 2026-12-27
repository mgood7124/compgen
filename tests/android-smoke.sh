#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
"$ROOT/build/cg-android" --source "$ROOT/examples/android-aarch64/hello.c" --assembly "$TMP/hello.S" --cdir "$TMP/hello.json"
grep -q 'movz w0, #7' "$TMP/hello.S"
grep -q '^    ret$' "$TMP/hello.S"
grep -q '"schema_version": 1' "$TMP/hello.json"
grep -q '"architecture": "aarch64"' "$TMP/hello.json"
if "$ROOT/build/cg-android" --source "$ROOT/examples/hello.mc" --assembly "$TMP/bad.S" 2>/dev/null; then
    echo "unsupported source was accepted" >&2
    exit 1
fi
echo "Android AArch64 host-side smoke tests passed"
