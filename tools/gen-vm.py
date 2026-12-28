#!/usr/bin/env python3
"""Generate VM opcode and container metadata from TOML."""
import pathlib
import sys
import tomllib

if len(sys.argv) != 3:
    raise SystemExit("usage: gen-vm.py SPEC.toml OUTPUT.h")
spec = tomllib.loads(pathlib.Path(sys.argv[1]).read_text())
if spec.get("format") != "CGVM" or spec.get("version") != 1:
    raise SystemExit("unsupported VM format/version")

container = spec.get("container", {})
magic = container.get("magic")
header_size = container.get("header_size")
if not isinstance(magic, str) or len(magic) != 4 or not magic.isascii():
    raise SystemExit("container.magic must be exactly four ASCII characters")
if (not isinstance(header_size, int) or header_size != 16
        or container.get("version") != spec["version"]
        or container.get("flags") != 0
        or container.get("code_size_width") != 4
        or container.get("entry_width") != 4):
    raise SystemExit("unsupported or inconsistent CGVM v1 container layout")
for key in ("stack_limit", "local_limit"):
    if not isinstance(spec.get(key), int) or not 1 <= spec[key] <= 65536:
        raise SystemExit(f"{key} must be in [1, 65536]")
if spec["local_limit"] < 256 and any(x.get("operands") == "u8" and x.get("operation") in {"load_local", "store_local"} for x in spec.get("instruction", [])):
    raise SystemExit("u8 local operands require local_limit >= 256")

widths = {"": 0, "u8": 1, "i16": 2, "i32": 4}
allowed = {"halt", "const_i32", "add", "sub", "mul", "div_s", "dup",
           "drop", "load_local", "store_local", "jmp", "jz", "eq"}
rows, opcodes, names = [], set(), set()
for x in spec.get("instruction", []):
    name, op, operand, operation = (x.get(k) for k in ("name", "opcode", "operands", "operation"))
    if not isinstance(name, str) or not name.isidentifier() or name in names:
        raise SystemExit(f"invalid/duplicate instruction name: {name!r}")
    if not isinstance(op, int) or not 0 <= op <= 255 or op in opcodes:
        raise SystemExit(f"invalid/duplicate opcode: {op!r}")
    if operand not in widths or operation not in allowed:
        raise SystemExit(f"unsupported instruction description: {name}")
    if not isinstance(x.get("pops"), int) or not isinstance(x.get("pushes"), int) or min(x["pops"], x["pushes"]) < 0:
        raise SystemExit(f"invalid stack effect: {name}")
    names.add(name)
    opcodes.add(op)
    rows.append((name, op, widths[operand], operation.upper(), x["pops"], x["pushes"]))
if not rows or "HALT" not in names:
    raise SystemExit("instruction set must define HALT")

magic_bytes = ", ".join(str(b) for b in magic.encode("ascii"))
out = [
    "/* Generated; do not edit. */", "#ifndef CG_VM_SPEC_H", "#define CG_VM_SPEC_H",
    "#include <stdint.h>", "#include <stddef.h>",
    f"#define CGVM_MAGIC_BYTES {{{magic_bytes}}}",
    f"#define CGVM_HEADER_SIZE {header_size}u",
    f"#define CGVM_FORMAT_VERSION {container['version']}u",
    f"#define CGVM_FLAGS {container['flags']}u",
    f"#define CGVM_STACK_LIMIT {spec['stack_limit']}u",
    f"#define CGVM_LOCAL_LIMIT {spec['local_limit']}u",
    "enum cgvm_opcode { " + ", ".join(f"CGVM_{r[0]} = {r[1]}" for r in rows) + " };",
    "enum cgvm_operation { " + ", ".join("CGVM_OP_"+k for k in sorted({r[3] for r in rows})) + " };",
    "struct cgvm_instruction { uint8_t opcode, operand_bytes; enum cgvm_operation operation; uint8_t pops, pushes; const char *name; };",
    "static const struct cgvm_instruction cgvm_instructions[] = {",
]
for name, op, width, operation, pops, pushes in rows:
    out.append(f'    {{{op}, {width}, CGVM_OP_{operation}, {pops}, {pushes}, "{name}"}},')
out += ["};", "#define CGVM_INSTRUCTION_COUNT (sizeof(cgvm_instructions) / sizeof(cgvm_instructions[0]))", "#endif", ""]
pathlib.Path(sys.argv[2]).write_text("\n".join(out))
