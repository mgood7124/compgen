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

## 12. Component optionality and default validation mode

The generator is a capability-driven system, not a fixed compiler architecture. Every generated component and enhancement is optional. This includes (without limitation) lexers, parsers, ASTs, name resolution, semantic analysis, type checking, diagnostics beyond the minimum parser usability contract, IRs, optimizers, assemblers, linkers, object formats, VMs, runtimes, JIT/AOT, caches, debuggers, profilers, security models, metaprogramming facilities, language servers, debug adapters, formatters, documentation generators, and IDE integrations.

The only mandatory user-authored definition is a **language definition**. If no explicit execution definition is supplied, the generator defaults to **language validation mode**. It generates only the capabilities necessary to validate input against the supplied language definition and selected validation configuration. It must not invent unspecified language semantics or implicitly generate an executable compiler/runtime.

An explicit execution definition is required when the user requests an executable compilation or execution environment. A validation execution model may be represented internally, but the user must not be required to author one merely to validate a language.

Validation itself is derived from what the language definition actually specifies. Syntax validation does not imply semantic/type validation unless those rules exist and are selected. The generator must not manufacture type systems, runtime behaviour, security rules, or other language semantics.

Component resolution includes only:
- Components explicitly requested.
- Dependencies genuinely required by those components.
- Optional enhancements explicitly selected by the user.

It must report missing dependencies, incompatibilities and unavailable capabilities. It must not add unrelated compiler subsystems by default. A component may expose structured failure status without requiring a dedicated diagnostic engine.

Basic specification validation, deterministic generation, malformed-input rejection and correctness checks remain generator responsibilities. These are not optional security models.

## 13. Native, bytecode and hybrid compilation are peers

Native and bytecode compilation are independent first-class models. Neither is subordinate to, nor inherently dependent on, the other. Hybrid configurations are equally first-class.

Supported configurations include:
- Native-only compilation and execution.
- Bytecode-only compilation and execution.
- Native and bytecode outputs from a shared or coordinated compilation.
- Native with optional bytecode output.
- Bytecode with optional native acceleration.
- Hybrid modules and cross-calls between native and bytecode components.

The generator must support multiple independently specified frontends, middle ends and backends. Multiple frontends may target the same IR; one frontend may produce multiple representations; multiple middle ends may consume/produce compatible representations; multiple backends may consume the same or specialized representations. Compatibility and pipeline composition must be resolved from declared representation contracts, not handwritten pairwise special cases.

LLVM/Clang is a useful architectural analogy for multiple frontends targeting a shared IR and multiple backends consuming it. It is not a required dependency, a fixed architecture, or a reason to make one IR mandatory.

### 13.1 Multiple IRs and IR-less compilation

The architecture must support:
1. No general-purpose IR: direct frontend-to-backend compilation.
2. Transient representations: temporary expression/instruction structures discarded during compilation.
3. Persistent IRs: explicit representations available for analysis, optimization, serialization or reuse.
4. Multiple IRs connected by generated conversion/lowering pipelines.

IR-less compilation is a first-class mode, not a disguised IR pipeline. It must genuinely avoid constructing a general-purpose IR. ASTs and temporary expression/value-stack structures do not automatically count as compiler IR.

Optimization level zero does not mean IR-less compilation. For example, `-O0` may still use IR for lowering or debugging, whereas an explicit `-skip-ir` request asks for direct compilation. Illustrative controls include `-O0`, `-O1`, `-O2`, `-O3`, `-Os`, `-Oz`, `-skip-ir`, `-ir=model`, `-emit-ir`, and `-dump-pipeline`. Exact CLI syntax is defined by generated tool specifications.

Middle-end passes declare accepted input/output representations, required invariants, legal transformations, dependencies and metadata effects. A pipeline resolver checks compatibility and produces the requested pipeline. A pass may operate on a shared IR or a specialized IR.

### 13.2 Execution tiers and capability detection

Bytecode runtimes may independently provide:
- Portable interpretation.
- JIT compilation.
- AOT compilation.
- Cached AOT reuse.
- Native loading/execution.
- Interpreter fallback when native generation, loading or execution is unavailable.

Do not collapse these into one `supports_jit` flag. Runtime capabilities are independently represented, including native execution, AOT compilation, AOT loading, JIT compilation, executable-memory availability, write/execute transitions, persistent cache and native interoperability. Probe actual runtime/platform capabilities rather than inferring them solely from an OS name.

Compiler invocation options and executable-runtime options are distinct. Runtime selection can only choose strategies whose implementations and required artifacts are available. A runtime cannot switch to an alternative frontend or compilation pipeline if the necessary source, IR or prebuilt artifacts have already been discarded.

### 13.3 Canonical execution IR, cache and deoptimization

Where a bytecode/JIT/AOT path needs a common native-lowering representation, it may use a canonical typed execution IR between verified bytecode semantics and native execution backends. This IR is not mandatory for native-first, bytecode-only or IR-less models.

It should be capable of representing control flow, types, memory effects, calls, exceptions/traps, source/debug locations, safepoints, live values and deoptimization/state-reconstruction metadata.

AOT caches must define compatibility keys covering program/bytecode identity, format version, generator/compiler version, IR and optimization-pipeline versions, target architecture and ABI, CPU feature requirements, runtime compatibility and relevant native dependencies. The cache format must describe native sections, relocations, dependencies, integrity, optional signing/trust policy, atomic publication, concurrent access and invalidation. A cache file must be validated before it is loaded; mere existence is not evidence of validity or trustworthiness.

The architecture must allow bytecode-to-native and native-to-bytecode mappings, register/stack reconstruction, live-value descriptions, exception/trap locations and safepoints. Optimized deoptimization may be implemented later, but the representation must not make it impossible.

## 14. Unified grammar definition and synthesized parsing architecture

The language definition should ideally contain one unified grammar definition from which lexical and syntactic processing are derived. The author describes the language; they should not ordinarily have to select lexer/parser algorithms manually.

The grammar definition language must be more expressive than a fixed adoption of PEG, EBNF, LL, LR, ANTLR or another existing formalism. Those formalisms and algorithms may be useful implementation techniques, but none may be imposed as the universal canonical model if doing so loses grammar semantics, ambiguity or dependencies.

The generator analyses grammar structure and synthesizes an appropriate mixture of lexical and parsing mechanisms. It may partition grammar regions and combine strategies, for example LR-style declarations, Pratt expression parsing, GLR ambiguity handling, token-tree macro parsing and contextual semantic predicates. These are examples, not a closed list or mandatory per-language assignments.

The generated implementation may be:
- An integrated character-level scanner/parser.
- A separately generated lexer and token parser.
- A hybrid with contextual or region-specific scanning/parsing.
- Another generated architecture justified by the grammar and requested capabilities.

Lexical rules should normally be inferred from the unified grammar. Explicit lexical declarations remain available where inference is insufficient. If the definition does not provide enough information to derive unambiguous lexical behaviour, generation must report the missing information or require a grammar-level declaration; it must not silently guess.

The canonical grammar representation must preserve semantics, ambiguity, lexical modes, precedence, associativity, contextual dependencies and composition information. It must not force every grammar through PEG or another restricted formalism.

### 14.1 Grammar composition and advanced language features

The grammar model must be capable of expressing and composing:
- Nested, recursive and mutually recursive grammars.
- Forked/branching parse paths and ambiguity with multiple retained valid parses.
- Grammar composition, embedding and host/guest languages (for example SQL inside a host language).
- Extensible and parameterized grammars.
- Versioned grammars, imports, reusable fragments, extensions and inheritance.
- Dynamic grammar construction where permitted at compile time.
- Incremental grammars and parsing.
- Grammar regions with different parsing strategies.
- Fork, merge, prune, deferred interpretation, semantic disambiguation and ambiguity reporting.
- Resource limits as optional policies.

Language features include operator precedence/associativity, ambiguous productions, contextual syntax, semantic predicates/constraints, preprocessors, macros, nested lexical constructs, interpolation, embedded languages, indentation sensitivity, whitespace rules, error recovery, source provenance, versioning, imports, symbol-dependent parsing and type-dependent parsing.

