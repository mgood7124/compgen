# Android and Termux build profiles

This document distinguishes the two Android development paths and records findings from the external ZLangJIT/6502 build scripts.

## Recommended path: native Termux on AArch64

CompGen's primary Android deployment target is native Termux on an AArch64 Android device. CompGen itself runs in the Termux userspace, and generated programs use the installed Termux/Bionic environment.

This path does not require the Android SDK, Java, Gradle, CMake, or Android NDK. It uses Termux Clang, make, Python, pkg-config, json-c, binutils, the system CRT, Bionic libc, the dynamic loader, and installed system libraries.

Install the dependencies in Termux:

```sh
pkg update
pkg install clang make python pkg-config json-c binutils
```

From the repository root:

```sh
bash scripts/android/build-termux.sh
```

The script verifies that it is running in native Termux on AArch64, checks the required tools and json-c metadata, builds the current targets, and runs the complete smoke suite. It enables native link-and-execute checks; the generated sample executables are expected to return status 7.

The script defaults to PROFILE=release. For a debug build:

```sh
PROFILE=debug bash scripts/android/build-termux.sh
```

The Makefile release profile uses -O2 -g0 -pipe; debug uses -O2 -g. Both retain strict C11 warnings and -Werror. This optimizes the CompGen host tools and reduces debug information; it does not enable optimization in generated guest programs. The Android project specification currently has optimizations disabled, and that policy remains unchanged.

Do not source the NDK environment profile before a native Termux build. The native build must continue to use Termux's own PREFIX, compiler, headers, libraries, CRT, and dynamic loader.

## Optional path: Android NDK cross-link smoke test

The repository also contains an older, deliberately narrow Android AArch64 prototype. build/cg-android accepts only a MiniC function of the form int main(void) { return signed_integer_literal; }, emits AArch64 assembly and starter CDIR, and can ask an NDK target Clang wrapper to link the output.

This is separate from the native Termux compiler/assembler/linker path. It checks the Android NDK target ABI and minimum API configuration; it does not make CompGen a general Android cross-compiler.

If an NDK is already installed, set its root and source the profile:

```sh
export ANDROID_NDK_ROOT=/absolute/path/to/android-ndk
export ANDROID_API_LEVEL=28
source scripts/android/ndk-env.sh
```

Then run:

```sh
bash scripts/android/build-ndk.sh
```

The profile selects a host prebuilt directory from the current Linux host architecture and locates the target compiler at:

```text
toolchains/llvm/prebuilt/<host-tag>/bin/aarch64-linux-android<API>-clang
```

API 28 is the current prototype's minimum API. Change it only when the Android target specification and test expectations are changed consistently.

The NDK profile deliberately does not overwrite CC, CXX, PREFIX, LD_LIBRARY_PATH, PYTHONHOME, or Python's executable. The host-side cg-android generator must be compiled with the host compiler; only its generated Android output is passed to the NDK target compiler. The NDK compiler is exposed as ANDROID_CLANG.

### NDK host compatibility

An NDK contains host executables as well as Android target libraries. A standard Linux NDK's host tools may depend on glibc. The fact that the phone CPU is AArch64 does not make a linux-aarch64 NDK executable automatically runnable in Android's Bionic userspace.

- On ordinary Linux, use the matching NDK host tag such as linux-x86_64 or linux-aarch64.
- In Ubuntu/proot on Android, use the Linux NDK host tools from inside that Linux userspace.
- In native Termux, use an NDK distribution specifically packaged or patched for Termux, and verify that its target Clang executes. The profile performs this check and fails with an explanation if it cannot.
- Do not work around an incompatible NDK by globally injecting its Python libraries through LD_LIBRARY_PATH; that can make unrelated Termux tools load incompatible libraries.

Native Termux is the preferred on-device build. The NDK path is optional and isolated.

## Review of ZLangJIT/6502

Inspected files:

- [ndk_profile.sh](https://github.com/ZLangJIT/6502/blob/main/ndk_profile.sh)
- [build_ndk_termux.sh](https://github.com/ZLangJIT/6502/blob/main/build_ndk_termux.sh)
- [build_apk_termux.sh](https://github.com/ZLangJIT/6502/blob/main/build_apk_termux.sh)
- [build.sh](https://github.com/ZLangJIT/6502/blob/main/build.sh)
- [CMakeLists.txt](https://github.com/ZLangJIT/6502/blob/main/CMakeLists.txt)
- [build.yml](https://github.com/ZLangJIT/6502/blob/main/build.yml)

### Reusable ideas

1. Keep the NDK root explicit and derive the LLVM toolchain directory from it.
2. Select the host prebuilt directory instead of hardcoding one host path.
3. Select the Android ABI and API level explicitly.
4. Add NDK tools to PATH only for the NDK build.
5. Keep native Termux and NDK/CMake modes separate.
6. Fail early when required toolchain components are missing.

The new scripts in scripts/android implement these ideas for CompGen's Makefile and current Android prototype.

### What should not be copied

The external ndk_profile.sh installs/upgrades a large package set, downloads an NDK, SDK and JDK, exports SDK/CMake paths, and overrides Python and library environment variables. Most of that is unnecessary for CompGen's current Makefile build.

- SDK, build-tools, platform-tools, CMake and Java are not needed to compile the current CLI tools.
- It sets PREFIX to the NDK sysroot. That is wrong for native Termux, where PREFIX must identify the installed Termux environment.
- It globally changes LD_LIBRARY_PATH and PYTHONHOME to NDK-bundled Python paths. That can interfere with host and Termux tools and is not required here.
- It downloads a particular repackaged NDK. CompGen accepts an existing NDK path instead of silently downloading or pinning a third-party toolchain.
- build_ndk_termux.sh is a CMake build using android.toolchain.cmake; CompGen currently uses Make and does not need that CMake flow.
- build_apk_termux.sh is a Gradle/APK packaging workflow. It changes version files and downloads a signing keystore. That workflow is unrelated to building CompGen's native command-line compiler and must not run as part of this project.
- The external build.sh detection logic is a useful reminder to distinguish native Termux from other Android shells, but CompGen's explicit profiles are safer than broad Android-shell heuristics.

## Build and test boundaries

| Environment | What it proves |
|---|---|
| Ubuntu host build | Host compiler portability and host-side generator tests |
| Linux-host NDK build | The prototype can emit and link an Android AArch64 executable for the selected API |
| Ubuntu/proot on Android | Linux-host tools work inside that proot; not proof of native Termux ABI compatibility |
| Native Termux build and execution | The tools build and run against the actual Termux/Bionic userspace |

A successful Linux-host NDK link is not proof that a binary uses the correct Termux runtime. A native Termux build does not need the NDK.

## Current limitations

- The Android NDK prototype is not a complete source compiler; it supports only a return-literal MiniC example.
- The native Termux compiler still supports a very small source subset.
- The native assembler and ELF object writer support only the documented AArch64 subset.
- Final native Termux executable linking still delegates to the installed Termux compiler driver; the generated general-purpose linker is incomplete.
- The NDK profile has been added but must be exercised with a compatible installed NDK to establish an actual cross-link result.
- Device-specific build and execution results must be recorded separately from CI and Ubuntu/proot results.
