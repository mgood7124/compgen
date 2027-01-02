#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd -- "$SCRIPT_DIR/../.." && pwd)"
# shellcheck source=scripts/android/ndk-env.sh
source "$SCRIPT_DIR/ndk-env.sh"

HOST_CC="${HOST_CC:-${CC:-clang}}"
command -v "$HOST_CC" >/dev/null 2>&1 || {
    echo "error: host compiler '$HOST_CC' is unavailable" >&2
    exit 2
}

echo "Building the host-side cg-android generator with $HOST_CC"
echo "Cross-linking its generated AArch64 output for Android API $ANDROID_API_LEVEL"
make -C "$ROOT" clean
make -C "$ROOT" PROFILE="${PROFILE:-release}" CC="$HOST_CC" build/cg-android
make -C "$ROOT" PROFILE="${PROFILE:-release}" CC="$HOST_CC" \
    ANDROID_CLANG="$ANDROID_CLANG" test-android