The model must be expressive enough to address real-world challenges such as C typedef-name ambiguity and preprocessing, C++ declaration/expression and template ambiguity, Java contextual syntax and generics, C# interpolation and patterns, Zig compile-time constructs, Rust macros/lifetimes/patterns, Python indentation and JavaScript automatic semicolon insertion.

Possible synthesized algorithms include PEG/Packrat, LL(k), recursive descent, LR(1), LALR(1), GLR, Earley, Pratt/precedence climbing, contextual parsing with semantic predicates, token-tree parsing, and incremental/error-tolerant parsing. This list is illustrative and non-exclusive.

## 15. Parser diagnostics, source locations and error recovery

A generated parser must be useful to debug from its first usable output. Therefore every generated parser must provide a minimum location-bearing failure report with:
- A file name or source identifier.
- One-based line number.
- One-based column number.
- The offending token/character location (or the best available location for the failure).
- Enough failure context to identify the parsing problem.

This is a minimum parser usability contract, not a requirement to include a full dedicated diagnostic subsystem in every generated compiler. The generator's own specification validation must likewise fail explicitly and provide actionable diagnostics.

### 15.1 Structured diagnostics and renderers

Keep diagnostic data, source mapping and presentation separate:
1. **Diagnostic data:** structured message, severity, primary/secondary locations, ranges, notes, codes and optional fix-it information.
2. **Source mapping:** source identity, offsets, line/column mapping, excerpts and provenance across generated/embedded/nested grammar regions.
3. **Renderer:** converts structured diagnostics into a configured output format.

The default renderer is Clang-style. It should support, as applicable, a file/line/column header, severity, source excerpts, caret and range indicators, related notes and multiple diagnostics. Other styles (for example GCC, MSVC, JSON or user-defined styles) may be supplied as generator-readable diagnostic-format definitions. These are examples, not a mandatory fixed set of built-ins. Users may select a renderer, provide a custom renderer definition or generate multiple output formats.

The minimum file/line/column information must remain available even when optional visual features are disabled. Lexer, parser and other generated components should use compatible structured location data. Source locations must survive grammar composition, embedded languages, parser transformations and incremental edits.

### 15.2 Automatic color detection

The default Clang-style renderer automatically detects whether color is appropriate. It considers whether output is a terminal, available color capability, redirected/log output and conventional controls such as `NO_COLOR`, `CLICOLOR` and `CLICOLOR_FORCE` where supported. Explicit user configuration takes precedence over automatic detection. Redirected output defaults to plain text without ANSI escape sequences. Color is presentation-only and must not alter diagnostic meaning or machine-readable output.

### 15.3 Error recovery

Error recovery is a supported capability of the parser-generation architecture. It is especially important when IDE/editor parsing is requested, because source is routinely incomplete or temporarily malformed during editing.

The generator should be able to synthesize and compose suitable recovery mechanisms, including:
- Panic-mode recovery using synchronization points.
- Missing-token insertion.
- Unexpected-token deletion.
- Token substitution where justified.
- Grammar-directed recovery rules.
- Explicit error productions for common malformed constructs.
- Ambiguity-aware recovery that preserves viable alternatives where practical.
- Nested recovery for expressions, statements, declarations and embedded languages.
- Recovery diagnostics describing the original error and any inserted, skipped or substituted tokens.

Recovery mechanisms must be grammar-/specification-driven, not a collection of hardcoded parser-specific hacks. Recovery must avoid cascaded or duplicate diagnostics where practical, preserve source provenance, and make recovery actions observable to tools. Resource limits and recovery budgets may be configurable.

A parser used for IDE tooling must be capable of producing useful partial syntax representations after errors. It should identify incomplete constructs and continue parsing later unaffected regions rather than abandoning the entire source file. Partial nodes and synthetic tokens must be distinguishable from source-authored nodes/tokens.

### 15.4 Incremental and IDE-grade parsing

Incremental parsing is optional for general compiler generation, but required when the user requests incremental/IDE-grade parsing or tooling that depends on it. The architecture should support reparsing affected regions, reusing unaffected syntax, tracking dependencies between grammar regions, incomplete tokens/constructs, stable source locations and stable node identities where practical.

Error recovery and incremental parsing must cooperate: an edit that temporarily makes a construct invalid must not unnecessarily invalidate or reparse the entire file. Nested and embedded grammars must preserve their boundaries and source mappings during recovery.

The following distinction applies:
- Minimum file/line/column diagnostics: baseline parser usability contract.
- Clang-style diagnostics and automatic color detection: default presentation.
- Structured diagnostics: recommended shared representation.
- Error-recovery mechanisms: supported by the parser-generation architecture.
- IDE-grade partial parsing and recovery: required when IDE parsing is requested.
- Incremental parsing: optional unless requested or required by selected tooling.
- Advanced recovery strategies: individually selectable.

## 16. Metaprogramming

Metaprogramming has two distinct contexts and they must not be conflated.

1. **Generator-side grammar/compiler metaprogramming:** grammar definitions may construct or transform grammar structures, lexical rules, productions and compiler components at generation/compile time.
2. **Generated source-language metaprogramming:** the language being compiled may define its own compile-time facilities.

Generated languages may independently select combinations of textual macros, syntax-tree/procedural macros, compile-time templates, compile-time functions/CTFE, reflection, hygienic macros, staged programming, type-level programming, source/AST/IR generation, annotations/source generators, generic instantiation, type computation, quotation/unquotation, compile-time loops/recursion/data structures and module loading.

Do not assume all languages use one macro model. Metaprogramming is optional and must be driven by the language definition. Compile-time execution is independent of the target execution backend and may use a dedicated interpreter/runtime. Sandboxing, resource limits, determinism and dependency tracking are configurable policies, not silently imposed security models. Grammar metaprogramming and source-language metaprogramming may share generic infrastructure but remain distinct contexts with distinct permissions and semantics.

## 17. Optional security models

Security is entirely optional. The generator must not impose a security model merely because it generates a compiler or runtime.

Selectable security capabilities may include memory safety, type safety, ownership/borrowing, capability security, sandboxing, process isolation, information-flow security, taint tracking, access control, effect systems, cryptographic policy integration, resource quotas, compile-time restrictions, runtime enforcement, signing, integrity verification and auditing.

Security policies should be declarative, composable, versioned and generated when selected. If a security capability is requested, its behaviour must be consistent across relevant interpreter, JIT, AOT, cached-AOT, native and hybrid execution paths. If it is not requested, no security subsystem or policy should be added by default. This optionality does not waive basic generator correctness, input validation or malformed-spec rejection.

## 18. Unified debugger, profiler and execution provenance

Debugger and profiler generation are optional, but their architecture must account for every supported representation and execution mode when requested. They must not assume that all compilers use an IR or that all execution is native.

A unified debugger may cover direct native compilation, IR-derived native code, interpreted bytecode, JIT, AOT, cached AOT and hybrid execution. It should use generated mappings between source/frontend entities, optional IR entities, bytecode entities, native entities and runtime execution identities. Mappings may be many-to-many and must account for optimized-out variables, inlining, tail calls, generated code, reconstructed variable locations, exceptions/traps and threads. Breakpoints, conditional breakpoints, stepping, variable inspection, call stacks, watchpoints where supported, and execution history when tracing is enabled are optional debugger features.

Runtime transitions (such as interpreter to JIT, deoptimization and return to bytecode) should preserve logical debugging identity and state when the selected runtime/debugger supports them. Debug adapters may be generated for native, VM, JIT, AOT, IR and hybrid execution.

A unified profiler may attribute costs to source locations, functions/call sites, instructions, IR transformations, native hardware counters, interpreter dispatch, JIT compilation/optimization, AOT compilation, cache hits/misses, allocations/GC where applicable, threading/synchronization and runtime transitions/deoptimization. Samples/events should retain logical function identity while recording the actual representation, executable version and execution engine.

A common provenance model should link source identity to frontend symbols/compiler entities and, when present, IR, bytecode, native entities and runtime execution identity. It must survive optimization, linking, caching, loading, JIT generation and deoptimization. IR-less paths must work with absent IR identity rather than manufacturing one.

