#!/usr/bin/env bash
# Source this file to expose an installed Android NDK toolchain to CompGen.
# It deliberately does not overwrite CC, PREFIX, LD_LIBRARY_PATH, or Python.

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
    echo "usage: source scripts/android/ndk-env.sh" >&2
    exit 2
fi

_ndk_root="${ANDROID_NDK_ROOT:-${ANDROID_NDK_HOME:-${ANDROID_NDK:-}}}"
if [[ -z "$_ndk_root" ]]; then
    echo "error: set ANDROID_NDK_ROOT (or ANDROID_NDK_HOME) to an installed NDK directory" >&2
    return 2
fi
_ndk_root="$(cd -- "$_ndk_root" 2>/dev/null && pwd)" || {
    echo "error: Android NDK directory does not exist: $_ndk_root" >&2
    return 2
}

_ndk_host="${ANDROID_NDK_HOST_TAG:-}"
if [[ -z "$_ndk_host" ]]; then
    case "$(uname -s)-$(uname -m)" in
        Linux-x86_64)  _ndk_host=linux-x86_64 ;;
        Linux-aarch64) _ndk_host=linux-aarch64 ;;
        *)
            echo "error: unsupported NDK host $(uname -s)-$(uname -m); set ANDROID_NDK_HOST_TAG explicitly" >&2
            return 2
            ;;
    esac
fi

_ndk_api="${ANDROID_API_LEVEL:-28}"
if [[ ! "$_ndk_api" =~ ^[0-9]+$ ]]; then
    echo "error: ANDROID_API_LEVEL must be an integer" >&2
    return 2
fi

_ndk_bin="$_ndk_root/toolchains/llvm/prebuilt/$_ndk_host/bin"
_ndk_clang="$_ndk_bin/aarch64-linux-android${_ndk_api}-clang"
if [[ ! -x "$_ndk_clang" ]]; then
    echo "error: Android target clang not found or not executable: $_ndk_clang" >&2
    echo "Check the NDK host tag and the installed NDK package." >&2
    return 2
fi
if ! "$_ndk_clang" --version >/dev/null 2>&1; then
    echo "error: NDK clang exists but cannot execute in this environment: $_ndk_clang" >&2
    echo "A standard Linux NDK may require glibc; native Termux needs a Termux-compatible NDK build." >&2
    return 2
fi

export ANDROID_NDK_ROOT="$_ndk_root"
export ANDROID_NDK_HOME="$_ndk_root"
export ANDROID_NDK="$_ndk_root"
export ANDROID_NDK_HOST_TAG="$_ndk_host"
export ANDROID_API_LEVEL="$_ndk_api"
export ANDROID_LLVM_BIN="$_ndk_bin"
export ANDROID_SYSROOT="$_ndk_root/toolchains/llvm/prebuilt/$_ndk_host/sysroot"
export ANDROID_CLANG="$_ndk_clang"
export ANDROID_CLANGXX="$_ndk_bin/aarch64-linux-android${_ndk_api}-clang++"
export PATH="$_ndk_bin:$PATH"

unset _ndk_root _ndk_host _ndk_api _ndk_bin _ndk_clang
echo "Android NDK profile: API $ANDROID_API_LEVEL, host $ANDROID_NDK_HOST_TAG"
echo "ANDROID_CLANG=$ANDROID_CLANG"
