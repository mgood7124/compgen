# Complete Toolchain Generation: Project Scope and Acceptance Contract

**Status:** Normative project requirement  
**Applies to:** The compiler generator, its specification languages, generic runtime, generation backends, generated tools, tests, and documentation.

This document records the project's central purpose. It is deliberately broader than the current implementation. The fact that a component is not implemented yet does not make it out of scope.

## 1. What “compiler generator” means in this project

A compiler generator must be capable of generating **every component a compiler and its surrounding toolchain will generally want to use**. It must not be limited to generating only a subsection, such as a parser, front end, instruction selector, or machine-code emitter.

A tool that generates only one or a few compiler stages may be useful, but calling it a complete compiler/toolchain generator is misleading unless it can also generate the other required components.

The goal here is a specification-driven system in which sufficiently complete specifications can describe and generate the complete toolchain: components that construct, execute, inspect, debug, link, package, test, and maintain software and machine-code artifacts.

This is a project-wide requirement, not an optional future extension or a documentation aspiration.

## 2. Complete scope

The generator's intended scope includes, but is not limited to, all of the following.

### 2.1 Languages and language implementations
- Lexers, tokenizers, scanners, and lexical modes.
- Grammars, parsers, parser tables, and parser runtimes.
- Concrete and abstract syntax trees, node schemas, visitors, and serialization.
- Name binding, scopes, symbol tables, imports, and module systems.
- Type systems, inference, checking, conversions, and constraints.
- Language semantics, evaluation, constant folding, and compile-time execution.
- Preprocessors, macro systems, conditional compilation, and includes.
- Diagnostics, source locations, error recovery, formatting, and source mapping.
- Language runtimes, standard-library interfaces, and language-specific ABI rules.

### 2.2 Compiler construction and optimization
- Intermediate representations, canonicalization, and IR readers/writers.
- Lowering and legalization between representations.
- Control-flow graphs, dominators, data-flow analyses, and dependency graphs.
- Optimization passes and pass pipelines.
- Instruction selection and pattern matching.
- Calling-convention and ABI lowering.
- Register allocation, spilling, stack-frame layout, and instruction scheduling.
- Machine-code generation, code layout, relaxation, and emission.
- Debug metadata and source-to-machine mapping.

### 2.3 Assembly and machine-code tooling
- Assemblers, disassemblers, encoders, and decoders.
- Instruction and operand descriptions.
- Addressing modes, directives, expressions, macros, and conditional assembly.
- Labels, symbol resolution, fixups, relocations, and relaxation.
- Binary patching, inspection, decoding, and validation.
- Architecture-specific syntax and syntax-independent assembly representations.

### 2.4 Object files, linking, and executable construction
- Canonical object models and object readers/writers.
- Sections, segments, symbols, visibility, binding, and symbol versioning.
- Relocation models, relocation application, and fixup processing.
- Static and dynamic linking, library search, and dependency resolution.
- Archive creation, indexing, extraction, and library management.
- Link scripts, memory regions, placement, alignment, and layout constraints.
- Executable, shared-library, relocatable-object, firmware, and image construction.
- Import/export tables, entry points, startup metadata, and platform-specific metadata.

### 2.5 Execution and runtime environments
- Interpreters, virtual machines, bytecode formats, and VM runtimes.
- JIT compilation and runtime code generation.
- Emulators and instruction-set simulators.
- Runtime loaders, where appropriate to the generated environment.
- Hosted, freestanding, and bare-metal execution models.
- Startup/reset behaviour, calling conventions, traps, interrupts, and system interfaces.
- Memory models, address spaces, memory maps, and hardware descriptions.
- Runtime support components and generated test harnesses.

### 2.6 Debugging, inspection, and observability
- Debug-information generation and readers.
- Symbol readers, symbolication, stack unwinding, and source mapping.
- Debugger interfaces, breakpoints, watchpoints, and stepping models.
- Trace formats, event models, profiling metadata, and coverage data.
- Binary inspection, disassembly views, map files, and diagnostic reports.
- Validation and conformance tools for generated artifacts.

### 2.7 Packaging, integration, and maintenance
- Executable and firmware image conversion.
- Binary/container format adapters and archive utilities.
- Build-system integration, dependency metadata, and reproducible generation.
- Toolchain manifests, configuration, capability discovery, and versioning.
- Test generators, golden fixtures, conformance suites, and regression tests.
- Documentation and machine-readable descriptions of generated components.

