#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"

if [[ "${PREFIX:-}" != "/data/data/com.termux/files/usr" ]]; then
    echo "error: this script must run in native Termux (PREFIX is not the Termux prefix)" >&2
    echo "Do not run it inside Ubuntu/proot; use the Linux host build there." >&2
    exit 2
fi
if [[ "$(uname -m)" != "aarch64" ]]; then
    echo "error: this profile currently targets Termux AArch64; found $(uname -m)" >&2
    exit 2
fi

for tool in clang make python3 pkg-config readelf; do
    command -v "$tool" >/dev/null 2>&1 || {
        echo "error: missing '$tool'; install Termux packages clang make python binutils pkg-config json-c" >&2
        exit 2
    }
done
pkg-config --exists json-c || {
    echo "error: json-c development files not found; run: pkg install json-c" >&2
    exit 2
}

cd "$ROOT"
PROFILE="${PROFILE:-release}"
HOST_CC="${HOST_CC:-${CC:-clang}}"
echo "Building CompGen natively for Termux AArch64"
echo "  PREFIX=$PREFIX"
echo "  compiler=$HOST_CC"
echo "  profile=$PROFILE"
make clean
make PROFILE="$PROFILE" CC="$HOST_CC"
TERMUX_NATIVE_LINK_TEST=1 make PROFILE="$PROFILE" CC="$HOST_CC" test
echo "Native Termux build and tests completed."
