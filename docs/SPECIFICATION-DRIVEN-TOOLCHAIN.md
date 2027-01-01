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
- CGVM v1 is CompGen's small, custom stack-bytecode format, not Java bytecode or a JVM. The native C interpreter is built as the `cg-vm` executable. The format is defined in `specs/vm/stack8.toml`; the VM generator emits opcode metadata and container constants. The interpreter consumes the generated opcode table and validates container header, version, flags, code length and entry point. The container uses a 16-byte little-endian header; it is not ELF.
- VM instructions include constants, integer arithmetic, stack/local operations, equality, relative branches and halt. Their effects are ordered semantic-primitive programs in `specs/vm/stack8.toml`, interpreted against the separately specified semantic machine; `tools/gen-vm.py` validates and emits the flattened program plus instruction-to-program mappings. `src/vm.c` interprets these generic primitives instead of switching on VM instruction IDs. Primitive implementations remain handwritten generic runtime operations and must not depend on VM opcode identities.
- VM semantic names are aliases declared in `[[semantic]]` entries and lower through the separately versioned `specs/vm/semantic-machine.toml` contract. That machine specification defines operation IDs, operator IDs, operand widths, control-flow classification, and RPN expression programs for binary operators. `tools/gen-vm.py` validates and emits operation/operator enums, semantic records and operator-program records. `src/vm.c` evaluates those programs through a generic RPN expression engine; it no longer switches on binary operator IDs to implement add/subtract/multiply/divide/equality. A regression test changes the specification's `add` program to subtraction, rebuilds the same runtime, and verifies that the existing bytecode produces the changed result. The expression engine's primitive vocabulary remains generic handwritten runtime capability; extending that vocabulary still requires a runtime extension, but changing an expression or operator mapping does not require editing generator/runtime source.
- `specs/vm/assembler.toml` describes assembly syntax, operand encodings, fixups and the container header. `tools/gen-vm-assembler.py` validates it against the VM instruction set and emits a deterministic JSON assembler description; `tools/asm-vm.py` is a generic parser/assembler engine that consumes that description. The engine is handwritten and supports this declared assembly grammar only; it is not itself generated parser code.
- Execution-environment contracts now distinguish hosted, freestanding and bare-metal profiles. `tools/validate-target.py` checks environment selection and referenced object/container specifications; bare-metal profiles additionally require explicit memory map, startup definition, entry point and stack. Interrupt vectors, peripherals, device registers, boot protocol and debug transport are optional target-described data. No board addresses or reset vectors are guessed.
- The `cg-vm/` generator compiles the documented single-function MiniC subset to CGVM v1 bytecode using the target VM and assembler specifications. It supports integer locals, assignments, return, blocks, `if`/`else`, `while`, integer expressions, unary minus, `+`, `-`, `*`, `/`, and `==`. It rejects unsupported syntax with source locations, checks local and operand-stack limits, and emits containers directly consumable by `build/cg-vm`. Functions/calls, pointers, arrays, dynamic imports and debug metadata remain unsupported. The frontend/parser and generic assembler engine remain handwritten prototypes.
- The VM has a specification-defined instruction fuel budget (`instruction_limit`) enforced by the generic execution loop. It still has no functions/call frames, dynamic imports or debug metadata.
- The AArch64 compiler parser, assembler grammar/instruction selection, ELF object construction, object merger, most linker policy and debugger remain handwritten or incomplete.

## Migration sequence

### 1. VM execution target (current)

Extend the `cg-vm/` compiler language through its grammar and semantics, adding only features supported by the VM target or first extending that target's bytecode/runtime contract. Continue extending VM semantics through the specification and generated dispatch table, with fuel-limited execution and validation before execution. Add deterministic encoding/decoding tests.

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


## Hard boundary: generated implementations, not metadata-driven handwritten tools

A component is **not generated** merely because a handwritten implementation reads constants, tables, opcode IDs, relocation descriptors, or layouts from a specification. The specification must describe the component's behaviour, and generation must produce the executable implementation (or a declarative program consumed by a genuinely generic interpreter).