Hardware-assisted debugging and profiling facilities are subject to the same accessibility rules as other hardware capabilities. Physical presence of performance-monitoring counters, debug registers, hardware breakpoints/watchpoints, trace units, sampling facilities or processor context facilities does not imply that generated user-space tools can access them.

When a hardware debugging or profiling facility is inaccessible because of OS policy, privilege restrictions, virtualization or platform limitations, the generator must by default generate and select a software-based implementation of the requested debugging or profiling functionality where its semantics can be provided. It may instead use an accessible OS-, kernel-, hypervisor- or platform-mediated interface when suitable. Examples include software breakpoints or instrumentation when hardware breakpoints are unavailable, compiler/runtime instrumentation or software event sampling when hardware performance counters are inaccessible, and software tracing when processor trace facilities cannot be controlled.

Software fallbacks must preserve the requested observable debugging/profiling contract as far as possible, while explicitly representing limitations such as sampling precision, timing overhead, unavailable hardware events, inability to observe external/native code, or inability to stop/inspect a protected process. The generator must not claim hardware-level precision or coverage from a software implementation. If a requested measurement or debugging operation cannot be implemented through any accessible mechanism, it must report that limitation. Explicit user constraints requiring a particular hardware facility or forbidding software substitution take precedence.


## 19. Optional developer tooling and editor integrations

Developer tooling is part of the generator's possible output ecosystem, not a mandatory part of every generated compiler. Optional tools include LSP servers, DAP/debug adapters, indexers, linters, formatters, documentation generators, REPLs, debuggers, profilers, disassemblers, test runners, build/test integrations and language-specific editor extensions.

When requested, an LSP may provide completion, diagnostics, hover, go-to-definition, references, rename, signature help, semantic tokens, document/workspace symbols, code actions, formatting, folding, inlay hints, call hierarchy and type hierarchy. It should reuse generated frontend, parser, source mapping and semantic infrastructure rather than duplicate language implementation logic.

Editor integrations may target Neovim, VS Code, Emacs, IntelliJ, Eclipse, Sublime, Zed and generic LSP/DAP clients. Examples include:
- Neovim: LSP setup, Tree-sitter grammar/queries where selected, completion, DAP configuration, formatter/linter integration, build commands and snippets.
- VS Code: extension, language contributions, LSP client, debug adapter, tasks, test explorer, code actions, profiling and disassembly integration.
- Other editors: generated adapters and configuration using their supported extension interfaces.

The compiler/build driver, assembler/linker where applicable, runtime/loader, CLI diagnostics, source maps and test/execution utilities are generated only when needed by the requested purpose and execution definition. No editor, LSP, DAP, debugger or profiler frontend is mandatory for compiling, linking or executing a program.

## 20. Optionality and dependency-resolution acceptance tests

The generator must demonstrate that optionality is real, not merely described:
- A language-only definition with no execution definition selects validation mode.
- A validation-only request does not generate an executable runtime or unrelated compiler stages.
- A requested component set generates only explicit selections and genuine dependencies.
- Security, semantic analysis, type checking, optimization, diagnostics beyond the baseline, metaprogramming, debugger, profiler and IDE tooling are absent unless selected or required.
- Native-only generation does not require bytecode infrastructure.
- Bytecode-only generation does not require native code generation.
- IR-less compilation does not construct a hidden persistent/general-purpose IR.
- Multiple frontends, middle ends and backends compose through declared representation contracts.
- Unified grammar synthesis can choose integrated, split or hybrid lexical/parsing implementations without changing generator source for each language.
- Parser diagnostics always retain minimum file/line/column locations.
- IDE parsing can recover and return partial syntax for malformed/incomplete source when requested.
- Diagnostic renderers and color policy can be changed through generator-readable definitions/configuration.
- Security policies, when selected, are reflected consistently in all applicable execution strategies.
- Debug/profiling provenance works with both IR and IR-less paths.

These tests complement the component-specific generation acceptance criteria in Section 7. They must be implemented as conformance tests as the relevant generator capabilities become available; documenting them does not imply they are already implemented.

## 21. Specification-generated virtual memory and PTE systems

Virtual memory is an independently optional generated capability. When selected, the generator must be able to describe and generate hardware-backed, software-managed, and hybrid virtual-memory systems. These are not mutually exclusive global modes: one generated system may combine hardware translation with software allocation, policy, fault handling or emulation.

The specification model must be capable of describing, where applicable:
- Page-table entry (PTE) fields, bit layouts, encodings, flags and validity rules.
- Page sizes, huge pages, alignment and address-space widths.
- Flat, multi-level, hierarchical, inverted or other page-table organizations.
- Virtual-to-physical translation, address-space identifiers and translation contexts.
- Read, write, execute, privilege, cacheability and other access permissions.
- TLB structure, lookup, invalidation, tagging and management policies.
- Page allocation, reclamation, reservation and backing-store relationships.
- Mapping, unmapping, remapping, shared/private mappings and copy-on-write.
- Demand paging, lazy allocation, swapping or backing-store policies where selected.
- Page-fault classification, dispatch, resolution, propagation and unrecoverable-fault behaviour.
- Hardware MMU integration, software-managed translation, emulation and virtualization interfaces.

PTE layouts, address-translation rules, permission semantics, fault causes and hardware register interactions must be specification-defined. The generator must not assume a particular processor's PTE bit assignments, page-table depth, page size, MMU register layout or fault semantics. Target-specific hardware interfaces must be supplied by the relevant architecture/platform specification.

The generated design must permit responsibilities to be divided between hardware and software at the level of individual mechanisms. Examples include hardware page walks with software-managed page allocation; hardware permission enforcement with software mapping policy; software translation over a physical address space; or hardware-assisted translation with software-managed TLB invalidation and page-fault resolution.

A software-managed implementation must remain possible on targets without a hardware MMU. A hardware-backed implementation must describe the hardware contract and generate the software integration required by the selected environment. A hybrid implementation must state which layer owns each operation and how transitions, synchronization and failures are handled.

Virtual memory must not be imposed on environments that do not request it. If selected, its dependencies (for example a physical-memory provider, address-space model, trap/fault interface or page allocator) must be declared and resolved explicitly. Hardware support, software support and hybrid composition are capabilities to validate, not assumptions inferred from a target name.

## 22. Specification-generated exception and trap runtimes

Exception handling is an independently optional generated capability. The generator must support hardware-based, software-based and hybrid exception mechanisms, including combinations in which hardware detects or enters a fault while generated software performs classification, propagation, unwinding, cleanup and recovery.

The specification model must be able to describe, where applicable:
- Exception and fault types, identities, payloads, metadata and hierarchies.
- Exception creation, propagation, matching, handling, rethrow and chaining.
- Handler selection, nesting, scope and propagation boundaries.
- Stack unwinding, frame descriptions and register/context restoration.
- Cleanup, destructor, finally and defer execution, including ordering guarantees.
- Typed and untyped exception models.
- Table-based, stack-based, zero-cost, setjmp/longjmp-like or other specified handling mechanisms.
- Processor exceptions, traps, interrupts and hardware fault entry/return contracts.
- Software-generated exceptions and runtime faults.
- Foreign-function interfaces and interoperability with native or foreign exception mechanisms.
- Source locations, generated-code mappings and debugging/unwinding metadata.
- Unhandled-exception policy, termination and recovery behaviour.

The model must distinguish language-level exceptions, processor exceptions/traps, and operating-system signals or faults. They are different mechanisms with different origins and contracts. Specifications may define adapters or interoperability between them, but the generator must not silently equate them.

Hardware and software responsibilities must be independently describable and composable. For example, hardware may provide trap entry and saved processor context while software performs handler matching and stack unwinding; software may implement all language-level exception semantics over a simple VM; or a hybrid may use hardware-supported unwind/context facilities with generated language-specific cleanup and propagation logic.

The selected exception model must define its observable semantics, including handler matching, propagation, cleanup order, nested failures, rethrow/chaining, foreign boundaries and terminal behaviour. The generator must not hardcode a single exception ABI, unwind format, processor trap model or operating-system signal policy.

