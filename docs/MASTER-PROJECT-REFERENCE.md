# CompGen — Master Architecture, Feature, Behaviour and Implementation Reference

**Document type:** Project-wide master reference  
**Status:** Normative statement of project goals and intended architecture; implementation status is explicitly labelled throughout  
**Repository:** `mgood7124/compgen`  
**Development branch:** `spec-driven-toolchain`  
**Related documents:**
- [Complete toolchain generation requirements](COMPLETE-TOOLCHAIN-GENERATION.md)
- [Specification-driven toolchain architecture](SPECIFICATION-DRIVEN-TOOLCHAIN.md)
- [User-space kernel and direct native execution plan](USERSPACE-KERNEL-NATIVE-EXECUTION.md)
- [Bare-metal target requirements](BARE-METAL-TARGETS.md)
- [Project roadmap](../ROADMAP.md)
- [Repository README](../README.md)

---

## 1. Why this document exists

CompGen has a broad objective: it is intended to be a **compiler, execution-environment and complete native-toolchain generator**, not merely a source-to-machine-code compiler, a compiler wrapper, a table generator, or a collection of hardcoded tools that happen to read configuration files.

The project has accumulated requirements across language definitions, parsing, semantic models, intermediate representations, optimization, machine descriptions, assemblers, object formats, linkers, runtimes, virtual machines, JIT/AOT execution, memory management, debugging, profiling, security, metaprogramming and developer tooling. Those requirements must be described together so that a decision made in one subsystem does not accidentally constrain another.

This document serves as the broadest project reference. It explains:

1. What CompGen is intended to generate.
2. What the generator itself is responsible for.
3. How specifications describe behaviour.
4. How specifications are validated and converted into canonical representations.
5. How actual implementations are generated.
6. How generated components are composed into a complete toolchain.
7. Which features are optional, which dependencies are genuine, and which defaults apply.
8. How native, bytecode, JIT, AOT and hybrid execution coexist.
9. How target, ABI, object-model and container-format descriptions remain independent.
10. How the current repository differs from the intended final architecture.
11. What limitations must be exposed rather than hidden.
12. How implementation completeness is measured.

This is a design and implementation reference, not a claim that every described subsystem already exists.

## 2. Project identity and primary goal

### 2.1 Definition

CompGen is a specification-driven generator for compiler ecosystems and their associated toolchains.

A user supplies definitions describing the language, execution semantics, selected target environments, and any compiler/runtime/tooling components they want. CompGen validates those definitions, resolves dependencies, constructs canonical component representations, and generates the requested implementations.

The long-term objective is that meaningful target-, language-, ABI-, format-, runtime- and tool-specific behaviour is described by specifications and emitted by generators. The generator should not need a new handwritten special case every time a user defines a new language, instruction set, ABI, object format, runtime mechanism or tool.

### 2.2 What “complete toolchain” means

A complete toolchain is not synonymous with a compiler executable. Depending on the selected requirements, a toolchain may include:

- Language definition and source validation.
- Lexical and syntactic analysis.
- Parsing and grammar composition.
- AST or other syntax representations.
- Semantic analysis and type systems.
- One or more intermediate representations.
- IR conversion and verification.
- Optimization and transformation pipelines.
- Native code generation.
- Bytecode generation.
- Assemblers and disassemblers.
- Object-model construction and inspection.
- Object/container readers and writers.
- Static and dynamic linkers.
- Archive and library utilities.
- Loaders and execution runtimes.
- Bytecode interpreters and virtual machines.
- JIT compilers and code caches.
- AOT compilers and cached AOT loaders.
- Runtime services and native interoperability.
- Memory management and virtual-memory implementations.
- Exception, trap, fault and signal handling.
- Debuggers and debug information.
- Profilers and instrumentation.
- Security mechanisms, when selected.
- Compile-time execution and metaprogramming.
- Language servers and IDE/editor integrations.
- Formatters, linters, indexers, documentation generators, test runners and REPLs.
- Build-system and package/toolchain integration.
- Conformance, regression, differential and performance tests.

Not every generated compiler needs every item. The generator must be able to produce a small validation-only configuration, a native-only compiler, a bytecode VM, a cross-target toolchain, or a much larger integrated ecosystem without forcing unrelated components into the result.

### 2.3 What CompGen is not intended to be

The intended product is not:
- A thin wrapper around Clang, GCC, LLVM, NASM, GNU ld or another compiler/toolchain.
- A hardcoded compiler whose opcode tables happen to be generated.
- A hardcoded assembler whose instruction names are generated.
- A hardcoded linker whose ELF constants are generated.
- A VM with a generated opcode enumeration but handwritten opcode-specific semantics.
- A parser with generated token definitions but hardcoded grammar behaviour.
- A fixed compiler pipeline with user-selectable names for a few built-in passes.
- A generator that only emits a subset of the components normally required by a compiler ecosystem.
- A system that assumes all languages need the same AST, IR, optimizer, type checker, runtime or security model.

External host tools and libraries may be used as bootstrap dependencies, optional providers, or platform services where explicitly selected. They must not be misrepresented as generated CompGen implementations.

## 3. Foundational principles

### 3.1 Specification is the source of truth

A specification describes the behaviour, structure, constraints, semantics, policy and interfaces of a component. The generator turns that description into an implementation.

Examples:
- A language grammar describes accepted syntax.
- Semantic definitions describe what language constructs mean.
- An ISA description defines instructions, operands, encodings and effects.
- An ABI description defines calling conventions, registers, stack rules, argument passing, return values and clobbers.
- An object model defines sections, symbols, imports, exports and relocations.
- A container-format definition describes how the object model is serialized.
- A linker specification defines symbol resolution, section layout, relocation application and output construction.
- A VM specification defines machine state, instructions and their semantics.
- A memory specification defines address translation, access rules and faults.
- A debugger specification describes target register state, breakpoints, stepping and debug metadata.
- A diagnostic definition describes diagnostic structure and rendering.

Specifications should be versioned, validated, composable and deterministic.

### 3.2 Generated means behaviour is generated

A component is not genuinely generated merely because it consumes generated metadata.

For example:
- A handwritten assembler using generated opcode constants is still a handwritten assembler.
- A handwritten linker using generated ELF constants is still a handwritten linker.
- A handwritten VM switch over generated opcode IDs is still a handwritten VM semantics implementation.
- A handwritten parser using generated token IDs is still a handwritten grammar implementation.
- A handwritten runtime that dispatches generated syscall IDs through a fixed switch is still a hardcoded dispatcher.

The specification must contain enough information to derive the meaningful behaviour, and the generator must emit the implementation or a declarative program executed by a genuinely generic engine.

### 3.3 Generic mechanisms are permitted

The project does not require every machine instruction or algorithm to be generated from machine code written in a specification. Generic reusable mechanisms may be handwritten and maintained as part of CompGen.

Examples include:
- Bounded byte readers and writers.
- Generic expression evaluators.
- Graph traversal and dependency resolution.
- Dataflow and control-flow analysis.
- Register allocation algorithms.
- Generic parsing engines.
- Binary schema evaluators.
- Constraint solvers.
- Section and interval layout algorithms.
- Relocation-expression evaluators.
- Pattern matching and rewrite engines.
- Generic interpreters for a specified semantic instruction language.
- Code-emission primitives.
- Scheduling and allocation algorithms.

The boundary is that generic mechanisms must not secretly encode the selected target's or language's behaviour. They receive that behaviour as validated input.

### 3.4 No hidden target-specific behaviour

Target-, ABI-, language-, format- and runtime-specific facts belong in specifications or generated artifacts. They should not be scattered through handwritten branches in the generator/runtime.

If changing a specification requires editing the generator source merely to change the described behaviour, the design is likely incomplete.

### 3.5 Optionality is fundamental

Every subsystem is optional unless it is required by a particular requested output or by a genuine dependency.

There is no universal mandatory AST, IR, optimizer, linker, VM, runtime, security system, debugger, profiler or IDE integration.

