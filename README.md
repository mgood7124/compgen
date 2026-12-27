# CompGen

CompGen is a specification-driven compiler and native toolchain generator. Authored inputs are definition/specification files; JSON is the serialization and interchange format for canonical CompGen Definition IR (CDIR), not the preferred authoring language.

## First target: Android AArch64

The first implementation target is Android on AArch64 (ARM64), using the Android NDK for bootstrap assembly/linking while CompGen grows its own generated toolchain components. Target details are explicit: Android ELF, AAPCS64, Android API level, linker/runtime requirements and debugger transport.

The first compiler executable, `build/cg-android`, is a host-built C11 program. It accepts the initial MiniC vertical slice:

```c
int main(void) {
    return 7;
}
```

It parses this exact function shape, emits AArch64 assembly, and can optionally invoke the Android NDK's target clang driver to link a PIE executable. It rejects unsupported syntax. It does not yet implement a general C parser, CDIR lowering, or a self-hosted assembler/linker.

### Build and host-side tests

Requirements: C11 compiler and GNU make. The legacy Linux bootstrap additionally requires json-c.

```sh
make
make test
```

### Emit Android AArch64 assembly

```sh
build/cg-android --source examples/android-aarch64/hello.c --assembly build/hello.S
```

### Link with Android NDK

Set `ANDROID_CLANG` to the NDK target clang wrapper for your host, for example `.../toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android28-clang`:

```sh
build/cg-android --source examples/android-aarch64/hello.c \
  --assembly build/hello.S --link --clang "$ANDROID_CLANG" \
  --output build/hello-android
```

Run on an ARM64 device/emulator with `adb push`, `adb shell chmod +x`, and `adb shell` execution. An Android linker/runtime environment and matching API level are required.

## Authoring formats and architecture

- TOML: project and target configuration.
- EBNF: language grammar.
- CGDL: typed semantic, IR, ISA, ABI and debugger declarations.
- JSON: deterministic, versioned CDIR serialization and interchange only.

See [docs/design.md](docs/design.md), [ROADMAP.md](ROADMAP.md), and `specs/android-aarch64/`.

## Current limitations

- The Android compiler currently supports only `int main(void) { return integer-literal; }`.
- The current code generator emits direct AArch64 assembly for that subset; the instruction description file is not yet driving emission.
- Linking is delegated to the NDK clang driver and its linker/runtime.
- Android debugger integration is specified but not implemented; the existing `cgdb` remains a Linux ptrace prototype.
- TOML, EBNF and CGDL parsing and CDIR serialization are next implementation stages.
- No optimization passes are implemented.