Exception handling is optional. A runtime without exceptions must not acquire an exception subsystem by default. When requested, dependencies such as unwind metadata, stack/frame descriptions, trap entry, runtime support or foreign ABI adapters must be declared and resolved. A selected exception model must be integrated consistently with every requested interpreter, VM, JIT, AOT, native and hybrid execution path.

## 23. Hardware/software composition and acceptance tests for memory and exceptions

Virtual-memory and exception specifications must support composition at mechanism granularity rather than forcing a single hardware/software choice. For each operation or responsibility, a specification must be able to identify the provider (hardware, generated software, external platform service or a declared combination), its interface, required capabilities, ownership and failure behaviour.

The generator must validate that the selected composition is implementable for the declared target/environment. Missing hardware facilities may be replaced by software only when the specification provides a valid software implementation; the generator must not silently substitute different semantics. Hardware-assisted paths must declare required features and provide a defined fallback only when one is explicitly specified.

Conformance tests must eventually demonstrate:
- A software-managed virtual-memory implementation on a target without a hardware MMU.
- A hardware-backed implementation with specification-defined PTE layouts and translation rules.
- A hybrid implementation that assigns translation, allocation, permissions and fault handling across hardware and software.
- Different page-table/PTE layouts generated from different specifications without generator-source changes.
- Software-only exception propagation and unwinding.
- Hardware trap entry integrated with software exception handling.
- A hybrid exception implementation using hardware context capture and generated software handler/cleanup logic.
- Distinct treatment and explicitly specified adaptation of language exceptions, processor traps and OS signals.
- Consistent selected memory and exception semantics across the requested VM/interpreter, JIT, AOT, native and hybrid paths.
- No virtual-memory or exception subsystem when neither capability is selected.

These are generation acceptance requirements, not claims that the corresponding implementations already exist.

## 24. Hardware capability accessibility and operating-system boundaries

Physical hardware support does not imply that a generated component can access or control that hardware. Capability resolution must account for the execution privilege level, operating system, kernel policy, hypervisor, firmware and platform interfaces through which a facility is exposed.

For every hardware facility used by a generated component, specifications and target/environment capability descriptions must distinguish at least:
- **Physically present:** the processor or platform implements the facility.
- **Architecturally supported:** the current execution architecture defines the facility and its operations.
- **Directly accessible:** the generated component's execution context has permission to perform the required operations.
- **Privileged:** access requires a privilege level, kernel mode, monitor mode or other execution context the component does not possess.
- **OS-mediated:** the facility is available only through a system call, device interface, kernel driver, ioctl or another operating-system-defined service.
- **Hypervisor-/platform-mediated:** access is provided through a hypervisor, firmware, monitor, paravirtual interface or platform service.
- **Restricted or unavailable:** policy, configuration, virtualization or the environment prevents the required operation.

These states are not interchangeable. A CPU feature flag or hardware enumeration result is insufficient evidence that user-space code may execute privileged instructions, read/write control registers, access physical addresses, modify page tables, invalidate privileged translation structures or install processor exception handlers.

### 24.1 Access contracts and execution contexts

A hardware capability specification must declare the operations required, the execution context in which each operation is legal, and the interface through which the generated component obtains access. It must describe privilege requirements, calling conventions, inputs/outputs, state ownership, synchronization, error results and lifecycle constraints where applicable.

The target/environment model must describe relevant contexts such as user mode, kernel mode, hypervisor/monitor mode, firmware and bare-metal execution. It must also describe the OS and platform interfaces available to the generated program. The generator must not infer permission from hardware presence or assume that a hosted process can perform kernel-only operations.

When a facility is kernel-only, generated user-space components must use a declared kernel/platform interface, cooperate with a separately generated or supplied privileged component, select an explicitly specified software implementation, or report the requested capability as inaccessible. The generator must not emit privileged operations into an unprivileged artifact and claim the capability is supported.

### 24.2 Virtual memory and PTE access

MMUs, page tables, PTEs, TLBs and physical-memory controls commonly have privileged ownership. The specification must distinguish:
- Hardware page walking performed by the MMU.
- Software construction or modification of page tables by a privileged kernel/monitor.
- User-space requests to map or change memory through OS services.
- Kernel/driver interfaces that expose a limited subset of mapping or translation operations.
- Software-managed address translation wholly within an address space controlled by the generated runtime.
- Bare-metal or kernel execution where the generated component is explicitly granted direct control.

A user-space runtime must not assume it can read physical PTEs, write page-table memory, obtain physical addresses, configure MMU registers or invalidate global/privileged TLB entries. If these operations are required, the target/environment specification must provide an accessible privileged service or the generator must report the dependency as unavailable. OS mapping APIs do not imply arbitrary PTE visibility or control.

The generated virtual-memory implementation must identify which layer owns page tables, physical-page allocation, mapping policy, permission enforcement, fault dispatch and TLB maintenance. It must model the actual interface contract and limitations rather than treating a kernel-mediated mapping request as direct MMU access.

### 24.3 Exception, trap and fault access

Processor exception vectors, trap configuration, interrupt masks, privileged status registers and low-level context capture may likewise be kernel-, hypervisor- or firmware-only. A user-space exception runtime may implement language-level exceptions entirely in software while relying on the operating system to deliver signals or fault notifications. It must not assume it can install hardware exception handlers, inspect unrestricted processor context or return directly from a processor trap.

Specifications must describe the available delivery and handling path, including OS signal/exception APIs, runtime callbacks, kernel/driver interfaces, hypervisor exits or direct privileged trap entry where permitted. The distinctions between a processor event, its OS-mediated notification and a language-level exception must remain explicit. Interoperability adapters must respect the ownership and recovery rules of each layer.

### 24.4 Capability resolution, fallbacks and acceptance tests

Capability detection and resolution must evaluate both hardware presence and effective accessibility in the actual execution environment. It must consider privilege, OS policy, available interfaces, virtualization and runtime restrictions. Where access is dynamic or can be revoked, the generated implementation must define how it detects and handles loss of access.

When a hardware facility is present but inaccessible to the generated component because of OS policy, privilege boundaries, virtualization or platform restrictions, the default resolution policy is to generate and select a software implementation of the requested capability. The user must not have to request this ordinary fallback explicitly. For example, inaccessible page-table management should lead to a software-managed virtual-memory implementation where its semantics can be provided; inaccessible MMU controls should lead to software address translation where applicable; inaccessible processor exception handlers should lead to software exception handling using available OS-delivered fault notifications where necessary; and inaccessible hardware-assisted unwinding should lead to software-based unwinding.

The resolver may also use an available OS-, hypervisor- or platform-mediated interface when that is the appropriate accessible implementation. It must evaluate the actual accessible mechanisms and choose a valid implementation that preserves the requested observable semantics and constraints. The generated component must not claim to provide hardware-level properties that a software substitute cannot reproduce (for example, hardware-enforced isolation, physical address control or privileged fault interception). Any semantic or capability difference must be represented explicitly.

This automatic fallback applies when the hardware path is inaccessible, not as permission to silently change the language or runtime contract. If no accessible software or mediated implementation can satisfy the requested semantics, the generator must report the precise inaccessible operation and the unsatisfied requirement. An explicit user constraint requiring a particular hardware facility or forbidding software substitution takes precedence and must cause a clear resolution failure when it cannot be met.

Conformance tests must eventually demonstrate:
- A hardware facility that is present but inaccessible to user space is not reported as directly usable.
- A kernel-mediated implementation uses only its declared OS interface and does not access privileged registers or PTEs directly.
- A user-space virtual-memory runtime does not assume arbitrary physical-page or PTE access merely because the processor has an MMU.
- A bare-metal or kernel-mode target can use direct hardware operations when its execution-context specification grants access.
- Processor traps delivered through an OS interface are distinct from direct privileged trap handling and language exceptions.
- Explicit software or mediated fallbacks are selected when direct access is unavailable, and no fallback is invented when none is specified.
- Capability restrictions and unavailable interfaces produce actionable resolution errors before generation or execution.
- Runtime permission failures and revoked/unavailable services follow specified failure behaviour.