This list is intentionally extensible. New toolchain component families must be accommodated by the architecture rather than rejected because they were not anticipated in an initial list.

## 3. The architectural boundary

Every implementation must make a clear distinction between four layers.

1. **Specifications** describe the component's behaviour, structure, constraints, policies, formats, and relationships.
2. **The generator** discovers, resolves, validates, canonicalizes, and compiles specifications into implementation artifacts.
3. **Generic runtime and algorithms** provide reusable target-neutral mechanisms used by generated artifacts. They must not conceal target-, language-, instruction-, or format-specific behaviour.
4. **Generated artifacts** are the actual specialized implementations produced from the specifications.

The intended lifecycle is:

`specification -> validated canonical component IR -> generation backend -> generated implementation -> conformance tests`

The canonical component IR is an important boundary: specifications should be validated and normalized before code generation. Backends should consume this canonical representation rather than each inventing their own interpretation of source specifications.

## 4. What does not count as generated

A component is not genuinely generated merely because its constants, tables, or metadata come from a specification.

Examples that do **not** satisfy the requirement:
- A handwritten linker that reads generated ELF constants or relocation tables.
- A handwritten assembler whose opcode table is generated.
- A handwritten VM with a switch over generated instruction IDs.
- A handwritten object writer that still hardcodes section creation, offsets, layout, or relocation behaviour.
- A handwritten parser with generated token definitions if grammar behaviour remains hardcoded.
- A target-specific runtime branch hidden behind a supposedly generic helper.
- A generator that silently supplies meaningful defaults when the specification omits required behaviour.
- A component labelled “generated” when its meaningful behaviour still lives in handwritten code outside a genuinely generic runtime.

Generated tables are useful, but they are not equivalent to generated implementations.

## 5. Extensibility: grow mechanisms, not one-off backends

The project must not evolve into a collection of unrelated, handwritten generators—one custom backend per architecture, language, object format, linker, assembler, or runtime.

Instead, extend reusable generation mechanisms. Examples include:
- Declarative state machines and transition systems.
- Grammar and parser generators.
- Expression languages and semantic interpreters.
- Typed stack/register-machine descriptions.
- Binary schemas, serializers, and deserializers.
- Layout, placement, and constraint engines.
- Graph algorithms, data-flow frameworks, and fixed-point solvers.
- Pattern matching and rewrite systems.
- Allocation and scheduling frameworks.
- Relocation and symbol-resolution models.
- Generic test/conformance description systems.

A new component should normally be expressible by composing existing mechanisms and adding genuinely generic primitives where necessary. A new primitive is acceptable when it expands the general-purpose specification/generation model; a target-specific conditional in the generator or runtime is not.

## 6. No hidden behaviour or invented platform assumptions

Required behaviour must be explicit in specifications. Missing required information must produce a validation error, not an undocumented default.

Do not invent hardware addresses, reset vectors, memory maps, ABI rules, executable entry points, or platform conventions when the target has not specified them. Require the relevant target or environment specification.

Keep format and architecture concerns independent. ELF must not be mandatory to the canonical object model. The architecture should allow multiple object and executable containers (including ELF, PE/COFF, Mach-O, firmware formats, and custom containers) to be described and generated through format specifications and generic mechanisms.

## 7. Acceptance criteria for every component

A component may be called specification-generated only when all applicable criteria hold:

1. Its meaningful behaviour is described by versioned, validated specifications.
2. The specification is converted into a validated canonical component IR.
3. The implementation is generated from that IR.
4. No target-/format-/language-specific handwritten behaviour remains hidden in the generator or generic runtime.
5. Required generic runtime primitives are reusable beyond the one component that motivated them.
6. Changing the specification changes the generated implementation without editing generator source code.
7. Generation is deterministic and reproducible for the same inputs and generator version.
8. Conformance tests verify that the generated implementation follows the specification.
9. Invalid, incomplete, or contradictory specifications fail explicitly and diagnostically.
10. Documentation accurately distinguishes complete generation from transitional or table-driven prototypes.

A component that does not yet meet these criteria must be labelled **transitional**, **prototype**, or **partially generated** as appropriate. Do not overstate its completion.

## 8. Current proving-ground and implementation order

The current proving ground is deliberately small:

1. **Custom stack VM first.** Use it to prove that instruction encoding, semantics, execution, assembly, verification, and eventually debugging/object integration can all be specification-generated.
2. **Z80 second.** Use a real instruction-set architecture to validate that the mechanisms generalize beyond the custom VM.
3. Only after those foundations work should other architectures be considered.

