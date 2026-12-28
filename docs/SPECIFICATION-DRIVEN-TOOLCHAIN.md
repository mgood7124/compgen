# Specification-driven toolchain architecture

## Objective

Move target-, language-, object-format-, and tool-specific knowledge out of handwritten C branches and into validated specifications. The generator/runtime remains executable code: it supplies generic parsing, validation, interpretation, code-emission, and operating-system integration algorithms. Generated tables and code specialize those algorithms for a selected target.

The initial native target remains Android AArch64 inside Termux, using installed Termux headers, CRT, Bionic, loader, and system libraries; it is not an NDK cross compiler. A separate architecture-neutral VM is the first end-to-end generated execution target; Z80 follows as the first physical CPU target.

## Intended data flow

```text
Authoring specifications
  target + ABI + ISA + grammar + types + ELF + relocations
  assembler syntax + linker policy + archives + debug information
                 |
                 v
       specification front end
   parse -> validate -> normalize -> canonical IR
                 |
                 v
        generators / interpreters
  lexer+parser tables | semantic rules | ABI lowering
  instruction selection | assembler tables | ELF layouts
  relocation evaluators | linker policy | debugger metadata
                 |
                 v
       generated toolchain components
 compiler | assembler | object writer | linker | ar | nm | debugger
                 |
                 v
       native Termux system integration
```

## Generation contract

1. Specifications are the source of truth for supported target facts, grammar productions, instruction encodings, register classes, ABI rules, ELF layouts, relocation formulas, assembler syntax, linker policy, and debug metadata.
2. Generators validate specifications and produce deterministic output. Generated files are build artifacts and are never edited by hand.
3. Generated code calls generic runtime algorithms. Algorithms should not contain target-specific instruction numbers, relocation masks, section layouts, register assignments, or grammar alternatives when those can be represented by the specification language.
4. Every generated component has a reproducibility test and at least one behavioural test.
5. Unsupported specification constructs fail generation explicitly; they must not silently fall back to host defaults.
6. System interfaces (Termux libc, CRT, dynamic loader, installed libraries) are discovered and consumed, never reimplemented or bundled.

## Current implementation status

- AArch64 instruction encoding macros are generated from isa.cgdl.
- ELF64/AArch64 constants, ABI size assertions, and relocation descriptors are generated from elf64.toml.
- cg-ld-reloc consumes the generated relocation descriptor table for the currently implemented S+A-P PC-relative relocation algorithm.
- CGVM v1 is described in `specs/vm/stack8.toml`; `tools/gen-vm.py` validates it and generates opcode/operation metadata consumed by the generic interpreter in `src/vm.c`. Its first instruction set includes constants, integer arithmetic, stack/local operations, equality, relative branches, and halt. `tests/vm-smoke.sh` covers arithmetic, locals, and malformed programs.
- VM scope is intentionally small: no compiler/assembler, function calls/frames, bytecode container header, checksum, or execution fuel limit yet. The operation dispatch algorithm remains generic handwritten C; opcode numbers, operand widths, and operation selection come from the specification. This is not fully generated executable semantics.
- The AArch64 compiler parser, assembler grammar and instruction selection, ELF object construction, object merger, most linker policy, and debugger remain handwritten or incomplete.
- The current ELF generator supports ELF64 little-endian layouts and the two currently declared relocation records. It is not yet a general ELF specification compiler or a complete linker.

## Migration sequence

### 1. VM execution target (current)\nEstablish the canonical machine-independent instruction model, generated opcode metadata, bytecode semantics, interpreter validation, and behavioural tests. Next add a VM assembler and a small compiler that emit bytecode.\n\n### 2. Z80 target\nAdd a Z80 machine description, register/flag model, instruction encoding and decoding, assembler syntax, relocations, and emulator-backed tests. Keep Z80 object/container format independent of ELF.\n\n### 3. Canonical specification IR
Define a versioned, typed canonical representation with source locations, imports, target profiles, validation diagnostics, and deterministic serialization. Make TOML, EBNF, and CGDL front ends produce the same IR.

### 4. Object formats and linking
Describe ELF header fields, section types/flags, symbol bindings/types, string tables, REL/RELA records, alignment, extended numbering, and validation constraints. Generate a shared ELF access/writer layer used by the compiler, assembler, merger, and linker.


Describe relocation expressions, instruction masks, bit slices, scaling, signedness, overflow policy, and supported symbol/section relationships. Implement a generic expression evaluator and bit-field patcher; add AArch64 relocation records as data rather than C switch cases.

### 5. Assembler and compiler
Specify lexical rules, directives, operand types, instruction forms, aliases, fixups, and diagnostics. Generate parser tables and instruction descriptors; retain only generic tokenization, expression evaluation, and encoding algorithms in the runtime.


Specify input/output object models, section placement, symbol resolution, binding/visibility rules, archive semantics, dynamic linking metadata, and output ELF layout. Generate policy tables and use generic graph/layout/relocation algorithms. Keep system library and CRT discovery as a target adapter driven by target configuration.


Generate lexer/parser tables from grammar, semantic checks from type/operator rules, ABI lowering from ABI descriptions, and instruction selection from machine descriptions. Introduce a typed canonical IR shared by compiler and tools.

### 6. Debugger and utilities
Generate register maps, unwind/debug register mappings, breakpoint encodings, and object metadata readers from the same target/ELF/ISA specifications. Add archiver and symbol utilities on the shared object model.

## Non-goals

- Do not generate or ship a replacement libc, CRT, dynamic loader, or system libraries.
- Do not require the Android NDK for the native Termux target.
- Do not claim full specification coverage while a handwritten path still defines behaviour independently.