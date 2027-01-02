#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT HUP INT TERM

HOST_TAG="linux-$(uname -m)"
NDK="$TMP/ndk"
BIN="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/bin"
mkdir -p "$BIN"
cat > "$BIN/aarch64-linux-android28-clang" <<'EOF_CLANG'
#!/bin/sh
exit 0
EOF_CLANG
chmod +x "$BIN/aarch64-linux-android28-clang"

(
    export ANDROID_NDK_ROOT="$NDK"
    export ANDROID_API_LEVEL=28
    export CC=host-cc-sentinel
    export PREFIX=termux-prefix-sentinel
    export LD_LIBRARY_PATH=host-library-path-sentinel
    source "$ROOT/scripts/android/ndk-env.sh"
    test "$ANDROID_CLANG" = "$BIN/aarch64-linux-android28-clang"
    test "$ANDROID_NDK_HOST_TAG" = "$HOST_TAG"
    test "$CC" = host-cc-sentinel
    test "$PREFIX" = termux-prefix-sentinel
    test "$LD_LIBRARY_PATH" = host-library-path-sentinel
)
echo "Android NDK environment profile smoke test passed"