A component may be included because:
- The user explicitly requested it.
- Another requested component genuinely depends on it.
- The selected language/execution definition requires it.
- The user selected an optional enhancement.

Unrelated features must not be generated automatically.

### 3.6 Do not invent semantics

CompGen must not silently guess missing language semantics, ABI details, target memory maps, relocation behaviour, syscall conventions or security guarantees.

If required information is absent, ambiguous or contradictory, validation must report it. A user may select an explicit default profile, but that profile itself must be defined and versioned.

### 3.7 Deterministic generation

Equivalent canonical inputs and generator versions should produce reproducible outputs, subject to explicitly declared nondeterministic inputs. Generated artifacts should record their source specification identities and relevant generator versions.

### 3.8 Honest capability reporting

Every capability should be classified as available, unavailable, restricted, emulated, software-backed, hardware-backed, partially supported or unknown. Runtime detection may supplement declared configuration but must not be treated as infallible.

## 4. Four layers of responsibility

CompGen should maintain a clear separation between four kinds of artefacts.

### 4.1 Specifications

Human-authored definitions describing desired behaviour and constraints. Authoring formats include TOML, EBNF, CGDL and other future formats. JSON is primarily the canonical interchange/serialization format, not the preferred human authoring language.

### 4.2 Canonical definition/component IR

Parsed specifications are normalized into typed, versioned canonical representations. Canonical IR makes imports, references, types, source locations, constraints, dependencies and semantic relationships explicit.

The canonical representation is not necessarily the compiler's program IR. It is the internal representation of the definitions that describe the compiler/toolchain components.

### 4.3 Generator and generic engines

The generator:
1. Loads definitions.
2. Parses and validates them.
3. Resolves imports and dependencies.
4. Checks compatibility and constraints.
5. Produces canonical component IR.
6. Selects suitable generation strategies.
7. Invokes generic generation engines.
8. Emits specialized implementations and metadata.
9. Generates tests and conformance fixtures where specified.
10. Records provenance and build information.

It should orchestrate generation rather than contain specialized implementation policy.

### 4.4 Generated outputs

Generated outputs may include source code, machine code, tables, parsers, interpreters, runtime modules, object files, executables, metadata, debugger adapters, editor extensions, documentation and tests.

A generated output must be traceable to the specifications and generator version that produced it.

## 5. End-to-end generator lifecycle

The intended lifecycle is:

```text
User project and component definitions
                 |
                 v
       Definition discovery
                 |
                 v
      Parse authoring formats
                 |
                 v
       Typed canonical CDIR
                 |
                 v
       Validation and analysis
       - schema and type checks
       - imports and versioning
       - dependency resolution
       - semantic completeness
       - target compatibility
       - capability constraints
                 |
                 v
       Component dependency graph
                 |
                 v
       Generation-plan resolution
                 |
       +---------+----------+
       |                    |
       v                    v
  Generic engines      Generated semantic
  and algorithms       programs/spec models
       |                    |
       +----------+---------+
                  |
                  v
       Generated component implementations
                  |
                  v
       Composition, linking and packaging
                  |
                  v
       Conformance and integration tests
                  |
                  v
       Reproducible toolchain outputs
```

### 5.1 Discovery

The user selects a project, language definition, target profile, execution model and requested components. Discovery follows declared imports and references without automatically including unrelated specifications.

### 5.2 Parsing

Each authoring format has a front end. Different formats must map to common typed concepts where appropriate. The format parser itself is not the language parser being generated.

### 5.3 Canonicalization

The generator resolves names, normalizes references, records source provenance, applies explicit version compatibility rules and creates a canonical representation. Canonicalization must preserve meaningful distinctions, such as guest versus host ABI, source grammar ambiguity, IR version, and object container versus object model.

### 5.4 Validation

Validation checks schema correctness, required information, types, ranges, references, semantic constraints, dependency cycles, unsupported combinations and target compatibility.

A missing required field must not silently receive a guessed value. Defaults are permitted only when declared by a versioned specification or explicit project policy.

### 5.5 Dependency planning

A dependency graph is constructed for requested outputs. The planner identifies required components and compatible implementations. It must distinguish hard dependencies from optional recommendations.

### 5.6 Generation strategy

A component may be emitted as:
- Specialized native source code.
- Machine code.
- Generated tables plus a generic interpreter.
- A generated parser/automaton.
- A declarative semantic program consumed by a generic engine.
- A combination of generated and supplied modules.

The chosen form must preserve the generated-behaviour contract.

### 5.7 Composition

Generated components connect through explicit typed interfaces, ABI definitions, data models, metadata contracts and versioned component interfaces. Composition must not depend on hidden global assumptions.

### 5.8 Verification

Generation should be followed by specification validation, generated-artifact validation, unit tests, conformance tests, integration tests and reproducibility checks appropriate to the requested output.

## 6. Authoring languages and definition formats

### 6.1 TOML

TOML is suitable for human-readable project, target, component and policy configuration.

### 6.2 EBNF and grammar definitions

EBNF may be used for grammar descriptions, but the overall grammar system must not be restricted to EBNF, PEG or any single parsing formalism. The author describes syntax and relevant constraints; CompGen analyses the grammar and selects suitable parser-generation techniques.

### 6.3 CGDL

CGDL is intended for typed semantic, IR, ISA, ABI, object, linker, debugger and other structured declarations. Its exact grammar and feature set must evolve with the canonical model.

### 6.4 JSON and CDIR

JSON is the deterministic serialization and interchange format for canonical CompGen Definition IR (CDIR). It is not required to be the preferred format for hand-authoring complex definitions.

### 6.5 Versioning and imports

Definitions should support:
- Explicit schema/version identifiers.
- Imports and reusable fragments.
- Dependency declarations.
- Namespaces and qualified names.
- Compatibility constraints.
- Extensions and overrides where explicitly allowed.
- Source locations and provenance.
- Deterministic serialization.
- Validation of duplicate/conflicting declarations.

## 7. Language definitions and default validation mode

### 7.1 Language definition is always required

A language definition is the required starting point for a generated language toolchain. The definition describes the language being processed, whether that language is a programming language, assembly language, bytecode language, configuration language or another formal input language.

### 7.2 Execution definition is conditional

An execution definition is required when the user requests compilation to an executable representation or an execution environment. It is not universally required merely to validate source.

### 7.3 Default when no execution definition is supplied

If a language definition is supplied but no execution definition is supplied, the default is **language validation mode**. The generator creates only the components required to validate input against the language definition and selected validation configuration.

It must not invent an execution model, machine target, runtime or output format.

### 7.4 Validation-mode outputs

Depending on the definition, validation mode may include:
- Grammar processing.
- Lexer/parser generation.
- Syntax validation.
- Required semantic validation.
- Source locations and minimum parser diagnostics.
- Optional richer diagnostics and recovery.
- Optional AST or canonical syntax representation.

It need not include code generation, an IR, assembler, linker, VM or runtime.

## 8. Component optionality and dependency resolution

### 8.1 Optional component inventory

The following are all optional unless requested or genuinely required by another selected component:

- Lexer.
- Parser.
- Semantic analysis.
- Type checker.
- AST.
- HIR, MIR, LIR or other IR.
- IR conversion.
- Optimizer.
- Instruction selector.
- Register allocator.
- Native backend.
- Bytecode backend.
- Assembler.
- Disassembler.
- Object writer/reader.
- Linker.
- Archiver.
- Loader.
- Runtime.
- VM/interpreter.
- JIT.
- AOT.
- Persistent code cache.
- Debugger.
- Profiler.
- Exception/fault subsystem.
- Virtual-memory subsystem.
- Garbage collector or other memory manager.
- Security subsystem.
- Metaprogramming engine.
- LSP/DAP.
- IDE/editor integrations.
- Formatter, linter, documentation generator, indexer, REPL and test runner.
- Build/package integration.

### 8.2 Minimum requirements are contextual

A parser may be unnecessary if the input is already a suitable representation. An assembler may be unnecessary if the backend emits object code directly. A linker may be unnecessary for a standalone raw binary. An IR may be omitted for a direct frontend-to-backend pipeline.

