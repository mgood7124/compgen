# Specification-driven toolchain architecture

## Objective

Move target-, language-, object-model-, container-format-, and tool-specific knowledge out of handwritten C branches and into validated specifications. The generator/runtime supplies generic parsing, validation, interpretation, code-emission, object manipulation, and operating-system integration algorithms. Generated tables and code specialize those algorithms for a selected target.

The initial native target remains Android AArch64 inside Termux, using installed Termux headers, CRT, Bionic, loader, and system libraries; it is not an NDK cross compiler. The architecture-neutral VM is the first generated execution target; Z80 follows as the first physical CPU target. Hosted, freestanding and bare-metal execution are separate target environments; bare-metal profiles describe hardware memory, reset/startup, stack, vectors and peripherals explicitly.

## Three independent layers

1. **Machine/target model:** instruction set, registers, memory, ABI, calling convention and execution semantics.
2. **Canonical object model (CGOM):** sections, symbols, imports, exports, relocations and metadata. This is independent of both the machine and the file container.
3. **Container/object format:** serialization of the canonical object model for a platform or runtime. ELF, PE/COFF, Mach-O, PSP formats, GBA ROM layouts and CGVM bytecode containers are separate format definitions/adapters.

A target selects a machine model, object model and container format independently. ELF is not a required intermediate representation and is not required for VM, Z80, PSP, GBA, Windows, macOS or custom targets. A platform may have several output formats; one machine may also use multiple containers. Format adapters translate to/from CGOM rather than leaking container-specific fields into compiler IR.

For example, native Termux selects AArch64 + CGOM + ELF64. The VM selects CGVM stack8 + CGOM + CGVM container. Future profiles may select Z80 + CGOM + raw binary, Intel HEX or another specified container; Windows may select PE/COFF; macOS may select Mach-O; PSP/GBA select their respective executable/ROM layouts. These are independent future profiles, not claims that those formats are implemented today.

## Intended data flow

```
Authoring specifications
  language + machine + ABI + object model + container format
                    |
                    v
          specification front ends
       parse -> validate -> normalize -> IR
                    |
          +---------+---------+
          |                   |
          v                   v
   machine generators    format adapters
   ISA/ABI/codegen       encode/decode CGOM
          |                   |
          +---------+---------+
                    v
           canonical object model
                    |
          assembler / linker / tools
                    |
            selected platform runtime
```

## Generation contract

1. Specifications are the source of truth for grammar, types, instruction encodings, register classes, ABI rules, object model, container layouts, relocation formulas, assembler syntax, linker policy and debug metadata.
2. Generators validate specifications and produce deterministic output. Generated files are build artifacts and are never edited by hand.
3. Generic runtime algorithms must not contain target-specific opcodes, relocation masks, section layouts, register assignments or grammar alternatives when these can be represented in specifications.
4. Every generated component has reproducibility and behavioural tests.
5. Unsupported constructs fail explicitly; they must not silently fall back to host defaults.
6. System interfaces (Termux libc, CRT, dynamic loader and installed libraries) are discovered and consumed, never reimplemented or bundled.

## Current implementation status

- AArch64 instruction encoding macros are generated from isa.cgdl.
- ELF64/AArch64 constants and relocation descriptors are generated from elf64.toml; the current AArch64 relocation linker consumes this metadata.
- CGOM v1 is defined in `specs/object-model.toml` as a logical, container-independent object contract. It is a schema contract at this stage; existing ELF object writer/merger have not yet been migrated to consume it.
- CGVM v1 is defined in `specs/vm/stack8.toml`. The VM generator emits opcode metadata and container constants. The interpreter consumes the generated opcode table and validates container header, version, flags, code length and entry point. The container uses a 16-byte little-endian header followed by bytecode; it is not ELF.
- VM instructions include constants, integer arithmetic, stack/local operations, equality, relative branches and halt. The interpreter remains generic handwritten C dispatching generated operation identifiers; executable semantics are not themselves generated.
- A first VM assembler in `tools/asm-vm.py` consumes the VM TOML instruction table, resolves labels and relative branches, and emits CGVM containers. Its supported source surface is intentionally small: instructions, labels and `.entry`. Smoke tests cover assembly, branch fixups, invalid mnemonics and execution.
- Execution-environment contracts now distinguish hosted, freestanding and bare-metal profiles. `tools/validate-target.py` checks environment selection and referenced object/container specifications; bare-metal profiles additionally require explicit memory map, startup definition, entry point and stack. Interrupt vectors, peripherals, device registers, boot protocol and debug transport are optional target-described data. No board addresses or reset vectors are guessed.
- The VM still has no compiler, functions/call frames, dynamic imports, fuel limit or debug metadata.
- The AArch64 compiler parser, assembler grammar/instruction selection, ELF object construction, object merger, most linker policy and debugger remain handwritten or incomplete.

## Migration sequence

### 1. VM execution target (current)

Add a small compiler that emits CGVM containers. Extend VM semantics through the specification and generated dispatch table, with fuel-limited execution and validation before execution. Add deterministic encoding/decoding tests.

### 2. Bare-metal profile and Z80 target

Add a validator for concrete bare-metal profiles and reusable memory-map/startup contracts, then a Z80 machine description, register/flag model, instruction encoding and decoding, assembler syntax and emulator-backed tests. Keep its output container independent of ELF. Follow with concrete microcontroller/board profiles only when their hardware manuals and exact memory maps are available.

### 3. Canonical specification IR

Define a versioned, typed canonical representation with source locations, imports, target profiles, validation diagnostics and deterministic serialization. Make TOML, EBNF and CGDL front ends produce the same IR.

### 4. Object formats and linking

Migrate ELF readers/writers and the object merger to CGOM. Add independent PE/COFF, Mach-O, PSP and GBA format specifications/adapters when those targets are implemented. Describe relocation expressions, bit slices, scaling, signedness, overflow and symbol/section constraints declaratively.

### 5. Assembler and compiler

Specify lexical rules, directives, operand types, instruction forms, aliases, fixups and diagnostics. Generate parser tables and instruction descriptors. Generate lexer/parser tables, semantic checks, ABI lowering and instruction selection from shared machine/language specifications.

### 6. Debugger and utilities

Generate register maps, unwind/debug register mappings, breakpoint encodings and object metadata readers. Build archiver and symbol utilities on CGOM.

## Non-goals

- Do not generate or ship a replacement libc, CRT, dynamic loader or system libraries.
- Do not require the Android NDK for the native Termux target.
- Do not claim full specification coverage while handwritten paths still define behaviour independently.
