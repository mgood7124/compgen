#!/usr/bin/env python3
"""Generate VM decoding metadata and semantic programs from TOML."""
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

if not isinstance(spec.get("instruction_limit"), int) or spec["instruction_limit"] < 1:
    raise SystemExit("instruction_limit must be a positive integer")

widths = {"": 0, "u8": 1, "i16": 2, "i32": 4}
semantic_defs = spec.get("semantic", [])
if not isinstance(semantic_defs, list) or not semantic_defs:
    raise SystemExit("semantic definitions are required")
operations = {
    "halt": (0, None),
    "push_operand": (1, None),
    "binary": (2, {"add": 1, "sub": 2, "mul": 3, "div_s": 4, "eq": 5}),
    "stack": (3, {"duplicate": 1, "discard": 2}),
    "local": (4, {"load": 1, "store": 2}),
    "branch": (5, {"always": 1, "zero": 2}),
}
semantic_defs_by_name = {}
for definition in semantic_defs:
    semantic_name = definition.get("name")
    operation = definition.get("operation")
    operator = definition.get("operator")
    if (not isinstance(semantic_name, str) or not semantic_name.isidentifier()
            or semantic_name in semantic_defs_by_name):
        raise SystemExit(f"invalid/duplicate semantic definition: {semantic_name!r}")
    if operation not in operations:
        raise SystemExit(f"unsupported generic semantic operation: {operation!r}")
    operation_id, operators = operations[operation]
    if operators is None:
        if operator is not None:
            raise SystemExit(f"{semantic_name}: operation {operation} takes no operator")
        argument = 0
    else:
        if operator not in operators:
            raise SystemExit(f"{semantic_name}: invalid {operation} operator {operator!r}")
        argument = operators[operator]
    semantic_defs_by_name[semantic_name] = (operation_id, argument)
rows, opcodes, names, program = [], set(), set(), []
for x in spec.get("instruction", []):
    name, op, operand = (x.get(k) for k in ("name", "opcode", "operands"))
    semantics = x.get("semantics")
    if not isinstance(name, str) or not name.isidentifier() or name in names:
        raise SystemExit(f"invalid/duplicate instruction name: {name!r}")
    if not isinstance(op, int) or not 0 <= op <= 255 or op in opcodes:
        raise SystemExit(f"invalid/duplicate opcode: {op!r}")
    if operand not in widths:
        raise SystemExit(f"unsupported operand description: {name}")
    if not isinstance(semantics, list) or not semantics or any(s not in semantic_defs_by_name for s in semantics):
        raise SystemExit(f"missing or unsupported semantic program: {name}")
    if not isinstance(x.get("pops"), int) or not isinstance(x.get("pushes"), int) or min(x["pops"], x["pushes"]) < 0:
        raise SystemExit(f"invalid stack effect: {name}")
    semantic_program = [semantic_defs_by_name[item] for item in semantics]
    required_widths = {1: 4, 4: 1, 5: 2}
    for operation_id, _argument in semantic_program:
        required = required_widths.get(operation_id)
        if required is not None and widths[operand] != required:
            raise SystemExit(f"{name}: semantic operation requires {required}-byte operand")
    has_branch = any(operation_id == 5 for operation_id, _ in semantic_program)
    offset = len(program)
    program.extend(semantics)
    flow = x.get("control_flow", "none")
    if flow not in ("none", "relative_i16", "conditional_relative_i16"):
        raise SystemExit(f"unsupported control_flow for {name}: {flow}")
    if (flow != "none") != has_branch:
        raise SystemExit(f"{name}: control_flow metadata must agree with branch semantic operations")
    if flow != "none" and operand != "i16":
        raise SystemExit(f"{name}: relative control flow requires i16 operand")
    rows.append((name, op, widths[operand], offset, len(semantics), x["pops"], x["pushes"], flow))
    names.add(name)
    opcodes.add(op)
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
    "#define CGVM_INSTRUCTION_LIMIT %du" % spec["instruction_limit"],
    "enum cgvm_opcode { " + ", ".join(f"CGVM_{r[0]} = {r[1]}" for r in rows) + " };",
    "enum cgvm_primitive { CGVM_PRIM_HALT, CGVM_PRIM_PUSH_OPERAND, CGVM_PRIM_BINARY, CGVM_PRIM_STACK, CGVM_PRIM_LOCAL, CGVM_PRIM_BRANCH };",
    "enum cgvm_control_flow { CGVM_FLOW_NONE, CGVM_FLOW_RELATIVE_I16, CGVM_FLOW_CONDITIONAL_RELATIVE_I16 };",
    "struct cgvm_semantic { uint8_t operation, argument; };",
    "struct cgvm_instruction { uint8_t opcode, operand_bytes; uint16_t semantic_offset; uint8_t semantic_count, pops, pushes, control_flow; const char *name; };",
    "static const struct cgvm_semantic cgvm_semantics[] = {",
]
for name in program:
    operation, argument = semantic_defs_by_name[name]
    out.append(f"    {{{operation}, {argument}}},")
out += ["};", "static const struct cgvm_instruction cgvm_instructions[] = {"]
for name, op, width, offset, count, pops, pushes, flow in rows:
    flow_id = {"none": "CGVM_FLOW_NONE", "relative_i16": "CGVM_FLOW_RELATIVE_I16", "conditional_relative_i16": "CGVM_FLOW_CONDITIONAL_RELATIVE_I16"}[flow]
    out.append(f'    {{{op}, {width}, {offset}, {count}, {pops}, {pushes}, {flow_id}, "{name}"}},')
out += [
    "};",
    "#define CGVM_SEMANTIC_COUNT (sizeof(cgvm_semantics) / sizeof(cgvm_semantics[0]))",
    "#define CGVM_INSTRUCTION_COUNT (sizeof(cgvm_instructions) / sizeof(cgvm_instructions[0]))",
    "#endif", "",
]
pathlib.Path(sys.argv[2]).write_text("\n".join(out))