The only universal project-level mandatory definition is the language definition. The default validation behaviour applies when no execution definition is provided.

### 8.3 Dependency examples

- A requested native executable generally needs a native backend and an output construction/linking path, but the exact linker requirement depends on the output model.
- A JIT needs native code generation and a valid executable-memory/runtime strategy.
- A debugger needs execution-control and state-inspection mechanisms for the selected target.
- IDE-grade incremental parsing needs an incremental-capable parser architecture.
- A linker needs an object/symbol/relocation model or another explicitly defined input model.
- A bytecode interpreter needs a bytecode execution definition and interpreter semantics.
- AOT loading needs a compatible native output format and loader path.

### 8.4 No unrelated automatic inclusion

A request for native compilation must not automatically generate a debugger, profiler, IDE extension, VM, security subsystem or metaprogramming engine. The planner includes only explicitly requested components and actual dependencies.

## 9. Language frontend architecture

### 9.1 Multiple languages

CompGen must support a wide variety of language models, including languages with syntax and semantics comparable to C, C++, Java, C#, Zig, Rust, Python, JavaScript and others. These examples are requirements drivers, not a closed list of supported languages.

### 9.2 Multiple frontends

A project may define multiple independent frontends:
- Multiple source languages targeting one IR.
- One language targeting several IRs.
- Several dialects or versions of one language.
- Embedded languages and host-language combinations.
- Alternative frontends for the same language.

### 9.3 Lexer and parser generation

Lexer and parser generation should be driven by language definitions. The lexical and syntactic definitions should be maintainable together, ideally in a unified grammar/definition source where appropriate.

The generator should be capable of producing:
- Integrated character-level parsing.
- Separate lexer and token parser.
- Hybrid/contextual scanners and parsers.
- Incremental parsers.
- Error-tolerant IDE parsers.
- Ambiguity-preserving parsers.
- Nested and embedded language parsers.

### 9.4 Parser algorithm selection

The author describes the language, not a mandatory parsing algorithm. CompGen analyses grammar properties and selects suitable techniques or combinations.

Potential techniques include:
- Recursive descent.
- LL(k).
- LR(1), LALR and related table-driven methods.
- PEG/Packrat.
- Earley.
- GLR.
- Pratt parsing.
- Contextual and semantic-predicate parsing.
- Token-tree parsing.
- Incremental parsing.
- Grammar-directed error recovery.

The generator may partition grammar regions and use different techniques for different constructs. A single language need not be forced into one algorithm.

### 9.5 Advanced grammar composition

The grammar model should support:
- Nested, recursive and mutually recursive grammars.
- Forked parse paths and ambiguity preservation.
- Branch/merge/prune strategies.
- Embedded grammars, such as SQL inside a host language.
- Parameterized grammar fragments.
- Grammar imports and composition.
- Versioned extensions and dialects.
- Context-sensitive and symbol-dependent parsing where specified.
- Dynamic grammar construction when explicitly allowed.
- Semantic disambiguation.
- Resource limits and ambiguity management.

### 9.6 Language-specific challenges

The architecture must be expressive enough to model challenges such as:
- C typedef-name ambiguity.
- C++ template/declaration/expression ambiguity.
- Java generic syntax.
- C# interpolation.
- Zig compile-time constructs.
- Rust macros and lifetimes.
- Python indentation-sensitive syntax.
- JavaScript automatic semicolon insertion.
- Nested comments, strings, interpolation and embedded expressions.

These are examples of grammar requirements, not hardcoded parser features.

## 10. Parser diagnostics, source locations and recovery

### 10.1 Minimum parser diagnostics

A usable parser must report at least file, line and column for syntax errors. This minimum does not require a fully featured diagnostic subsystem.

### 10.2 Diagnostic architecture

Diagnostic data, source mapping, formatting policy and terminal rendering should be separate. The default human-readable style should be Clang-like, with configurable alternatives such as GCC, MSVC, JSON and custom generated formats.

### 10.3 Rendering and color

The renderer may provide severity, source excerpt, caret/ranges, notes and multiple diagnostics. Color support should be detected; redirected output should normally avoid color. Respect NO_COLOR and relevant terminal conventions, with explicit configuration taking precedence.

### 10.4 Error recovery

The parser architecture must support grammar/specification-driven recovery strategies such as:
- Panic-mode synchronization.
- Token insertion.
- Token deletion.
- Token substitution.
- Explicit error productions.
- Nested recovery.
- Ambiguity-aware recovery.
- Recovery diagnostics that identify inserted/skipped/substituted input.

### 10.5 IDE-grade parsing

When IDE tooling is requested, malformed or incomplete source should still produce useful partial syntax. Synthetic tokens/nodes must be distinguishable from authored source. Recovery and incremental parsing should cooperate.

### 10.6 Incremental parsing

Incremental parsing is optional for ordinary compiler configurations but required when IDE/incremental functionality is selected. It should reuse unaffected regions, track dependencies and preserve stable locations/node identities where practical.

## 11. Semantic analysis and type systems

Semantic analysis is optional as a subsystem, but language validation or compilation may request particular semantic checks.

The semantic model should support:
- Name and scope resolution.
- Type systems and inference.
- Overload resolution.
- Generic/trait/interface constraints.
- Constant-expression evaluation.
- Lifetime and ownership analysis.
- Effects and control-flow properties.
- Attributes and annotations.
- Module and import semantics.
- Language-defined diagnostics.
- Semantic predicates used during parsing where declared.

Different languages may have different semantic models. The generator must not impose a universal type system or ownership model.

If semantic analysis is not selected, the frontend may still construct the representation required by the selected backend. The absence of a dedicated semantic-analysis subsystem must not be confused with permission to generate semantically invalid code where the requested language definition requires checks.

## 12. Program representations and IR architecture

### 12.1 IR is optional

CompGen must support:
1. Direct frontend-to-backend compilation with no general-purpose IR.
2. Transient IR created and discarded during compilation.
3. Persistent IR emitted for later use.
4. Multiple IRs with explicit conversion paths.
5. Shared IR used by multiple middle ends/backends.
6. Specialized IRs for particular targets or execution tiers.

An AST or temporary expression object is not automatically a general-purpose IR.

### 12.2 IR models

Users may define different IRs with their own:
- Operations and types.
- Control-flow representation.
- Dataflow semantics.
- Memory model.
- Metadata.
- Validation invariants.
- Serialization.
- Versioning.
- Conversion rules.

### 12.3 Multiple frontends, middle ends and backends

The architecture should allow:
- Multiple frontends to emit one shared IR.
- One frontend to emit multiple IRs.
- Multiple middle ends to process one IR.
- Middle ends to consume and produce different compatible IR versions.
- Multiple backends to consume the same IR.
- Direct frontend/backend combinations that bypass IR.

### 12.4 IR conversion

Converters declare accepted input/output representations, semantic preservation requirements, metadata mapping and lossiness. The planner validates conversion paths and must report missing or lossy conversions.

### 12.5 Pipeline compatibility

Each pass declares:
- Accepted input representation.
- Output representation.
- Required invariants.
- Produced invariants.
- Dependencies.
- Side effects.
- Metadata preserved, transformed or discarded.
- Whether it is deterministic.
- Whether it can run incrementally or in parallel where applicable.

### 12.6 Optimization levels

Optimization levels are user-configurable pipeline policies, not hardcoded universal pass lists. Example conventions include `-O0`, `-O1`, `-O2`, `-O3`, `-Os`, `-Oz`, `-skip-ir`, `-ir=model`, `-emit-ir` and `-dump-pipeline`. Their exact meanings are defined by the selected compiler configuration.

A no-optimization configuration must not silently introduce performance transformations. Correctness-required lowering and ABI compliance are distinct from optional optimization.

## 13. Middle ends and optimization

The optimizer is optional. If selected, it should be composed from specified passes and reusable generic analysis/transformation mechanisms.

