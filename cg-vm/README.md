# CGVM source generator

`generate.py` compiles the documented MiniC subset in `language.ebnf` into
CGVM v1 containers consumed by the native `build/cg-vm` interpreter:

```sh
python3 cg-vm/generate.py examples/vm/control.mc build/control.cgvm
build/cg-vm build/control.cgvm
```

The generator loads `generator.toml`, validates the VM and assembler
specifications, builds the assembler description, compiles the source to VM
assembly, then assembles the final container. The generated artifact includes
the CGVM header and bytecode; it can be passed directly to `cg-vm`.

The language currently supports one `int main()` function, integer locals,
assignments, return, nested blocks, `if`/`else`, `while`, integer literals,
parentheses, unary minus, `+`, `-`, `*`, `/`, and `==`. An uninitialized local
is explicitly initialized to zero. Expressions use signed 32-bit integers;
division by zero and invalid signed division are runtime errors.

Functions/calls, pointers, arrays, other comparisons and general C syntax are
not supported because the current VM instruction set does not define them.
