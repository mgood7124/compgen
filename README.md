# CompGen

CompGen is a specification-driven compiler and native toolchain generator. Authored inputs are definition/specification files; JSON is the serialization and interchange format for canonical CompGen Definition IR (CDIR), not the preferred authoring language.

## Primary target: native Termux AArch64

The primary deployment target is **Termux running natively on an AArch64 Android device**. CompGen and the generated tools run in the Termux userspace and produce native Termux ELF executables. This is not a cross compiler and does not require the Android NDK.

The generated compiler must use the platform's existing C environment:
- Termux system headers and startup objects;
- the system C library and dynamic loader;
- other libraries installed in Termux;
- the Termux filesystem prefix and package metadata.

CompGen must not generate or bundle a replacement libc, startup runtime, dynamic loader, or copies of system libraries. The generated linker resolves the normal Termux library search paths and links against installed system libraries. A program may request libraries with conventional `-I`, `-L`, `-l`, `-D` and `-U` options; `pkg-config` metadata should be supported as a discovery interface.

## Toolchain generation contract

The long-term output is a native toolchain, not just a compiler wrapper around Clang:
- compiler front end and deterministic, non-optimizing lowering;
- AArch64 assembler and ELF object writer;
- static/dynamic linker for the supported ELF and relocation subset;
- archive, symbol and inspection utilities;
- native debugger with process, thread, register, memory, breakpoint and stepping support;
- target descriptions, ABI rules, object formats, relocations and debugger capabilities generated from specifications.

The generated linker may consume the platform's system startup objects and shared libraries. It must not replace the system C library. Tool bootstrap stages may temporarily use Termux-provided development tools, but those are bootstrap dependencies, not the generated implementation. The goal is to build and run the generated tools in Termux without NDK components.

## Current implementation status

The repository contains an earlier Android/NDK proof of concept, not yet the native Termux toolchain described above. Its `build/cg-android` program accepts only:

```c
int main(void) {
    return 7;
}
```

It emits a tiny AArch64 assembly function and an initial JSON CDIR record. Its optional link mode expects an NDK clang wrapper. **That prototype is not the Termux implementation and must not be treated as satisfying the target contract.** The Termux target definition and design are being established separately.

## Definition formats

- TOML: project and target configuration.
- EBNF: language grammar.
- CGDL: typed semantic, IR, ISA, ABI, object, linker and debugger declarations.
- JSON: deterministic, versioned CDIR serialization and interchange.

See [docs/design.md](docs/design.md), [ROADMAP.md](ROADMAP.md), and `specs/termux-aarch64/`.

## Non-optimizing policy

Only transformations required for correct lowering and ABI compliance are allowed. No constant folding, dead-code elimination, common-subexpression elimination, inlining, loop transformations, instruction scheduling or performance-driven register allocation.