Potential capabilities include:
- Constant propagation and folding.
- Dead-code elimination.
- Common-subexpression elimination.
- Control-flow simplification.
- Inlining and devirtualization.
- Loop transformations.
- Vectorization.
- Instruction selection preparation.
- Register allocation preparation.
- Memory and alias analysis.
- Escape analysis.
- Specialization.
- Partial evaluation.
- Code-size optimization.
- Profile-guided optimization.
- Target-aware lowering.

Each transformation must declare semantic preconditions and preserve required metadata. An optimization pipeline must not assume all languages or IRs have identical semantics.

Optimization and debug/profile observability must coexist when requested. If a transformation makes a value unavailable, debug metadata should represent it as optimized out or provide a valid reconstruction rule.

## 14. Machine, target and execution descriptions

### 14.1 Independent target dimensions

A target profile composes separate descriptions of:
- Machine/ISA.
- Register and state model.
- ABI and calling convention.
- Execution environment.
- Object model.
- Container/output format.
- Runtime/provider capabilities.
- Debugger/profiler facilities.
- Optional platform integration.

These dimensions must not be collapsed into a single hardcoded target identifier.

### 14.2 Machine descriptions

An ISA specification should describe:
- Instructions and aliases.
- Operand classes and constraints.
- Encodings and field layouts.
- Register classes.
- Flags and architectural state.
- Instruction effects.
- Memory access semantics.
- Control-flow semantics.
- Privilege restrictions.
- Feature extensions.
- Decode/disassembly information.
- Instruction selection properties.

### 14.3 Execution environments

Hosted, freestanding and bare-metal environments are distinct. Hosted programs use OS interfaces and host runtime facilities. Freestanding programs have restricted or explicitly supplied runtime facilities. Bare-metal profiles require explicit hardware descriptions.

### 14.4 Bare-metal requirements

Do not invent board-specific memory addresses, reset vectors, peripheral registers or startup conventions. A bare-metal target must declare its memory map, startup definition, entry point and stack requirements. Interrupt vectors, devices, boot protocols and debug transports are optional, target-described data.

### 14.5 Target examples and priority

The repository's target history includes native Android Termux AArch64, an architecture-neutral VM, and a planned Z80 physical CPU target. The user-selected exploratory sequence was VM first and Z80 next, with RISC-V/RVVM deferred until the foundations are sound. The README also identifies native Termux AArch64 as the primary current deployment target for the existing compiler prototype. These are distinct development concerns: the target profile architecture must allow multiple targets without assuming that the first implementation target determines the whole project.

## 15. Canonical object model and container formats

### 15.1 Object model is independent

A canonical object model (CGOM) describes logical program entities such as:
- Sections.
- Symbols.
- Imports and exports.
- Relocations.
- Alignment.
- Visibility and binding.
- Metadata.
- Debug/unwind records.
- Dependencies.

### 15.2 Container formats

A container adapter serializes/deserializes the canonical object model. ELF, PE/COFF, Mach-O, raw binary, Intel HEX, VM bytecode containers and console/embedded formats are separate format definitions.

ELF is not a universal intermediate representation. A VM, Z80 raw binary or another target need not use ELF.

### 15.3 Format generation

Format specifications should describe headers, records, fields, alignment, sections, symbol encodings, relocation records and constraints. Generic binary schema and reader/writer mechanisms should implement them.

### 15.4 Relocations

Relocation definitions should describe:
- Symbol and section relationships.
- Addends.
- Expressions.
- Bit slices and masks.
- Scaling and alignment.
- Signedness and overflow.
- PC-relative bases.
- Range constraints.
- Instruction validation.
- Application rules.

A relocation family must not be implemented by an opaque target-specific handwritten switch when its behaviour can be specified and generated.

## 16. Assembler, disassembler and machine-code utilities

### 16.1 Assembler

An assembler is optional and may be generated from:
- ISA instruction definitions.
- Operand types and constraints.
- Assembly grammar.
- Directives.
- Labels and expressions.
- Sections and symbol rules.
- Fixup and relocation definitions.
- Diagnostics and recovery policies.

The generated assembler should parse syntax, resolve labels/expressions, validate operands, select encodings, create fixups and emit the selected object/container format.

### 16.2 Lexer/parser synthesis for assembly

Assembly syntax can use the same flexible grammar-generation architecture as programming languages. Different instruction families or directives may use specialized grammar regions.

### 16.3 Disassembler

A disassembler can be generated from instruction decode definitions, operand formatting and symbol/relocation metadata. It should support round-trip and encoding conformance tests where syntax permits.

### 16.4 Other utilities

Optional tools include object inspection, symbol inspection, archive tools, binary comparison, relocation inspection, section dumpers, dependency inspection and format conversion. They should reuse canonical object and format models.

## 17. Linker and loader

### 17.1 Linker as a generated component

The linker must be treated as a first-class generated tool, not a handwritten executable that merely reads generated ELF constants.

Its specification must describe:
- Input object models and formats.
- Symbol binding and resolution.
- Strong/weak and visibility rules.
- Duplicate-definition handling.
- Undefined-symbol handling.
- Section grouping and ordering.
- Alignment and layout constraints.
- Relocation evaluation and application.
- Static/dynamic dependencies.
- Archive extraction.
- Entry point selection.
- Output format and headers.
- Dynamic linking metadata.
- TLS and other selected features.
- Diagnostics and failure behaviour.

### 17.2 Generic linker mechanisms

Reusable algorithms may implement symbol tables, graph traversal, archive selection, interval allocation, layout solving and relocation expression evaluation. The selected link semantics remain specification-driven.

### 17.3 Loader

A loader may be generated for a VM container, native executable format or user-defined runtime. It validates inputs, maps or constructs required state, resolves declared dependencies and transfers control according to the execution definition.

### 17.4 System runtime reuse

For the native Termux AArch64 target, CompGen must use installed Termux headers, CRT/startup objects, Bionic libc, dynamic loader and installed system libraries. It must not generate or bundle replacements for these system components. Bootstrap tools may temporarily use system compiler/linker services, but that is not the final generated linker implementation.

## 18. Execution models: native, bytecode and hybrid

Native and bytecode are independent first-class compilation models. Neither requires the other.

### 18.1 Native-first

A source frontend may lower directly or through optional IR to native code, object files and executables.

### 18.2 Bytecode-first

A frontend may emit bytecode for a specified VM/interpreter. The bytecode format, machine state, instruction semantics and runtime are defined independently.

### 18.3 Hybrid

A project may produce interoperable native and bytecode modules. Native functions may call bytecode services and bytecode may call native functions through explicit ABI/interop boundaries.

### 18.4 Supported configurations

The architecture must allow:
- Native only.
- Bytecode only.
- Native plus bytecode.
- Native with optional bytecode.
- Bytecode with optional native acceleration.
- Multiple native backends.
- Multiple VMs or bytecode formats.
- Different execution modes for different modules.

## 19. Virtual machines and bytecode semantics

### 19.1 VM as an optional generated component

A VM is not mandatory. When selected, its machine model and semantics must be defined by specifications.

### 19.2 VM machine models

Support different models such as:
- Stack machines.
- Register machines.
- Accumulator machines.
- Hybrid stack/register machines.
- Other explicitly defined abstract machines.

Do not assume every VM has a physical register file.

### 19.3 VM specification

A VM definition should describe:
- Architectural state.
- Registers/stack/locals.
- Operand encoding.
- Instruction set.
- Instruction semantics.
- Control flow.
- Memory operations.
- Exceptions and faults.
- Calling conventions.
- Modules and imports if requested.
- Execution limits and resource policies if requested.
- Bytecode container format.

### 19.4 Semantic programs and generic interpreters

VM instruction semantics may be represented as declarative semantic programs executed by a generic engine. The generic engine must not branch on VM opcode identity to implement opcode-specific behaviour.

A generic interpreter may have a finite primitive vocabulary. Adding a new primitive may require extending the generic engine, but changing the mapping/program for an existing primitive should not require a new opcode-specific handler.

### 19.5 Verification

Verification is optional as a subsystem unless requested by the selected execution/security contract. If present, rules are specified: stack effects, register constraints, control-flow validity, types, memory access, resource limits and other properties.