This access model applies to all generated hardware-dependent components, not only virtual memory and exception handling. Device access, performance counters, timers, executable-memory transitions, cache maintenance, debug registers and other privileged facilities must likewise distinguish physical presence from effective accessibility.

### 24.5 Capability resolution and implementation selection

### 24.5.1 Software-first implementation and optional native acceleration

Unless a specification explicitly requires a different provider or execution model, the default generated implementation strategy is **software-first, native-accelerated**. The generator must produce a complete software implementation that establishes the component's baseline behaviour and semantics. It may additionally generate or select native acceleration when the target, execution context and toolchain provide a suitable, accessible and safe mechanism.

Here, native acceleration also means generating native implementations of the software components themselves, not merely replacing individual operations with hardware instructions. Where the generated toolchain is hosted on a native target, its selected software mechanisms should themselves be emitted or compiled as native code and optimized/inlined where appropriate. This includes software security enforcement and checks, runtime support, interpreter/JIT machinery, memory and exception mechanisms, debugging/profiling support, and other selected software components. The JIT implementation is itself software and should have a native implementation when the host/toolchain target supports it. This is distinct from the JIT's separate responsibility of generating native code for the user's program.

This must not be confused with requiring every generated program to become native code. A bytecode VM may execute the generated program directly as bytecode, without generating native code for that program; in that configuration, native-code generation for the program can be bypassed entirely. The VM implementation may itself be compiled natively as part of a hosted runtime, but a pure VM execution target is not required to have a native-code backend or JIT. Specifications and generated artifacts must distinguish the execution representation of the user's program from the implementation representation of the compiler/runtime components that execute it.

Native acceleration may include compiler intrinsics, inline native instructions, generated native routines, vector or other processor facilities, hardware-assisted operations, or other target-specific acceleration mechanisms. Native inlining is an optimization opportunity, not a requirement for correctness and not a reason to make the software implementation incomplete. The generated software path must remain usable when acceleration is unavailable, inaccessible, unsupported by the compiler/toolchain, disabled by policy, unsafe to establish, or unsuitable for the current execution context.

The generator should prefer this model for optional hardware-dependent facilities and generated subsystems generally:
- Generate the software implementation as the semantic baseline.
- Generate native-accelerated variants only when supported by authoritative target information, safe capability information, explicit configuration or another declared resolution strategy.
- Use safe, documented runtime detection only when it is useful and appropriate; runtime probing is not required to select the software baseline.
- Where dispatch is needed, generate a safe selection mechanism that can choose an accelerated implementation without making startup or ordinary execution depend on a risky probe.
- Permit compile-time or deployment-time selection when runtime detection is unavailable, unsafe or unnecessary.
- Retain a software path for fallback unless the specification explicitly forbids it or the requested contract cannot be implemented in software.
- Ensure accelerated and software variants satisfy the same specified observable contract, including edge cases, error behaviour, state transitions and memory-ordering requirements where applicable.
- Expose differences that cannot be made equivalent as explicit capability or contract differences; never silently claim that an accelerated variant preserves guarantees it cannot provide.

This policy does not mean every operation can be meaningfully or efficiently implemented in software. If a requested capability fundamentally requires hardware or privileged platform support—for example, hardware-enforced isolation, direct physical-memory control, privileged trap interception or a required device operation—the specification must express that requirement. The generator must not replace it with a software approximation that falsely claims equivalent guarantees. If the requirement is not met, generation or execution must fail clearly.

The policy also does not require native inlining specifically. Inlining is one possible acceleration technique; the generator may use an out-of-line native routine, OS/platform-mediated service, vectorized implementation, JIT/AOT specialization or another declared mechanism when more appropriate. The software implementation remains the correctness baseline unless the specification explicitly defines otherwise.

### 24.5.2 Optional inlining of generated software mechanisms into native code

The generator must distinguish between (a) compiling a software component itself into native code and (b) embedding that component's implementation directly into other generated native code. The latter is **optional software-mechanism inlining** and must be independently selectable through specifications, optimization policies or generation options. It is not implied merely because native implementations are available.

When enabled and semantically valid, the generator should be able to inline or specialize the actual generated implementation of a software mechanism into the native code that uses it. This includes mechanisms such as software PTE/address-translation checks, bounds and permission checks, software security enforcement, exception checks, memory-management operations, instrumentation and runtime support. The generated machine code should perform the required mechanism directly rather than unconditionally branching out of JIT-generated code into a VM/interpreter dispatcher and then calling a separate software implementation for that operation.

For example, if a VM provides software-managed PTE validation and a JIT compiles a memory access, an enabled inlining policy may embed the generated PTE lookup, permission validation and required checks directly into the JIT-compiled access sequence. It should not have to leave the JIT code, enter the VM dispatch loop, and then call the PTE implementation merely because that implementation was originally expressed as a VM/runtime component. The exact operations and data layout still come from the virtual-memory and PTE specifications; this requirement does not prescribe a fixed PTE format or algorithm.

This also applies when the selected execution environment includes a **user-space kernel**: a kernel implementation executing as ordinary user-space code in the host process, such as a runtime that provides guest address spaces, guest memory, virtual page tables/PTEs, syscall services and other kernel-like facilities without executing in the host kernel. Its implementation remains a distinct generated or supplied native component; it is not the VM interpreter merely because it manages a virtual machine or guest.

When JIT or AOT compilation targets this environment, generated native code must be able to:
- Inline or specialize guest-memory translation, virtual PTE lookup, permission checks, address validation, guest-memory access and other user-space-kernel mechanisms directly into the generated code wherever the specification, optimization policy and correctness constraints permit.
- Call a separately compiled user-space-kernel implementation directly through its declared native ABI when inlining is unavailable, undesirable or disabled.
- Implement guest syscall entry and dispatch as a direct native call to the user-space-kernel syscall entry point, with the specified syscall ABI, argument/result mapping, state transitions and error semantics. The generated code must not return to the VM/interpreter merely to dispatch a guest syscall or invoke the user-space kernel.
- Preserve a genuine distinction between a guest syscall handled by the in-process user-space kernel and a host OS syscall that crosses the host user/kernel boundary. Either may be needed by an operation; the declared service/provider contract determines which one is used.

For example, a JIT-compiled guest load may contain the generated guest virtual-address translation, PTE permission validation and guest-memory access sequence inline. A guest `write` syscall may issue a direct call to the user-space kernel's generated `write` entry point; that entry point may itself perform guest descriptor lookup and buffering in native code, then use a host library call or host kernel syscall if its implementation requires host I/O. Neither the guest memory operation nor the guest syscall should require an intermediate JIT-to-VM/interpreter exit just because the user-space kernel is a separately modelled component.

AOT-generated code must follow the same direct-call and inlining rules where statically resolvable. Dynamic linking, runtime-selected providers, patchability, instrumentation, synchronization, state visibility, safepoints, exceptions, debugging and profiling may require an out-of-line native call or a controlled slow path; they do not justify routing through the VM by default. If an operation cannot safely be inlined, call its native user-space-kernel entry point directly. If a required operation cannot be implemented through either a valid inline path or direct native call, report the incompatibility rather than silently routing it through interpreter dispatch.

Inlining must be optional at suitable granularities, which may include per mechanism, call site, generated component, compilation tier, target or deployment profile. When disabled, the generated native code may call a separately compiled native implementation through a declared ABI or runtime interface. Such a call must not be confused with a mandatory transition into the VM interpreter: the software mechanism can remain a normal native routine even when it is not inlined. Where the user's program is intentionally executing only as bytecode in a pure VM, no native-code inlining is required for that program; the VM may invoke its software implementation through its ordinary execution model.

The generator/JIT must have enough semantic and implementation information to inline the mechanism correctly, rather than copying opaque source text or relying on handwritten special cases. Generated inline forms and out-of-line forms must derive from the same component specification or canonical implementation representation. The policy must account for dependencies, calling conventions, data layout, memory ordering, synchronization, state ownership, exceptions/traps, safepoints, deoptimization and debug/source provenance as applicable. Inlining must preserve the specified observable behaviour and security guarantees. If a mechanism cannot safely be embedded in a particular context, the generator must retain a valid out-of-line path or report the incompatibility; it must not silently omit checks.

