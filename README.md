# CompGen

CompGen is a specification-driven compiler and native toolchain generator. The generator is written in C; language, target, ABI, ISA and debugger behaviour is described by files under `specs/`.

## Bootstrap implementation

This initial executable vertical slice includes:
- JSON specification loading and validation.
- A MiniC compiler for `int main() { return INTEGER; }`.
- Direct GNU assembler output for Linux x86-64 / System V AMD64.
- An explicit non-optimizing pipeline: no constant folding, DCE, inlining, scheduling or optimizer IR.
- A Linux `ptrace(2)` debugger foundation: attach, continue, single-step, register display and detach.
- Smoke tests and an example.

This is not yet a general-purpose C compiler, a generated assembler/linker, or a complete DWARF debugger. Assembly and linking are delegated to GNU binutils via the system `cc` driver.

## Build

Requirements: Linux x86-64, C11 compiler, GNU make, GNU binutils, and `json-c` development headers/library.

```sh
make
make test
```

## Use

```sh
./build/compgen --spec-dir specs --check
./build/compgen --spec-dir specs --source examples/hello.mc --output build/hello.s
cc -no-pie build/hello.s -o build/hello
./build/cgdb --help
```

The example language accepts one no-argument entry function returning a signed 32-bit integer literal. Unsupported syntax is rejected with a diagnostic.

## Specification files

- `language.json`: language identity and entry function.
- `grammar.json`: accepted function and return statement forms.
- `semantics.json`: evaluation and statement ordering.
- `compiler.json`: pipeline and mandatory optimization policy.
- `target.json`: OS, architecture, object format and external toolchain.
- `isa.json`: instruction conventions.
- `abi.json`: entry symbol and return register.
- `debugger.json`: native process-control backend and capabilities.

The compiler checks the architecture/OS and refuses a spec that enables optimization. See [ROADMAP.md](ROADMAP.md) for the staged expansion plan.