## 20. Multi-tier execution: interpreter, JIT, AOT and cache

### 20.1 Interpreter

The interpreter executes the specified bytecode semantics without generating native program code. Pure VM mode has no JIT-generated program code.

### 20.2 JIT

A JIT compiles selected bytecode/IR/program regions to native code at runtime. It may use profiling, thresholds, runtime specialization and multiple compilation tiers when selected.

### 20.3 AOT

AOT compiles ahead of execution. It can produce native objects, executables, shared modules or another specified native container.

### 20.4 Cached AOT

Cached AOT stores reusable compiled output. Cache keys should account for program identity, bytecode/IR version, compiler/generator version, pipeline version, target architecture/ABI, CPU features, runtime compatibility and native dependencies.

Cache records should describe format version, sections, relocations, dependencies, integrity metadata, optional signatures/trust policy, atomic publication, concurrent access and invalidation.

### 20.5 Runtime capability dimensions

Do not infer all capabilities from one “JIT supported” boolean. Model separately:
- Native execution.
- AOT compilation.
- AOT loading.
- JIT compilation.
- Executable-memory allocation.
- Write/execute transitions.
- Persistent cache.
- Native interoperability.

Probe where reliable, accept explicit deployment constraints and report unknown/unavailable states. Runtime probing may be impossible or unreliable in some environments; the generator must not assume runtime detection always resolves capability.

### 20.6 Fallback

If JIT is unavailable, use AOT or pure VM only when those paths are included and compatible. Otherwise report that the requested execution mode is unavailable. Do not silently change execution semantics.

### 20.7 Deoptimization and safepoints

JIT/AOT architecture must account for state reconstruction from the beginning. Metadata should map native program counters to bytecode/IR/source identities and describe live values, stack state and register reconstruction.

## 21. Native ABI and host integration

### 21.1 ABI specifications

ABI descriptions must include calling convention, argument/result locations, stack layout/alignment, register preservation/clobbers, variadic rules, data layout, symbol conventions, unwind rules and other target-specific constraints.

### 21.2 Native interoperability

Generated code may call supplied host libraries or generated native components. Bindings describe symbols, versions, types, calling convention, ownership/lifetime, error conventions, side effects, memory effects, synchronization and resolution rules.

### 21.3 Direct host syscalls

For OS-targeted native compilation, direct host syscall generation is a normal backend capability. It must not require a VM or optional security model.

The backend emits the selected OS/architecture ABI's syscall instruction or platform-defined sequence, syscall number, argument setup, clobbers, result/error handling and required metadata. The host kernel still enforces its ordinary process permissions and policies.

JIT code may emit the syscall directly at the call site. The actual user/kernel transition is required; a JIT-to-VM/interpreter transition merely to dispatch, marshal or wrap the syscall is avoidable and must not be mandatory.

### 21.4 Host services and VDSO

Host services may be exposed through libraries, documented user-space service interfaces, VDSO entries or kernel syscalls. These are not interchangeable merely because they provide similarly named functionality.

VDSO is a limited interface, not a generic path for arbitrary syscalls. The generator must only use entries known to exist and whose ABI/semantics match the requested operation.

### 21.5 Example distinctions

- `write` may be called through a libc wrapper or emitted as a direct host syscall.
- `malloc` is ordinarily a user-space allocator API, not a kernel syscall. It may internally use `mmap`, `brk` or other OS mechanisms.
- A user-defined language-level syscall may bind to a host library function, a user-space service or a direct kernel syscall according to its explicit provider definition.

## 22. User-space kernels and guest execution

A user-space kernel is a native component executing with the authority of its host process. It may implement guest address spaces, PTEs, guest memory, syscall services, scheduling, process abstractions, filesystems and other kernel-like mechanisms.

It is not the host kernel and is not automatically the bytecode interpreter.

### 22.1 Guest and host boundaries

Keep separate:
- Guest syscall ABI.
- User-space-kernel native service ABI.
- Host library/service ABI.
- Host kernel syscall ABI.
- Host process privilege boundary.

A guest syscall may be completed entirely in process or may call a host service or host kernel syscall as part of its implementation.

### 22.2 Direct guest syscalls

JIT/AOT code should call the user-space-kernel native syscall entry directly. If dispatch is dynamic, use a generated native dispatcher or validated native entry table. Do not return to the VM/interpreter merely to decode and dispatch a guest syscall.

### 22.3 Guest memory and PTEs

The guest memory specification defines address spaces, page sizes, PTE fields/layout, translation levels, permissions, backing, faults, mapping mutation, translation caches, invalidation and concurrency.

JIT/AOT code should inline or specialize guest virtual-address validation, PTE lookup, translation, permission checks and memory access wherever legal and selected. If inlining is disabled or unsuitable, use a direct native call to the generated/supplied user-space-kernel implementation.

### 22.4 User-space limitations

A software PTE implementation does not automatically provide host-kernel isolation. Unrestricted native code in the same process may bypass software checks and access host memory through other paths. The project must describe the actual trust/isolation model and never claim hardware-enforced protection from ordinary software checks.

The detailed companion plan defines implementation layers, ABI requirements, phases, tests and limitations.

## 23. JIT boundary avoidance, inlining and register promotion

### 23.1 Meaning of VM exit

In this project, the relevant “VM exit” means a transition from JIT-generated native code back into VM/interpreter execution. It does not mean a hardware virtualization VM-exit, host syscall, CPU privilege transition or ordinary native function call.

### 23.2 Inline generated mechanisms

Where legal and selected, generated JIT code should inline or specialize:
- PTE lookup and permission checks.
- Guest address translation.
- Guest memory access.
- Runtime checks.
- Exception checks.
- Security checks that were explicitly selected.
- Memory-management fast paths.
- Native syscall ABI setup.
- Guest syscall argument setup and native entry invocation.
- Instrumentation selected by the user.

The inline and out-of-line forms must derive from the same specification/canonical component representation.

### 23.3 Direct native fallback

If inlining is disabled, unavailable or unprofitable, use a direct native call through the declared ABI. Do not treat a separate native component as a reason to return to the interpreter.

### 23.4 Fast and slow paths

Inlining may provide a fast path, with a direct native helper for cache misses, uncommon cases or complex validation. Required slow paths must preserve exact semantics and must not silently route through VM dispatch.

### 23.5 Register promotion

JIT may map VM/guest values to host CPU registers, eliminate redundant VM-state memory operations, coalesce values, rematerialize constants and spill/reload as required.

This is distinct from pure interpreter execution. In pure VM mode, JIT-specific register promotion is disabled. The interpreter uses its ordinary VM state representation.

### 23.6 State preservation

Register promotion and inlining must preserve state at:
- Native calls.
- Host syscalls.
- Guest syscall entry.
- Exceptions and faults.
- Safepoints.
- Deoptimization.
- Debugger stops.
- Profiler observations.
- Async events.
- Context switches.

Debuggers/profilers must reconstruct guest/VM values even when held in host registers or optimized away.

### 23.7 Optional policy

Inlining and register promotion are independently configurable by component, function, call site, operation, target, compilation tier, optimization level and deployment profile.

## 24. Memory management and virtual memory

Memory management is optional as a generated subsystem. When selected, the model may include:
- Allocators.
- Arenas and pools.
- Garbage collection.
- Reference counting.
- Ownership/borrow semantics.
- Stack and heap management.
- Virtual address spaces.
- Page tables and software PTEs.
- Mapping and unmapping.
- Demand paging.
- Copy-on-write.
- Translation caches.
- Shared memory.
- Memory protection.
- Guest physical memory backing.

The specification describes the chosen semantics and data model. Generic allocation, graph, synchronization and memory-access mechanisms may be reused. No particular allocator, GC, page size, PTE layout or ownership model should be imposed globally.

Hardware, software and hybrid implementations are possible. If hardware facilities are inaccessible from user space or unavailable under the OS, the generator may produce software alternatives when they satisfy the requested contract. Software alternatives must not claim hardware enforcement or equivalent performance/coverage without evidence.

## 25. Exceptions, traps, faults and signals

