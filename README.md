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

## Android build profiles

For a native Termux AArch64 build, install the Termux dependencies and run:

```sh
pkg install clang make python pkg-config json-c binutils
bash scripts/android/build-termux.sh
```

An optional, isolated NDK cross-link smoke test is available through scripts/android/ndk-env.sh and scripts/android/build-ndk.sh. It does not replace the native Termux build. See [docs/ANDROID-BUILDING.md](docs/ANDROID-BUILDING.md) for NDK host compatibility, environment isolation, and the review of the external Termux/NDK scripts.

## Definition formats

- TOML: project and target configuration.
- EBNF: language grammar.
- CGDL: typed semantic, IR, ISA, ABI, object, linker and debugger declarations.
- JSON: deterministic, versioned CDIR serialization and interchange.

See the [master project reference](docs/MASTER-PROJECT-REFERENCE.md) for the complete intended feature set and architecture, [docs/design.md](docs/design.md) for earlier design notes, [ROADMAP.md](ROADMAP.md) for implementation milestones, and `specs/termux-aarch64/` for the current target definitions.

## Non-optimizing policy

Only transformations required for correct lowering and ABI compliance are allowed. No constant folding, dead-code elimination, common-subexpression elimination, inlining, loop transformations, instruction scheduling or performance-driven register allocation.


## Native Termux bootstrap driver

A first native Termux driver is available as `build/cg-termux`. It builds on the device with the Termux host compiler and uses `$CC` (default `clang`) for the **bootstrap link step**, so the system compiler driver supplies Termux CRT objects, Bionic and dynamic-loader details. It does not invoke or require the NDK.

```sh
pkg install clang make pkg-config json-c binutils
make
build/cg-termux --source examples/android-aarch64/hello.c \
  --assembly build/hello.S --cdir build/hello.cdir.json
build/cg-termux --source examples/android-aarch64/hello.c \
  --assembly build/hello-link.S --link --output build/hello
```

Pass additional linker arguments as repeated `--link-arg` options, for example:

```sh
build/cg-termux --source examples/android-aarch64/hello.c \
  --assembly build/hello.S --link --output build/hello \
  --link-arg -lm
```

The driver now writes a native ELF64 little-endian AArch64 relocatable object (`ET_REL`) directly, including `.text`, `.symtab`, `.strtab` and `.shstrtab`; it does not call an external assembler for the compiler-generated subset. The same executable exposes an initial native assembler mode (`--assemble FILE --object FILE`) for the `MOVZ W0`, `MOVK W0, LSL #16` and `RET` instruction subset. The instruction bit encodings are now authored in `specs/termux-aarch64/isa.cgdl`; `tools/gen-a64-encodings.py` validates the restricted encoding expressions and generates C macros as a build dependency. The assembler and compiler object writer consume those generated macros, rather than duplicating instruction constants in C. This assembler parses the emitted A64 syntax and writes an ELF object without invoking a host assembler. It currently supports the MOVZ/MOVK/RET subset plus `bl symbol` references. Local labels, including forward references, are resolved directly into the branch instruction with AArch64 range/alignment checks; genuinely external symbols are emitted as ELF64 `SHT_RELA` entries using `R_AARCH64_CALL26` and undefined global symbols. Directives are currently accepted only as ignorable assembly structure; general AArch64 syntax, relocation families and expression evaluation are not implemented. The compiler still accepts only the return-literal MiniC example, and final executable linking is temporarily delegated to the Termux compiler driver. The generated static/dynamic linker remains future work. The system C library and installed shared libraries remain external platform dependencies and are linked, not reimplemented. Run `make test-termux` for the host-side smoke test. Device execution and integration have not yet been verified here.


### Linking generated ELF objects

On a native Termux AArch64 installation, one or more generated relocatable objects can be linked into a normal PIE executable:

```sh
build/cg-termux --link-objects \
  --input-object build/termux-smoke.o \
  --output build/termux-object-link \
  --link-arg -lm
```

This mode accepts multiple `--input-object` arguments. It uses the Termux compiler driver as the platform-linker interface so the installed Termux CRT objects, Bionic libc, dynamic loader and shared libraries are selected by the native environment. It does not yet implement ELF symbol resolution or relocation processing itself; the standalone generated static/dynamic linker remains a separate roadmap item. The native object-link smoke test is enabled on an actual Termux AArch64 device.


### Standalone AArch64 relocation pass

The bootstrap build now also produces `build/cg-ld-reloc`. It validates an ELF64 little-endian AArch64 relocatable object and applies same-section, locally-resolved `R_AARCH64_CALL26` relocations in-place in a copied object. Undefined calls remain represented as relocation entries for the eventual system or generated final linker. The pass checks instruction opcode, alignment and the signed 26-bit branch range; unsupported relocation forms are rejected rather than silently misprocessed.

```sh
build/cg-ld-reloc input.o relocated.o
```

A separate `build/cg-ld-merge` utility accepts `--merge OUTPUT.o INPUT.o...`, merges the supported executable `.text` sections, builds a global symbol table, rejects duplicate global definitions, resolves cross-object `R_AARCH64_CALL26` references and retains genuinely undefined external calls as relocations. It emits a merged ELF64 AArch64 `ET_REL` object, which can then be passed to the native Termux compiler driver for final PIE linking. Example: `build/cg-ld-merge --merge build/combined.o build/first.o build/second.o`. The current merger deliberately supports this narrow single-executable-section object subset; it is not yet a general ELF linker and does not merge data, BSS, archives, COMDAT, TLS, or arbitrary relocation types.

## Kilo CLI development

Persistent Kilo CLI project rules are provided in `.kilocode/rules/`, with repository-wide agent guidance in `AGENTS.md`. See [docs/KILO.md](docs/KILO.md) for Termux setup, branch selection, build/test commands, and the recommended Kilo workflow.

## VM prototype

This is a small, native C executable implementing CompGen's own stack bytecode
format; it is not a JVM and does not run Java bytecode. The VM accepts CGVM v1
containers. The source generator in `cg-vm/` compiles the documented MiniC
subset into bytecode that `build/cg-vm` can execute:

```sh
python3 cg-vm/generate.py examples/vm/control.mc build/control.cgvm
build/cg-vm build/control.cgvm
```

It supports a single `int main()`, scalar integer locals, assignments, return,
nested blocks, `if`/`else`, `while`, integer expressions, unary minus, `+`, `-`,
`*`, `/`, and `==`. Functions/calls, pointers, arrays and general C syntax are
not supported by this toy VM target.

Continue development on `spec-driven-toolchain`.