Do not introduce RISC-V or RVVM work during this phase. Do not expand the target matrix as a substitute for completing the generation architecture.

The current host environment is Android AArch64 under Termux. This is a native hosted toolchain, not a cross compiler: generated tools should use the installed Termux headers, CRT, Bionic libc, dynamic loader, and system libraries. Do not introduce the Android NDK or reimplement/bundle the system C library, CRT, loader, or system libraries.

JSON is a canonical serialization/interchange representation, not the preferred human authoring language. Human-authored specifications should use suitable formats such as TOML, EBNF, and CGDL where appropriate.

The VM must be proven before moving on to Z80. Bare-metal support remains a required execution environment, but no concrete board-specific addresses or reset vectors may be assumed until a board/target specification supplies them.

## 9. Current implementation is not yet the goal

The current VM work is transitional. In particular:
- VM semantic operation and operator vocabularies are declared in the separately versioned `specs/vm/semantic-machine.toml`. Binary arithmetic/comparison expressions and stateful actions are authored there as semantic programs. The generator validates and emits those programs, and the generic C interpreter executes them without switching on VM operation or operator IDs. Regression tests alter both ADD and DUP programs and verify that the same runtime produces changed behaviour. The primitive vocabulary and its implementations remain handwritten generic runtime mechanisms.
- VM halt, operand loading, stack duplication/discard, local load/store, and unconditional/conditional relative branches are now authored as semantic programs in `specs/vm/semantic-machine.toml`, alongside binary operator expressions. A generic semantic-program interpreter executes the shared primitive vocabulary; generated operation/argument pairs select program text, not handwritten operation handlers. The smoke suite changes DUP to DISCARD in a copied machine specification and verifies that execution changes without modifying `src/vm.c` or generator source. The primitive vocabulary and its implementations remain generic handwritten runtime mechanisms, and the generator's validation of stateful primitive stack effects is still limited; this is a larger specification-to-behaviour path, not proof that arbitrary new primitive behaviour can be added without extending the generic runtime.
- Semantic primitive stack contracts (required input depth, pops, pushes, and effect category) are now authored in `specs/vm/semantic-machine.toml`; the generator consumes those contracts to reject stack-invalid expression programs and control-flow primitives that are not terminal. Stateful programs may rely on pre-existing VM stack values, so validation tracks required input depth rather than assuming an empty stack. Regression cases reject stack underflow and instructions after terminators. This remains transitional: the runtime primitive implementations are still handwritten, and operand/control-flow contracts are not yet fully represented in canonical IR.
- The VM execution loop no longer dispatches through operation-specific handlers. It resolves generated operation/argument pairs to semantic-program text and executes that text in a generic interpreter. The primitive vocabulary and primitive implementations remain handwritten, reusable runtime capabilities; adding a genuinely new primitive still requires extending the generic interpreter. Semantic-program validation also needs stronger state/stack-effect analysis.
- The VM container/header layout still has fixed assumptions in the generator and must become data-driven.
- The VM assembler still contains VM-specific parsing, directives, operand handling, and fixup logic. It must migrate to a reusable grammar, expression, symbol, directive, and fixup framework.
- The VM needs structural validation, including instruction-boundary and branch-target validation, with relevant rules specified.
- The linker and object model must be generated as implementations, not handwritten programs driven by generated constants.
- Debugging, inspection, packaging, and other toolchain components remain part of the overall scope even if they are not yet implemented.

These are explicit migration tasks, not reasons to weaken the project definition.

## 10. Required engineering response when a capability is missing

When a specification cannot express required behaviour:

1. Identify the missing general capability.
2. Determine whether it belongs in the specification language, canonical component IR, generic algorithm/runtime, or generation backend.
3. Extend that layer in a reusable and target-neutral way.
4. Add tests proving the new mechanism independently of the motivating target where practical.
5. Express the desired target/component behaviour in its specification.
6. Generate the implementation and add conformance tests.
7. Update status documentation without claiming more than has been demonstrated.

Do not work around a missing capability by hardcoding the desired component's behaviour.

## 11. Project-level definition of done

The project is not a complete compiler/toolchain generator merely because it can compile a small C program or emit machine code for one target.

The project-level goal is reached when the generator's specification and generation mechanisms can describe and generate the full range of components a compiler toolchain generally needs, and the generated components can be composed into working toolchains across the supported language, architecture, object-format, execution-environment, and packaging choices.

The VM and Z80 are proving grounds for that architecture—not the limits of the project's ambition.