Exception/fault handling is optional as a subsystem but required by execution semantics that define such behaviour.

The model may include:
- Language exceptions.
- VM exceptions.
- Guest architectural faults.
- Guest syscall errors.
- Host signals.
- CPU traps.
- Hardware exceptions.
- Runtime faults.
- Unwind and cleanup behaviour.

Hardware, software and hybrid implementations are possible. The generator must respect privilege and OS constraints. User-space code cannot directly own privileged host exception vectors or bypass host signal/lifecycle rules.

Required transitions must remain. Optimizations may remove unnecessary interpreter dispatch or wrappers, not architectural or OS-required transitions.

## 26. Security models

Security is entirely optional. No compiler/runtime security model is silently imposed.

Selectable models may include:
- Memory/type safety.
- Ownership and borrowing.
- Capability systems.
- Sandboxing.
- Process isolation.
- Access control.
- Information-flow control.
- Taint tracking.
- Effects and permissions.
- Crypto/signing/integrity policy.
- Runtime quotas.
- Compile-time sandboxing.
- Audit and policy enforcement.

If selected, the model must be consistently represented across validation, interpreter, JIT, AOT, cache, native interop and hybrid execution.

When no optional security model is selected, the generator must not add a mandatory policy engine or security wrapper. This does not disable ordinary host OS enforcement, nor does it permit incorrect language/ABI/guest semantics. A guest PTE permission rule required by the guest architecture is correctness semantics, not an optional extra security model.

## 27. Metaprogramming and compile-time execution

Metaprogramming has two distinct contexts.

### 27.1 Generator-side metaprogramming

The definition language/generator may support reusable specification fragments, parameterization, generated definitions, compile-time evaluation and conditional composition. This is part of authoring and generation, not automatically a feature of the generated programming language.

### 27.2 Generated-language metaprogramming

A language may optionally support:
- Textual macros.
- Hygienic macros.
- Syntax-tree/procedural macros.
- Templates and generic instantiation.
- Compile-time function evaluation (CTFE).
- Reflection.
- Staging and multi-stage programming.
- Type-level programming.
- Source/AST/IR generation.
- Annotations and source generators.
- Quotation and unquotation.
- Compile-time loops, recursion and data structures.
- Compile-time module loading.

The compile-time execution model should be independently specified from the runtime backend. Sandboxing, resource limits, determinism and dependency tracking are configurable policies; they are not a silently imposed universal security model.

## 28. Debugger architecture

The debugger is optional. If requested, it should support the selected execution representations:
- Direct native.
- IR-native.
- Bytecode interpreter.
- JIT.
- AOT.
- Cached AOT.
- Hybrid modules.
- User-space kernels and guest execution.

Potential features:
- Process/thread control.
- Breakpoints and conditional breakpoints.
- Single-step and source-step.
- Registers and memory.
- Stack frames and unwinding.
- Variables and expressions.
- Watchpoints when available.
- Exception/trap inspection.
- Generated-code inspection.
- Inlined call reconstruction.
- Tail-call and optimized-out variable handling.
- Source mappings across frontend, IR, bytecode and native code.

A many-to-many provenance model is needed because one source construct may generate many machine instructions and many source constructs may be combined into one optimized region.

If hardware debug facilities are unavailable, generate software breakpoints/instrumentation or other supported fallbacks when allowed. Clearly report overhead and limitations. Do not claim hardware-level watchpoints or precision when only software instrumentation exists.

## 29. Profiler architecture

The profiler is optional. If requested, it may collect:
- Source-level CPU samples.
- Function/call counts.
- Instruction and IR statistics.
- Optimization pipeline timing.
- Interpreter dispatch overhead.
- JIT compilation and deoptimization cost.
- AOT/cache statistics.
- Allocation/GC metrics.
- Memory translation/PTE costs.
- Synchronization and scheduling.
- Host library and syscall costs where measurable.
- JIT-to-interpreter exits.
- Hardware performance counters when accessible.

When hardware profiling is inaccessible, software sampling, instrumentation and tracing should be generated by default where they satisfy the selected requirements. The profiler must disclose lower precision, overhead and unavailable event classes.

## 30. IDE, editor and developer tooling

All developer tooling is optional and must not be required to compile or execute programs.

Potential generated outputs:
- Language Server Protocol (LSP) server.
- Debug Adapter Protocol (DAP) server.
- Indexer and symbol database.
- Formatter.
- Linter.
- Documentation generator.
- REPL.
- Test runner.
- Disassembler.
- Debugger/profiler frontends.
- Build-system integration.
- Package metadata and editor tasks.

### 30.1 LSP

Potential capabilities include completion, diagnostics, hover, go-to-definition, references, rename, signature help, semantic tokens, symbols, code actions, formatting, folding, inlay hints, call hierarchy and type hierarchy.

### 30.2 DAP

A DAP implementation may expose debugger capabilities through a standard editor protocol. It should reuse the generated debugger/runtime interfaces rather than duplicate target semantics.

### 30.3 Editor integrations

Optional integrations may target Neovim, VS Code, Emacs, IntelliJ, Eclipse, Sublime, Zed and generic LSP/DAP clients. Examples include syntax highlighting, snippets, completion, build commands, tests, debugging, formatting and language configuration.

Tree-sitter may be generated or integrated when selected, but is not mandatory for the compiler.

## 31. Testing, validation and conformance

Testing is part of the architecture, not an afterthought.

### 31.1 Specification tests

Test schema validity, imports, versioning, type rules, references, dependency resolution and invalid combinations.

### 31.2 Generator tests

Test deterministic output, generated artifact reproducibility, source provenance and behaviour changes when specifications are mutated.

### 31.3 Component conformance

Each generated component must be tested against its specification. Examples:
- Parser accepts valid grammar samples and rejects invalid ones.
- Assembler encodings match ISA definitions.
- Disassembler decodes emitted instructions.
- Linker resolves symbols and relocations correctly.
- VM semantics match declared programs.
- ABI calls obey argument and clobber contracts.
- PTE translation and guest faults match memory specifications.

### 31.4 Differential tests

Where two execution paths implement the same semantics, compare them:
- Interpreter versus JIT.
- JIT inline versus out-of-line native call.
- AOT versus JIT.
- Generated implementation versus reference model.
- Multiple IR conversion paths.

### 31.5 Integration tests

Test generated components together: frontend → backend → assembler/object → linker/loader → runtime, or the corresponding bytecode/VM path.

### 31.6 Path assertions

Tests must assert which path executed, not only final output. Examples include interpreter dispatch count, JIT-to-VM exits, native call count, syscall count, PTE inline path count, deoptimization count and cache hit/miss count.

### 31.7 Reproducibility

The same specifications and generator version should produce byte-identical artifacts where deterministic output is promised. Any nondeterministic field must be explicit and controllable.

## 32. Diagnostics, errors and failure behaviour

A full diagnostic subsystem is optional, but structured failure status is mandatory for generator correctness.

The system should distinguish:
- Syntax errors in specifications.
- Schema/type errors.
- Missing required definitions.
- Dependency cycles.
- Incompatible components.
- Unsupported target capabilities.
- Generation failures.
- Code emission failures.
- Link/load failures.
- Runtime failures.
- Conformance failures.

Errors should identify the affected component and source specification where possible. Rich human-readable rendering, color, notes and recovery remain configurable.

The generator must fail explicitly rather than silently:
- inventing missing semantics;
- substituting incompatible ABIs;
- changing guest syscall semantics to host semantics;
- assuming VDSO availability;
- assuming privileged hardware access;
- replacing an unavailable component with an unrelated implementation;
- adding a security model;
- routing native code through an interpreter;
- claiming an unsupported target or format is supported.

## 33. Capability discovery and provider selection

Capabilities may be established by:
- Explicit project/target definitions.
- Build-time probes.
- Runtime probes.
- Host OS interfaces.
- Platform libraries.
- User-supplied deployment constraints.

No single source is always authoritative. Runtime detection may be unavailable, blocked, ambiguous or unreliable. The selected configuration must be able to pin capabilities and provider choices.