### Allowed responsibilities

- **Generator/orchestrator:** discover selected specifications, resolve imports/dependencies, validate and normalize them, select generic generation backends, invoke those backends, and write deterministic artifacts. It must not contain assembler, linker, compiler, object-format, ABI, or target execution policy.
- **Generic runtime primitives:** reusable algorithms whose behaviour is independent of any selected target or tool. Examples include bounded byte readers/writers, expression evaluators, graph traversal, interval allocation, generic parsing machinery, and interpreters for explicitly specified semantic instruction sets.
- **Specifications:** all policy and behaviour: grammar productions, semantic actions, instruction effects, encoding fields, relocation expressions, symbol binding/resolution rules, section ordering/alignment, layout constraints, diagnostics, command interfaces, and serialization layouts.
- **Generated artifacts:** specialized executable code, tables, or declarative programs derived from the complete specification. Generated artifacts must be reproducible and tested against the specification.

### Prohibited shortcuts

1. A handwritten linker that reads generated ELF constants is still a handwritten linker.
2. A handwritten assembler that reads generated opcode tables is still a handwritten assembler if its parsing, directives, operand rules, fixups, or instruction selection are hardcoded.
3. A VM interpreter switch that maps instruction IDs to handwritten instruction semantics is not generated execution semantics. The specification must provide semantic programs and the runtime may only interpret generic semantic primitives.
4. A format writer with hardcoded section indexes, field offsets, record ordering, or relocation cases is not generated from a format specification.
5. A generator may not silently substitute a built-in default when a specification omits required behaviour.
6. A component must not be marked complete while any behaviourally significant path remains handwritten outside the generic runtime boundary.

### Required component lifecycle

For each component, maintain the chain:

`specification -> validated canonical component IR -> generator backend -> generated implementation -> conformance tests`.

The generator backend itself must be reusable and policy-free. If a behaviour cannot be expressed in the specification language, extend that language or add a generic semantic primitive; do not add a target-specific branch to the generator or runtime.

### Migration order and acceptance gates

1. **VM semantics first:** replace instruction-ID semantic dispatch with specification-authored semantic programs, interpreted by a target-neutral semantic VM. The instruction table defines operand decoding and stack effects; semantic programs define actual effects. Add a fuel limit and validate instruction boundaries/branch destinations before execution.
2. **VM assembler:** move lexical syntax, labels, directives, operand types, fixup kinds and diagnostics into assembler specifications. The assembler engine is a generic parser/relaxation/fixup engine, not a VM-specific Python assembler.
3. **Canonical object model:** make object readers/writers consume CGOM rather than directly constructing format-specific structures.
4. **Linker:** define a generic link-plan IR and specify symbol precedence, section grouping/order/alignment, address-space rules, archive extraction, relocation application and unresolved-symbol policy. Generate the linker implementation from this contract. Remove the handwritten `reloc-link.c` and `reloc-merge.c` implementations only after equivalent generated tools pass conformance tests.
5. **Container adapters:** generate ELF and raw-binary serialization/deserialization from format schemas. No ELF-specific code may leak into the generic linker or CGOM.
6. **Z80:** define instruction semantics, encodings, assembler syntax, ABI (where applicable), memory model and output layout entirely in specifications; reuse the same generic engines as the VM.

### Current compliance status

The current VM, AArch64 assembler/compiler and ELF linker are transitional prototypes, **not fully generated implementations**. `src/vm.c` interprets generic semantic operation records, but its primitive vocabulary and algorithms remain handwritten. The VM assembler's syntax and encodings are declarative and generated into a JSON description, while the generic parsing and byte-emission engine in `tools/asm-vm.py` remains handwritten. The MiniC-to-VM frontend is also a limited handwritten prototype. `src/reloc-link.c` and `src/reloc-merge.c` remain handwritten ELF/AArch64 linkers, and the AArch64 compiler contains hardcoded parsing/lowering/object construction. Do not describe those components as fully generated until their behavior is specified and their generation lifecycle is complete.
