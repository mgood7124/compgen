# CompGen design: definitions first, JSON as serialization

## 1. Authoring formats

| Content | Authoring format | Reason |
|---|---|---|
| Project, target selection, system paths and tool bootstrap | TOML | Compact configuration with comments |
| Lexical and syntactic grammar | EBNF | Grammar should read as grammar |
| Types, conversions, semantic rules, IR operations, registers, instructions, relocations, ELF, ABI, linker and debugger rules | CGDL | Typed declarative domain language |
| Canonical interchange, cache and tool boundaries | JSON | Broad ecosystem support and easy machine processing |

JSON is serialization, not a second hand-maintained source of truth.

## 2. Definition compilation

```text
TOML + EBNF + CGDL
        -> format parsers
        -> typed declarations + source locations
        -> name resolution / imports / validation
        -> CompGen Definition IR (CDIR)
        -> deterministic JSON serialization
        -> generic compiler and tool generators
        -> native Termux toolchain
```

CDIR is independent of source definition syntax. Nodes have stable kinds, typed fields, source origins and schema versions. References are resolved before generation.

## 3. Primary target: Termux AArch64

- Execution environment: Termux userspace on Android AArch64.
- Architecture: AArch64 / ARMv8-A baseline, little endian.
- Object format: ELF64.
- ABI: the AArch64 Linux userspace ABI as provided by the installed Termux environment.
- Output: native Termux executables and shared objects.
- Build host: the same Termux environment; no cross compilation is implied.
- System interface: use installed Termux headers, CRT/startup objects, libc, dynamic loader and shared libraries.

Do not use Android NDK sysroots, NDK clang wrappers, Android API-level targeting or NDK linker paths for this target. Do not generate libc, a dynamic loader, or a replacement system runtime. The generated linker must understand the platform's ELF interpreter and dynamic-linking conventions and consume installed system objects and libraries. Resolve paths through environment/configuration (for example `PREFIX`, `CC`, `CFLAGS`, `LDFLAGS`, and pkg-config), not a hardcoded Termux prefix.

## 4. Generated toolchain versus system dependencies

CompGen's intended generated outputs include:
- compiler front end, typed IR and deterministic non-optimizing code generator;
- assembler and ELF relocatable-object writer;
- linker and relocation/symbol resolution for the supported ELF subset;
- archive, symbol and object-inspection tools;
- debugger and target/process-control backend.

These are generated from declarative definitions. During bootstrap, installed Termux tools may be used to compile CompGen itself and to validate generated artifacts. They are not the final implementation of CompGen's generated assembler/linker/debugger. The generated linker still links against existing system libraries; generating a linker does not mean generating libc.

A staged bootstrap is expected: build the generator with the installed C compiler, generate the first tool versions, then use generated tools to rebuild themselves where practical. The bootstrap must be documented and reproducible.

## 5. First language: MiniC

MiniC is a documented subset of C, not a claim of ISO C conformance. Unsupported syntax must be rejected with file/line/column diagnostics. The first useful subset should include scalar declarations, expressions, function definitions/calls, return, conditionals, loops, pointers and arrays in staged increments.

## 6. Non-optimizing contract

Only transformations required for correct lowering and ABI compliance are allowed. No constant folding, common-subexpression elimination, dead-code elimination, inlining, loop transformations, instruction scheduling or performance-driven register allocation. A simple deterministic register/stack assignment strategy is acceptable. Preserve observable side effects and specified evaluation order.

## 7. Native debugger

The debugger is for processes running in the Termux environment. Its core should be generated from target register, breakpoint, memory and unwind definitions. Use the OS process-control interfaces available to Termux, subject to Android kernel, SELinux and ptrace restrictions. LLDB may be used as a reference/compatibility oracle during development, but the generated debugger is the intended deliverable, not an LLDB wrapper.

## 8. JSON serialization

CDIR JSON must have stable field names and enum spellings, explicit integer widths/signedness, target profile identity, deterministic ordering and a schema version. Round-trip tests must prove authoring files -> CDIR -> JSON -> CDIR semantic equality. Unknown required schema versions fail closed.