Provider resolution should consider target OS, architecture, ABI, process context, permissions, runtime availability and exact semantic contract. Two providers are interchangeable only when the specification explicitly permits it and their observable semantics match.

## 34. Bootstrap, self-hosting and build environment

CompGen may use existing host compilers and system tools during bootstrap. These are bootstrap dependencies, not evidence that the generated toolchain is complete.

The long-term objective includes generated versions of the tools that are within the project's selected scope. Self-hosting and reproducible rebuilds should be introduced when the generated compiler/toolchain is sufficiently capable.

### 34.1 Native Termux target

The repository currently identifies Android Termux AArch64 as the primary deployment target for its native compiler prototype. It uses the installed Termux compiler environment for bootstrap, Termux headers, CRT, Bionic, loader and system libraries. It is not an Android NDK cross compiler.

### 34.2 Environment separation

Repository instructions distinguish Ubuntu proot development from the actual Termux environment. Native Termux package discovery, compilation, linking and execution must use the `tsh` bridge. Ubuntu host tests and Termux-native tests must be reported separately.

### 34.3 External platform components

CompGen must not bundle replacement system libc, CRT, dynamic loader or system libraries for the Termux target. It generates the compiler/toolchain components it owns and consumes platform-provided facilities through their declared interfaces.

## 35. Current repository implementation snapshot

This section records the repository state represented by the branch when this document was authored. It is deliberately conservative. A file or schema existing does not imply that the corresponding complete tool exists.

### 35.1 Existing infrastructure and prototypes

The repository contains:
- C-based generator/compiler prototypes.
- JSON specification loading and early canonical-definition structures.
- A tiny MiniC compiler prototype.
- A native Termux driver prototype.
- Generated AArch64 instruction encoding macros from a restricted ISA definition.
- ELF specification generation for a restricted ELF64/AArch64 subset.
- ELF object writing for a limited subset.
- A restricted AArch64 assembler.
- A relocation pass for a narrow AArch64 relocation case.
- A restricted multi-object merge utility.
- A generated VM semantic model and generic semantic interpreter.
- Target/environment validation for selected execution profiles.
- A Linux ptrace debugger proof of concept.
- Smoke tests for selected prototypes.

### 35.2 Current compiler limitations

The Termux/AArch64 compiler remains an early prototype that accepts a very small MiniC example, including a return-literal program. The separate `cg-vm/` generator supports only the single-function, scalar/local/control-flow MiniC subset documented for its bytecode target. Neither is a general C compiler; full C parsing, semantics, optimization and native linking remain out of scope or future work.

### 35.3 Current Termux limitations

The Termux driver can generate a restricted AArch64 object and a narrow assembly subset. Some final linking paths still delegate to the installed Termux compiler driver. The standalone generated linker is not complete.

The existing prototype should not be described as a complete native Termux toolchain.

### 35.4 Current assembler limitations

The AArch64 assembler supports a narrow instruction subset and limited relocation handling. General AArch64 syntax, full directive semantics, broad relocation families and general expression evaluation remain future work.

The VM assembler consumes a deterministic JSON description generated from its assembler specification. Its generic parser and byte-emission engine remain handwritten and limited to the declared syntax; it is not a generated general-purpose assembler.

### 35.5 Current object/linker limitations

The canonical object model is defined as a schema contract, but the existing ELF writer and merger have not been fully migrated to consume it. The current merger supports a narrow executable-section subset. It is not a general ELF linker and does not implement all data/BSS, archive, TLS, COMDAT or relocation behaviours.

### 35.6 Current VM status

The repository includes a specification-defined stack VM and semantic-machine description. The VM generator validates selected contracts and emits semantic metadata/programs. The generic C interpreter executes semantic primitives rather than switching on VM instruction IDs for each instruction's behaviour.

The `cg-vm/` generator parses its documented MiniC subset, lowers locals, arithmetic and control flow, and emits CGVM v1 containers consumed by the C interpreter. The primitive vocabulary and parts of the runtime remain handwritten generic mechanisms. The VM is still a prototype and lacks function calls/call frames, pointers, arrays, dynamic imports and complete debug metadata.

### 35.7 Current debugger status

A ptrace debugger proof of concept exists. It is not a complete generated cross-platform debugger, and Termux/device restrictions and capabilities require real target testing.

### 35.8 Planned but not implemented capabilities

The broader project requirements in this document—including universal grammar synthesis, multiple frontends/middle ends/backends, general IR-less pipelines, full native/bytecode hybrid execution, generated complete assemblers/linkers, broad JIT/AOT runtime, user-space-kernel integration, guest PTE inlining, generated security models, metaprogramming, full debugger/profiler support and IDE tooling—must be treated as planned architecture until actual implementation and tests establish otherwise.

### 35.9 Status vocabulary

Use these labels in project documentation:
- **Implemented:** working implementation with relevant tests.
- **Partial:** working subset with explicit limitations.
- **Prototype:** experimental implementation not yet satisfying the intended contract.
- **Specified:** schema/design exists, implementation may not.
- **Planned:** accepted requirement without implementation.
- **Unsupported:** deliberately not available.
- **Unknown:** not yet evaluated.

Do not promote a feature's status based only on documentation, a schema, a generated constant table or an untested code path.

## 36. Implementation strategy and dependency order

The complete system is too large to implement as one monolithic change. Work should proceed through independently testable layers while keeping the overall architecture coherent.

### Stage A — Definition infrastructure

- Stable versioned specification formats.
- Typed canonical CDIR.
- Imports, references, source locations and diagnostics.
- Deterministic serialization.
- Dependency and compatibility validation.

### Stage B — Generic generation framework

- Component registry and generation plan.
- Generic code-emission interfaces.
- Generic semantic program engines.
- Reproducibility and generated-artifact provenance.
- Conformance harness.

### Stage C — VM foundation

- Complete the initial VM semantics and container contract.
- Extend the `cg-vm/` compiler and its language specification as the VM instruction set grows.
- Improve verification, calls, memory and exception definitions as requested.
- Keep VM semantics specification-driven.
- Test with a reference emulator/interpreter.

### Stage D — Machine/assembler foundation

- Finish a narrow but principled Z80 target after the VM foundation.
- Generate ISA encoding/decoding and assembler behaviour from definitions.
- Use emulator-backed tests.
- Avoid invented board profiles or hardware addresses.

### Stage E — Object model and formats

- Migrate object writers/readers to canonical CGOM.
- Generate format readers/writers from schemas.
- Expand relocation semantics and tests.
- Keep object model independent from ELF or any one format.

### Stage F — Compiler frontends and IR

- Build language-definition parsing and grammar synthesis.
- Add MiniC as a bootstrap language subset.
- Add typed canonical syntax/semantic representations.
- Add optional IR pipelines and direct frontend/backend paths.

### Stage G — Linker and native toolchain

- Implement generated symbol resolution, layout, relocation and output construction.
- Add archive support.
- Integrate host platform CRT and libraries without reimplementing them.
- Verify native Termux AArch64 execution.

### Stage H — Runtime, JIT and AOT

- Add execution tiers and capability model.
- Implement native ABI lowering and direct syscalls.
- Add JIT/AOT parity and cache semantics.
- Add safepoints, deoptimization and register reconstruction.

### Stage I — User-space kernel and guest execution

- Define guest ABI and native service bindings.
- Generate guest memory and PTE semantics.
- Add direct native guest syscall entry.
- Add JIT/AOT inlining and direct native fallback.
- Test guest/host boundary distinctions.

### Stage J — Debugger, profiler and tooling

- Generate target debug descriptions and metadata.
- Add software fallback for inaccessible hardware facilities.
- Add LSP/DAP and editor tooling only when requested.
- Reuse common parser, semantic and provenance infrastructure.

### Stage K — Security and metaprogramming

- Add selectable security models without making them mandatory.
- Add generator-side and language-side metaprogramming as separate capabilities.
- Test policy consistency across execution modes.

Stages can overlap when dependencies permit, but the dependency planner and canonical contracts must be established before large numbers of specialized generators are added.