In this document, **VM exit** has a deliberately narrow meaning: a transition from JIT-generated code back into the VM or bytecode interpreter for execution or dispatch. It does not mean a hardware virtualization VM-exit, hypervisor exit, CPU privilege transition, system call, processor trap, or ordinary call to a native runtime routine. Those are distinct mechanisms and must be described using their own terms.

The scope of JIT boundary-avoidance includes VM services and operations that would otherwise force JIT-generated execution to leave the compiled path and re-enter the VM/interpreter. Examples include PTE or software address-translation checks, permission and security checks, VM-managed register operations, system-call or trap handling when currently routed through interpreter dispatch, allocation and garbage-collection slow paths, exception dispatch, synchronization, instrumentation callbacks and other VM/runtime services. Such a fallback can be expensive because it may require leaving optimized native code, materializing VM state, entering interpreter dispatch, executing the operation there and restoring or redispatching execution. Where legal and semantically valid, generate the operation directly or inline/specialize its implementation in JIT code so that it does not needlessly return to the interpreter.

A JIT-generated operation may still need to perform a real system call, trigger or handle an architecturally required trap, call a native runtime routine, or cross a privilege boundary. Those events are not themselves VM exits under this definition. The optimization target is to avoid the additional JIT-to-VM/interpreter round trip around them when the required operation can be issued or handled directly from JIT code.

This policy also explicitly covers **VM registers and VM-visible machine state**, not only physical processor registers. A generated JIT path should be able to read, write and operate on the VM's virtual general-purpose, floating-point/vector, status/flag, control, local, stack-pointer, frame-pointer and other specification-defined registers without leaving JIT code to enter the interpreter or VM dispatcher for each access.

The generator may map VM registers to host registers, keep them in allocated native registers, access VM register storage directly, or emit specialized inline loads/stores and operations. Native-register allocation may promote VM registers into host registers as their **primary representation** for a compiled region, rather than merely caching copies. It may eliminate redundant VM-register storage and loads/stores, coalesce compatible VM registers, rematerialize values, and apply the target's normal register-allocation and optimization techniques. Where VM semantics and observability requirements allow, a VM register need not have a continuously materialized memory slot while JIT code executes. Register pressure may require spilling VM values to a defined frame or VM-state location; spill/reload placement and representations must preserve exact VM semantics.

The VM specification and generated execution model must preserve register widths, value types, aliasing, register banking, calling conventions, visibility, ordering and instruction-level effects. Mapping and promotion must coordinate with register allocation, spilling, safepoints, deoptimization, exceptions, calls into non-inlined runtime code, debugging, profiling, asynchronous observation and thread/context switches. At every required observation or transition point, live VM state must be materialized, reconstructed or otherwise made consistently observable, and modified state must be reloaded or reconciled as specified. Debuggers and profilers must be able to recover correct VM register values even when held only in host registers or optimized away; generate the necessary location and reconstruction metadata. Externally observable or volatile VM registers must obey their visibility contract and must not be represented by stale private copies.

For a **pure VM/interpreter execution mode**, JIT code generation is disabled. Consequently, JIT-specific VM-register promotion, mapping into host registers, register inlining and JIT boundary-avoidance transformations do not apply and must not be generated as execution requirements for that mode. The interpreter implements the specified VM-register semantics through its ordinary VM execution state and generic interpreter mechanisms. The host compiler may of course optimize the interpreter implementation itself using normal native compiler optimizations; that is not promotion of the interpreted program's VM registers into JIT-managed host registers. The VM specification must define its register model—including whether it is stack-based, register-based or hybrid—and the generator must not assume that every VM has a physical or fixed register file. When JIT mode is enabled, VM-register promotion and inlining are independently configurable and must remain semantically equivalent to the interpreter path.

Register access is also within scope. Where architecturally legal and permitted in the current execution context, generated native code should be able to access processor registers directly using native instructions or compiler intrinsics, rather than routing each access through a VM dispatcher, generic runtime helper or avoidable abstraction boundary. This includes general-purpose and floating-point/vector registers, status/flags, control or system registers, debug/performance registers and architecture-specific register files, subject to their distinct privilege and access rules.

The generator must distinguish ordinary registers directly available to the generated code from privileged, restricted, virtualized, OS-owned or otherwise mediated registers. It must never inline an access that is illegal at the current privilege level or bypasses OS/hypervisor ownership. For inaccessible registers, use a declared OS/platform service, a permitted paravirtual interface, cached/supplied state where semantically valid, or a software fallback; if none preserves the required contract, report the limitation. Runtime register access must not be speculatively probed through fault-inducing instructions. Direct register access, save/restore, clobber rules, calling conventions, synchronization and memory-ordering effects must be represented in the target and operation specifications.

Where register access is mediated but frequent, the generator may specialize the user-space preparation and result handling, batch multiple operations through a declared interface, or maintain a valid software shadow/cache when the specification permits it. Such transformations must preserve visibility, ordering, context-switch, signal/interrupt, thread and virtualization semantics. A software shadow must never be presented as the live architectural register state when it can become stale or when external agents can modify the real state.

Where the semantics and platform contract permit, the generator should be able to specialize, inline, fuse or otherwise lower the required work into the JIT-generated native path so that it avoids an unnecessary VM exit, interpreter re-entry, generic dispatcher call or other avoidable boundary crossing. This may include emitting a direct native sequence, inlining a generated wrapper, using a fast path with a slow-path transition only when necessary, or generating a specialized call sequence to the OS/platform interface. The objective is not to eliminate transitions that are architecturally or semantically required; it is to avoid transitions introduced solely by generic implementation layering when the required operation can safely be performed directly or through a cheaper valid path.

System and runtime services must be modelled from the perspective of a **user-space native host**. Generated compiler/runtime/JIT code executes as ordinary user-space code under the host OS. It may generate, own and optimize its own user-space implementations, but it does not control the host kernel, acquire kernel privileges by assumption, or treat kernel-owned facilities as directly accessible. Any operation requiring kernel authority must use an explicitly specified host OS interface.

Distinguish these provider classes:

- **Generated or supplied user-space implementation:** functionality implemented entirely in user space, either by generated native code or by a declared host user-space library/runtime interface. This may include algorithms, bookkeeping, validation, caching, software address translation, VM state management and other services whose contracts can be satisfied without kernel authority. Where valid, the generator may inline or specialize the implementation directly into JIT code, or call it through a native user-space ABI. It must not imply that a software implementation provides kernel-enforced protection or other guarantees it cannot provide.
- **Host-provided user-space service:** a documented service exposed to the process by the host environment, such as an eligible VDSO routine, shared data interface, or user-space library wrapper. Such a service may perform an operation without a syscall on that particular path. The generator may call or inline/specialize it where its interface and ABI permit. It must not assume that VDSO covers every operation, that every host provides the same service, or that a host service has semantics identical to a kernel syscall.
- **Kernel syscall through the user/kernel ABI:** an OS-defined interface through which user-space code requests a kernel operation. The generator may emit the syscall instruction or platform-defined mechanism directly from JIT-generated code, including argument/register setup, ABI constraints, clobbers, result and error handling, and required wrapper logic. The kernel transition and kernel enforcement remain. The avoidable overhead is returning to the VM/interpreter merely to dispatch, prepare or wrap the syscall.

