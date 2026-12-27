# CompGen

CompGen is a specification-driven compiler and native toolchain generator. Authored inputs are definition/specification files; JSON is the serialization and interchange format for canonical CompGen Definition IR (CDIR), not the preferred authoring language.

## First target: Android AArch64

The first target is Android on AArch64 (ARM64). The host-built C11 executable `build/cg-android` implements the first MiniC compiler slice:

```c
int main(void) {
    return 7;
}
```

It parses this exact function form, emits AArch64 assembly, and optionally serializes a JSON CDIR record. With an Android NDK target clang wrapper it can also link a PIE executable.

### Build and test

Requirements: C11 compiler, GNU make and json-c development headers/library.

```sh
make
make test
```

### Emit assembly and JSON CDIR

```sh
build/cg-android --source examples/android-aarch64/hello.c \
  --assembly build/hello.S --cdir build/hello.cdir.json
```

### Link with Android NDK

Set `ANDROID_CLANG` to the NDK target clang wrapper, for example `.../toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android28-clang`:

```sh
build/cg-android --source examples/android-aarch64/hello.c \
  --assembly build/hello.S --link --clang "$ANDROID_CLANG" \
  --output build/hello-android
```

The resulting executable must be run on a compatible Android ARM64 device/emulator. This repository change has not yet been verified on an Android device.

## Definition formats

- TOML: project and target configuration.
- EBNF: language grammar.
- CGDL: typed semantic, IR, ISA, ABI and debugger declarations.
- JSON: deterministic, versioned CDIR serialization and interchange.

See [docs/design.md](docs/design.md), [ROADMAP.md](ROADMAP.md), and `specs/android-aarch64/`.

## Scope and limitations

The current compiler accepts only `int main(void) { return signed-integer-literal; }`. It emits direct AArch64 assembly; ISA/ABI definitions do not yet drive code generation. Linking is delegated to NDK clang and its linker/runtime. The JSON CDIR output is an initial serialized function record, not yet the output of a general definition front end or complete typed IR.

TOML, EBNF and CGDL parsers, a general C-subset parser, a generated assembler/linker, DWARF, and Android LLDB remote debugging remain future work. No optimization passes are implemented. The earlier Linux x86-64 `compgen` and `cgdb` remain separate legacy prototypes.