## 37. Cross-component invariants

The following invariants apply across the project.

### 37.1 Specification completeness

Every generated component must be based on sufficient, validated behaviour descriptions. Missing information is an explicit error.

### 37.2 Semantic preservation

Conversions, optimizations, inlining and code generation must preserve the selected language, ABI, machine and runtime semantics.

### 37.3 Explicit boundaries

Guest/host, user/kernel, interpreter/native, object-model/container, language/target and security/correctness distinctions must remain explicit.

### 37.4 Optionality preservation

A component must not become mandatory merely because one implementation happens to use it. Alternative architectures should remain possible.

### 37.5 Observable state

When debugging, profiling, exceptions or deoptimization are requested, optimized code must preserve or reconstruct the required state.

### 37.6 Capability honesty

A software fallback must not be described as hardware enforcement. A library wrapper must not be described as a direct syscall. A narrow prototype must not be described as a complete tool.

### 37.7 Generated implementation parity

Inline and out-of-line forms, JIT and AOT forms, and interpreter/native forms must agree wherever they implement the same specified semantics.

## 38. Limitations and design risks

### 38.1 Specification complexity

A fully expressive specification system can become difficult to author, validate and maintain. Use composable definitions, reusable fragments, clear diagnostics and layered abstractions. Do not solve complexity by silently hardcoding semantics.

### 38.2 Generator complexity

The generator itself is substantial software. Canonical IR, dependency planning, schema evolution, generic engines and reproducibility must be developed incrementally.

### 38.3 Target variability

Architectures, operating systems, ABIs, object formats and privilege models differ. A common abstraction must preserve real differences rather than erase them.

### 38.4 Runtime restrictions

JIT execution, executable memory, syscalls, debugging, profiling and hardware access may be restricted by the host OS, process permissions, sandbox policy or deployment environment.

### 38.5 Software versus hardware guarantees

Software emulation can reproduce selected guest-visible semantics but cannot automatically reproduce hardware isolation, timing, precision or privileged access.

### 38.6 Optimization tradeoffs

Inlining may increase code size, compile time, register pressure and instruction-cache pressure. Direct native calls are a valid alternative. The objective is to remove unnecessary VM/interpreter dispatch, not to inline everything regardless of cost.

### 38.7 Debugging optimized execution

Inlining, register promotion, code caching and specialization complicate source mapping and state reconstruction. Debug metadata and deoptimization contracts must be designed early.

### 38.8 External platform dependencies

A generated toolchain still relies on explicitly selected host services, system libraries, kernel interfaces, hardware and deployment policy. CompGen must describe those dependencies rather than claim to generate the entire operating system.

### 38.9 Scope control

The complete vision is intentionally broad. Implementation must remain staged, tested and honest. A planned subsystem is not a reason to overcomplicate the minimum configuration.

## 39. Definition of a genuinely generated component

A component may be labelled **generated** only when all applicable conditions are satisfied:

1. A versioned specification describes its meaningful behaviour.
2. The specification is parsed and validated.
3. It is converted into canonical component IR or an equivalent validated representation.
4. The generator emits an implementation or a complete declarative program for a generic engine.
5. The emitted implementation does not rely on hidden component-specific handwritten behaviour.
6. Changing the specification changes the generated behaviour without editing generator source, within the declared specification expressiveness.
7. Generation is deterministic under declared inputs.
8. The output has conformance tests.
9. Unsupported or incomplete definitions fail explicitly.
10. Documentation accurately states implementation limits.

A generated table may be a valid output, but it does not by itself make the consuming tool generated.

## 40. Project-wide acceptance criteria

The project is moving toward its goal when it can demonstrate the following, incrementally:

- A language definition alone can produce a validation tool without inventing an execution model.
- Multiple authoring formats can feed a common canonical definition model.
- Component dependencies are resolved from explicit contracts.
- Frontends, IRs, middle ends and backends can be combined without generator source changes.
- IR-less, transient-IR and persistent-IR pipelines are all supported.
- Native, bytecode and hybrid execution are independent choices.
- Assemblers, object writers, linkers and loaders are generated from behavioural definitions.
- Target and container-format models remain independent.
- VM instruction semantics are generated rather than implemented by opcode-specific handwritten dispatch.
- JIT/AOT can inline generated runtime mechanisms and otherwise make direct native calls.
- OS-targeted native code can issue direct syscalls without a VM or optional security subsystem.
- A user-space kernel exposes native entry points for guest syscalls.
- Guest PTE/memory semantics can be generated and inlined where legal.
- Pure interpreter mode remains free of JIT-specific register promotion.
- Debugging and profiling can work across selected execution modes, with honest software fallbacks.
- Security and metaprogramming remain selectable rather than mandatory.
- IDE/editor integrations are generated only when requested.
- Every claimed feature has conformance evidence and an accurate status.

These are long-term acceptance criteria, not a claim that all are satisfied by the current repository.

## 41. How to maintain this document

This document is the master description of the intended CompGen feature set and architecture. Update it when:
- A new feature is accepted into project scope.
- A subsystem's architectural contract changes.
- A new dependency or limitation is discovered.
- An implementation milestone changes status.
- A cross-component invariant changes.
- A previously separate requirement is consolidated into a common architecture.

Keep detailed implementation plans in focused companion documents. This master reference should describe the complete system and link to focused plans rather than duplicate every low-level implementation detail indefinitely.

When updating implementation status:
1. Inspect the actual source and tests.
2. Verify generated behaviour, not merely the presence of metadata.
3. Record platform and execution-mode limitations.
4. Use the status vocabulary in Section 35.9.
5. Do not mark a capability implemented without conformance evidence.

---

## Appendix A — Repository documents and their roles

| Document | Role |
|---|---|
| `README.md` | User-facing project introduction and current prototype status |
| `ROADMAP.md` | Sequenced near-term milestones |
| `docs/COMPLETE-TOOLCHAIN-GENERATION.md` | Detailed toolchain-generation requirements |
| `docs/SPECIFICATION-DRIVEN-TOOLCHAIN.md` | Specification/canonical IR/generation boundary |
| `docs/USERSPACE-KERNEL-NATIVE-EXECUTION.md` | Detailed user-space kernel, guest memory, ABI and JIT/AOT plan |
| `docs/BARE-METAL-TARGETS.md` | Bare-metal profile requirements |
| `docs/design.md` | Earlier architecture notes |
| `docs/KILO.md` | Kilo development environment and workflow |
| `AGENTS.md` | Repository-wide development constraints |

## Appendix B — Glossary

- **AOT:** Ahead-of-time compilation.
- **ABI:** Application binary interface.
- **AST:** Abstract syntax tree.
- **Backend:** Component that lowers an accepted representation to a selected output or execution representation.
- **CDIR:** Canonical CompGen Definition IR, the normalized representation of toolchain definitions.
- **CGOM:** Canonical CompGen Object Model, a container-independent logical object representation.
- **CTFE:** Compile-time function evaluation.
- **DAP:** Debug Adapter Protocol.
- **Frontend:** Component that reads a language/input representation and produces a syntax/semantic representation.
- **Guest:** The architecture, process or operating environment modelled by a VM or user-space kernel.
- **Host:** The actual process/OS/architecture executing the generated toolchain.
- **IR:** Intermediate representation of a program or compiler stage.
- **JIT:** Just-in-time compilation.
- **LSP:** Language Server Protocol.
- **PTE:** Page-table entry.
- **Safepoint:** A runtime point where execution can safely observe or reconstruct required program state.
- **Specialization:** Producing a more specific implementation using known constants, types, providers or runtime assumptions.
- **VM:** Virtual machine; in this project the term may refer to a specified abstract execution machine. It must not be conflated with hardware virtualization.
- **VM exit (project usage here):** A transition from JIT-generated code back to VM/interpreter execution, not a hardware virtualization exit.

---

**Final status note:** This reference describes the intended CompGen architecture and accepted project requirements. The current implementation remains a collection of early prototypes and partial generated components. Every capability must be assessed against source code, generated outputs and tests before it is described as implemented.