A language or runtime may also declare its own **user-defined syscall/service interface** and bind each declared operation to an existing host implementation. In this context, “syscall” names the language/runtime-visible operation; it does not imply that the implementation must be a kernel system call. For example, a language may declare `write(handle, buffer, length)` and forward it to a documented host C-library `write` function, a genuinely available host user-space service, or the OS kernel's `write` syscall ABI. It may declare `malloc(size)` and forward it to the process's host allocator (for example, the C runtime's `malloc`) rather than generating a new allocator. The same mechanism must support arbitrary user-declared operations and host bindings, not just these examples.

Such a binding must explicitly describe the target operation and provider: symbol or syscall identity, provider class, target OS/architecture/ABI, calling convention, argument and result mapping, register/stack usage, clobbers, error and return-value translation, ownership and lifetime rules, and any required wrapper or adaptation. It must also declare whether the binding is a direct native function call, a host user-space service call, or a kernel ABI invocation. A user-defined language-level syscall can therefore be implemented as a direct call to a host library function, a call to an eligible VDSO/service entry, or a direct kernel syscall sequence, as appropriate. Generated JIT code may emit that call or syscall directly when legal; it must not return to the VM/interpreter merely to perform language-level dispatch or wrapper work that can validly be generated inline.

Provider selection is per operation and per target environment. Do not assume that a function is available through VDSO merely because it is an OS service: VDSO exports only a limited set of host-defined interfaces, and ordinary operations such as `write` are commonly exposed through a user-space library wrapper and/or a kernel syscall rather than a VDSO entry. Likewise, `malloc` is ordinarily a user-space allocator API, not a kernel syscall; its implementation may itself request memory from the OS through mechanisms such as `brk` or `mmap`. The generator must preserve the chosen provider's actual contract rather than treating these layers as interchangeable. If the requested provider is unavailable, it may select another provider only when the specification explicitly permits that alternative and the alternative satisfies the declared semantics; otherwise it must report the missing capability.

For **OS-targeted native compilation**, direct kernel syscalls are a normal first-class code-generation option, not an exceptional fallback that requires a security subsystem or a VM. When the selected OS/architecture ABI exposes a syscall interface and the language/runtime binding requests that provider, the native backend must be able to generate the appropriate syscall instruction or platform-defined sequence directly, with the required syscall number, argument placement, clobbers, result/error convention and ABI-prescribed details. This applies to ordinary ahead-of-time/native output as well as JIT-generated native code.

The absence of an optional compiler/runtime security model must not cause the generator to insert a security subsystem, mandatory policy layer, interpreter dispatch, or VM-mediated syscall wrapper. It also must not prevent direct syscall generation. The generated program still runs under the host OS's ordinary user/kernel privilege boundary: the syscall instruction enters the kernel as defined by the OS ABI, and the OS continues to enforce its own rules. “No security model” means no additional optional security model is imposed by the generated toolchain; it does not mean bypassing OS permissions, syscall validation, privilege checks or kernel enforcement.

When the same operation is executed by JIT-compiled code, the JIT must be able to place the direct syscall sequence in the generated native code at the call site (or use an equivalent direct native call to a declared host service). It must not exit to the VM/interpreter merely to look up the operation, marshal arguments, invoke a generic syscall dispatcher, or translate the result when those steps can be generated correctly in native code. The actual syscall's kernel transition remains necessary; the avoidable transition is JIT-to-VM/interpreter dispatch. This direct path must work even when no VM exists in the selected compilation architecture. A VM may provide an alternative execution path for bytecode configurations, but it is not a prerequisite or mandatory intermediary for OS-level native compilation.

The generator must select only a provider that is available and valid for the target OS, architecture, ABI, process context and requested operation. Preserve each provider's documented semantics, permissions, validation, error behaviour, memory and synchronization rules, signal/cancellation behaviour, lifecycle and security constraints. These provider classes are not interchangeable merely because they expose similarly named operations. Use a user-space implementation when it fully satisfies the requested contract; use a host service or kernel syscall when its contract is required or preferable; and report a limitation rather than silently substituting different semantics when no valid provider exists.

All generated and host user-space implementations must operate within the process's actual user-space authority. Direct invocation, inlining, specialization or code generation is not authorization to bypass required checks, OS policy, kernel mediation, privilege boundaries, isolation or access control. A user-space implementation must not claim kernel-enforced guarantees it cannot provide. Conversely, the existence of a kernel implementation does not require routing through the VM/interpreter: JIT code may issue the documented syscall directly when permitted. A processor trap or hypervisor exit required by the architecture or security model cannot simply be removed; avoid only unnecessary software dispatch around it, or use a declared mediated fast path when the contract permits.

For operations with both common and exceptional cases, prefer generated fast-path/slow-path structures where valid: keep the frequent, safe work in JIT-generated code and enter a runtime, VM, kernel or hypervisor path only when a condition genuinely requires it. The slow path must preserve all required checks, state and recovery semantics. The generator must specify which boundary crossings are mandatory, which are optional implementation artefacts, and which can be replaced by an equivalent declared mechanism. It must not assume that a boundary is removable merely because the operation has a software implementation.

This JIT boundary-avoidance optimization applies only when JIT-generated code is executing. It concerns avoiding unnecessary transitions from that code back into the VM/interpreter. It may cover JIT implementations of VM/runtime services, memory/security enforcement, exception handling, instrumentation and operations such as system calls or traps that would otherwise be delegated through interpreter dispatch. It does not eliminate a system call, architecturally required trap, native runtime call, or privilege transition that the operation itself requires. Pure VM/interpreter mode has no JIT execution path and therefore does not use this optimization. Configure JIT boundary avoidance independently from ordinary function inlining; users may disable it for code size, observability, patchability, security auditing, compatibility or other reasons.

Conformance tests and performance validation must verify both correctness and the intended execution path: when enabled and legal, JIT operations avoid unnecessary JIT-to-VM/interpreter transitions; required system calls, traps, native calls and privilege/security transitions remain intact; disabled JIT configurations retain valid interpreter/out-of-line paths; pure VM mode remains an interpreter-only execution mode without JIT register promotion or JIT boundary-avoidance; fast and slow paths preserve semantics; and generated metadata/debugging/profiling remains coherent across any remaining transitions.

Inlining policy must also account for code size, compile time, instruction-cache pressure, register pressure, duplication, patchability and runtime update requirements. The user may prefer smaller code or centralized updateability over inlining. These are policy/optimization decisions, not semantic changes. Generated artifacts should make the selected policy inspectable and reproducible.

Conformance tests must verify that:
- An enabled JIT inlining policy emits the selected software mechanism into the generated native code path, without an unnecessary VM-dispatch transition for that operation.
- A disabled policy uses the specified out-of-line implementation or the selected bytecode execution path.
- Inlined and out-of-line forms preserve the same required semantics, checks and security guarantees.
- Inlining cannot remove, weaken or bypass required PTE, permission, bounds or security checks.
- Inlining is rejected or falls back safely when ABI, state, synchronization, exception, safepoint or deoptimization constraints cannot be satisfied.
- Pure VM execution remains valid without generating native code for the user's program.

Conformance tests must verify that:
- The default generated artifact has a functioning software implementation without hardware probing.
- Disabling native acceleration does not change the specified observable semantics.
- An accelerated implementation is selected only through a safe, valid resolution path.
- Unsupported, inaccessible, unknown or unsafe-to-detect acceleration leaves the software implementation usable.
- Software and accelerated implementations agree on specified behaviour and edge cases, or explicitly report declared differences.
- Hardware-required contracts are not silently weakened into software approximations.

When the specification does not explicitly select an implementation path, the generator should choose an appropriate implementation using the capability information that is actually available. Runtime detection is a useful default where reliable, safe and meaningful, but it is not universally possible and must never be treated as a mandatory or infallible mechanism.

The generator must support multiple, composable capability-resolution strategies. Depending on the target and deployment model, these may include:
- **Specification-time selection:** the user or language/toolchain specification explicitly selects a provider or constrains the allowed providers.
- **Generation-time selection:** the target description, declared execution environment or cross-compilation profile provides sufficiently authoritative capability information to choose an implementation while generating artifacts.
- **Build/deployment configuration:** a deployment profile, packaging manifest, administrator-provided configuration or platform integration selects or constrains providers.
- **Runtime detection:** generated code probes capabilities using documented, safe and sufficiently reliable interfaces available in the actual execution context.
- **Runtime service negotiation:** the generated program asks an OS, kernel, hypervisor, firmware, driver, host runtime or other declared service which operations it provides.
- **Explicit application/host selection:** an embedding application or host supplies capability information or a provider through a declared API.
- **Conservative portable selection:** when reliable detection is unavailable, select a software or otherwise portable implementation that satisfies the contract, without attempting unsafe probes.
- **User-defined resolution:** a specification may provide a resolver, policy or selection function using the generator's declared capability model.

These strategies may be combined. The specification and generated capability model must identify which information is authoritative, which is advisory, how conflicts are resolved, and what happens when information is missing, stale, contradictory or unverifiable. Build-host capabilities must never be mistaken for target or execution-host capabilities. Generation-time facts, deployment configuration and runtime observations must remain distinguishable.

The generator must generate the provider implementations and the resolution/dispatch mechanisms required by the selected strategies. It must not require runtime detection merely because a choice was omitted from the specification. If runtime detection is impossible, unsafe, unsupported or unreliable, the generated artifact must use another declared strategy or a conservative implementation where possible.

Capability information must distinguish at least:
- **Available:** the operation is known to be usable through a specified provider in the relevant context.
- **Unavailable:** the operation is known not to be usable in that context.
- **Unknown:** available evidence is insufficient to establish either state.
- **Restricted/conditional:** use depends on permissions, configuration, lifecycle state, resource availability or another stated condition.
- **Advisory:** a source suggests support but does not guarantee that the operation will succeed.

Unknown must not be silently treated as available. Nor should unknown automatically mean unavailable if a safe, portable provider can satisfy the contract. The resolver must apply the declared policy and retain the distinction in capability metadata and diagnostics.

Runtime probing is optional and must be treated as a potentially unsafe operation, not as a harmless prerequisite. Some instruction probes, register accesses, device queries, system calls or platform-specific detection techniques can raise synchronous faults, terminate the process, trigger kernel/platform bugs, hang, corrupt state or otherwise crash the generated program. A generated artifact must never assume that it can catch or recover from every such failure. In particular, installing a signal/exception handler does not make an otherwise unsafe probe safe, and a probe that can terminate the process cannot be made recoverable merely by surrounding it with ordinary error handling.

The resolver must therefore classify detection mechanisms by their documented safety and failure behaviour before generating or selecting them. It must not use fault-inducing instruction execution, privileged register access, invalid memory access, deliberate trap generation, or undocumented device operations as speculative feature tests in the ordinary process. It must not infer that a probe is safe because it worked on the build machine or on another version of the target platform.

Where a detection method cannot be established as safe in the current execution context, the generator must not execute it in that context. Prefer authoritative non-invasive OS/platform queries, declared capability manifests, deployment/build configuration, host-supplied capability interfaces, or a conservative portable implementation. If a potentially dangerous probe is genuinely necessary and the platform provides a documented isolation mechanism, it may be performed only in an isolated helper process or equivalent fault-containment boundary whose termination cannot take down or corrupt the main program; the parent must treat abnormal termination, timeout and incomplete results as an unknown result. Process isolation is not assumed to exist, and does not make a probe acceptable if the probe can damage shared system state or the platform as a whole.

If no safe detection or isolation mechanism exists, runtime probing must be skipped. The resolver must use other available capability sources and policy, select a contract-preserving conservative provider where possible, or report that the capability cannot be established. It must not risk crashing the application merely to improve provider selection. A probe's result is evidence only for the specific operation, context and conditions it actually tested; it is not a blanket guarantee for related operations.

Where runtime probing is selected, it must:
- Use documented and safe mechanisms appropriate to the execution context.
- Establish effective usability, not merely physical presence or architectural support, to the extent the available interface permits.
- Account for OS policy, privilege, virtualization, container/process restrictions and mediated interfaces when discoverable.
- Avoid probing privileged facilities by blindly executing privileged instructions, accessing protected registers or intentionally triggering faults.
- Represent uncertainty and limitations when the platform cannot provide authoritative answers.
- Handle initialization failures and races between detection and actual use.
- Revalidate capabilities only where the contract and platform make this meaningful and safe.

A successful probe does not guarantee that a later operation cannot fail: permissions may change, resources may be exhausted, devices may disappear, services may be revoked, or another process may alter relevant state. Generated providers must handle operation-time failures according to their contracts. Provider switching is permitted only when state, ownership, synchronization and observable semantics can be preserved; otherwise the implementation must report failure rather than corrupt state or silently weaken guarantees.

When implementation selection is unspecified, the general preference is to use the most appropriate provider that can be established as usable and that satisfies the requested contract. An accessible hardware provider may be preferred where it offers a relevant benefit; a suitable mediated provider may be necessary or preferable on hosted systems; and a generated software provider should be selected when hardware/mediated paths are unavailable, uncertain under the applicable policy, or needlessly restrictive, provided the software provider satisfies the contract. The specification may define a different preference or forbid particular providers.

Automatic software fallback is not permission to claim guarantees software cannot reproduce. For example, software address translation does not provide hardware-enforced process isolation, software instrumentation does not provide hardware trace precision, and a user-space exception handler cannot replace privileged trap interception. If no provider can satisfy a required semantic or security guarantee, report the exact unmet requirement. Explicit hardware-only, provider-specific or no-fallback constraints take precedence.

The same generated artifact may select different providers on different machines or in different process contexts when the selected resolution strategy supports that. This is desirable, but not a requirement where target facts are fixed at generation/deployment time or runtime detection is unavailable. Provider differences and limitations must be exposed through capability metadata rather than silently presented as equivalent.

This resolution model applies to every optional hardware-dependent subsystem, including virtual memory, exception/fault handling, debugging, profiling, timers, performance counters, tracing, executable-memory management, cache maintenance, device access and future generated components. For example, a debugging tool may use generation-time knowledge of a target, a deployment-selected OS tracing service, runtime-detected hardware breakpoints, or software instrumentation; it must not assume that all environments can reliably report hardware debug capabilities.

Conformance tests must cover:
- Generation-time, deployment-time, runtime and host-supplied resolution strategies.
- Unknown, unavailable, restricted, advisory and contradictory capability information.
- Safe behaviour when probes are unsupported, inconclusive or fail.
- Conservative software selection when detection is unavailable and software satisfies the contract.
- Different provider choices for the same artifact under different valid environment profiles.
- Operation-time failures, capability revocation and permitted provider transitions.
- Explicit failure when user constraints or required semantics cannot be met.

## User-space kernels, guest memory, and direct native execution

The detailed implementation plan, specification requirements, architecture, provider model, optimization rules, ABI requirements, limitations, phased implementation sequence and conformance criteria for user-space-kernel integration are maintained in **[USERSPACE-KERNEL-NATIVE-EXECUTION.md](USERSPACE-KERNEL-NATIVE-EXECUTION.md)**.

This companion document is normative for implementation planning and expands the requirements in this overview. In summary:

- OS-targeted native compilation must support direct OS syscall instruction/ABI generation as an ordinary native backend capability, independently of whether a VM or optional security model exists.
- A user-space kernel is a native component in the host process, not an interpreter-dispatch layer. Guest syscalls must call its declared native entry points directly.
- JIT and AOT code must inline or specialize generated guest virtual-address translation, PTE lookup, permission checks, guest-memory access and other user-space-kernel mechanisms wherever legal and profitable under the selected policy.
- When inlining is disabled, unavailable or unsuitable, generated code must call the separately compiled native implementation through its declared ABI. It must not fall back to VM/interpreter dispatch merely because the implementation is a distinct component.
- Guest syscalls handled by the user-space kernel and host OS syscalls are separate interfaces and privilege boundaries. A guest syscall may be handled entirely in process, or its implementation may deliberately invoke a host service or host kernel syscall.
- No optional security model is implicitly added. Host OS enforcement remains in force, and guest isolation/protection guarantees must be described honestly according to the actual implementation.
- Pure bytecode VM execution, JIT execution, AOT execution and native-only execution remain distinct execution modes. JIT-specific register promotion and JIT boundary avoidance do not apply to pure interpreter execution.
- Generated implementations must preserve memory semantics, faults, state reconstruction, debugging/profiling provenance, concurrency and ABI contracts across inline and out-of-line paths.

The companion plan does not claim these capabilities are already implemented. It defines the intended architecture, implementation stages and tests needed to turn the current specification/documentation into working generator functionality.
