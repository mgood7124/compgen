# CompGen design: definitions first, JSON as serialization

## 1. Authoring formats

Use the format that fits the information:

| Content | Authoring format | Reason |
|---|---|---|
| Project, target selection, API level, tool paths | TOML | Compact configuration with comments |
| Lexical and syntactic grammar | EBNF | Grammar should read as grammar |
| Types, conversions, semantic rules, IR operations, registers, instructions, relocations, ABI and debugger rules | CGDL | Typed declarative domain language |
| Canonical interchange, cache and tool boundaries | JSON | Broad ecosystem support and easy machine processing |

JSON is not the authoring format and should not become a second hand-maintained source of truth.

## 2. Compilation of definitions

```text
TOML + EBNF + CGDL
        |
        v
format-specific parsers
        |
        v
typed declarations + source locations
        |
        v
name resolution / imports / validation
        |
        v
CompGen Definition IR (CDIR)
        |
        +----> deterministic JSON serialization
        |
        v
generic compiler/tool generators
        |
        v
Android AArch64 toolchain artifacts
```

CDIR must be independent of the spelling and syntax of the source definition files. Every node has a stable kind, typed fields, source origin and schema version. References are resolved before generation. Invalid or unsupported constructs fail before code generation.

## 3. Android AArch64 baseline

Initial target contract:

- OS: Android.
- Architecture: AArch64 / ARMv8-A baseline.
- Object format: ELF64 little-endian.
- ABI: AAPCS64 with Android-specific platform constraints.
- Binary: position-independent executable (PIE).
- Minimum API level: configured by the target profile, never inferred.
- Bootstrap: Android NDK LLVM toolchain; pin the NDK revision for reproducible builds.
- Execution: Android ARM64 emulator or physical device.

The NDK is initially a bootstrap dependency, not the compiler's specification. CompGen must own the semantics, lowering, instruction selection and object/relocation model for the supported subset. External tools may temporarily assemble/link generated output while equivalent generated components are developed.

## 4. First language: MiniC

MiniC is a strict, documented subset of C, not a claim of ISO C conformance. The initial grammar is in `specs/android-aarch64/language.ebnf`. Unsupported syntax must be rejected with file/line/column diagnostics.

The first end-to-end test is a freestanding or minimal-runtime `int main(void) { return 7; }` Android executable. The exact startup and process-exit path must be defined by the selected Android runtime profile; do not assume that returning from a C entry point is itself a valid ELF entry sequence.

## 5. Non-optimizing contract

The compiler may perform only transformations required for correct lowering and ABI compliance. It must not perform constant folding, common-subexpression elimination, dead-code elimination, inlining, loop transformations, instruction scheduling or register-allocation heuristics intended to improve performance. A simple deterministic register/stack assignment strategy is acceptable. Semantic evaluation order and observable side effects must be preserved.

## 6. Debugger boundary

Android debugging is not equivalent to Linux host ptrace. The first usable integration should speak the LLDB remote protocol to Android `lldb-server` on a device/emulator. The debugger specification declares register sets, target byte order, breakpoint mechanism, memory access and transport. The debugger core should be host-independent; device transport and OS process-control are target backends.

## 7. JSON serialization contract

The CDIR JSON schema is versioned. Serialization requirements:

- Stable field names and enum spellings.
- Deterministic ordering for arrays whose order is semantically meaningful; sorted keys for maps.
- Explicit integer widths and signedness.
- Explicit target triple/profile and API level.
- No executable code, shell fragments or embedded C snippets in declarative specs.
- Unknown required schema versions fail closed; unknown optional extension fields may be retained.
- Round-trip tests: authoring files -> CDIR -> JSON -> CDIR must preserve semantic equality.

The initial schema draft is `specs/serialization/cdir.schema.json`.
