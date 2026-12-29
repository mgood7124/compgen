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
machine_path = pathlib.Path(sys.argv[1]).resolve().parent / spec.get("semantic_machine", "")
if not spec.get("semantic_machine"):
    raise SystemExit("semantic_machine specification path is required")
machine = tomllib.loads(machine_path.read_text())
if machine.get("schema") != "CGVM-SEMANTIC-MACHINE" or machine.get("version") != 1:
    raise SystemExit("unsupported semantic machine schema/version")
operations = {}
operation_ids = set()
for definition in machine.get("operation", []):
    opname, opid = definition.get("name"), definition.get("id")
    operators = definition.get("operators", {})
    programs = definition.get("programs", {})
    operand_bytes = definition.get("operand_bytes")
    control_flow = definition.get("control_flow")
    if (not isinstance(opname, str) or not opname.isidentifier()
            or opname in operations or type(opid) is not int
            or not 0 <= opid <= 255 or opid in operation_ids):
        raise SystemExit(f"invalid/duplicate semantic operation: {opname!r}")
    if (type(operand_bytes) is not int or not 0 <= operand_bytes <= 255
            or type(control_flow) is not bool or not isinstance(operators, dict)
            or not isinstance(programs, dict)):
        raise SystemExit(f"invalid semantic operation contract: {opname}")
    values = set()
    for operator_name, value in operators.items():
        if (not isinstance(operator_name, str) or not operator_name.isidentifier()
                or type(value) is not int or not 0 <= value <= 255 or value in values):
            raise SystemExit(f"invalid/duplicate operator in {opname}")
        values.add(value)
    if not operators and "operators" in definition:
        raise SystemExit(f"empty operator map is not permitted for {opname}")
    if set(programs) - set(operators) or any(not isinstance(k, str) or not isinstance(v, str) or not v.strip() for k, v in programs.items()):
        raise SystemExit(f"invalid semantic programs for {opname}")
    if programs and set(programs) != set(operators):
        raise SystemExit(f"{opname}: every operator must have exactly one semantic program")
    primitive_contracts = machine.get("primitive", {})
    if not isinstance(primitive_contracts, dict) or not primitive_contracts:
        raise SystemExit("semantic machine must define primitive contracts")
    for primitive_name, contract in primitive_contracts.items():
        if (not isinstance(primitive_name, str) or not primitive_name.isidentifier()
                or not isinstance(contract, dict)
                or type(contract.get("pops")) is not int
                or type(contract.get("pushes")) is not int
                or min(contract.get("pops", -1), contract.get("pushes", -1)) < 0
                or max(contract.get("pops", 256), contract.get("pushes", 256)) > 16
                or contract.get("effect") not in
                   ("expression", "stateful", "terminal", "branch", "conditional_branch")):
            raise SystemExit(f"invalid semantic primitive contract: {primitive_name}")
    for operator_name, expression in programs.items():
        depth = 0
        saw_stateful = False
        terminated = False
        for index, token in enumerate(expression.split()):
            contract = primitive_contracts.get(token)
            if contract is None:
                raise SystemExit(f"{opname}.{operator_name}: unknown semantic token {token!r}")
            pops, pushes, kind = contract["pops"], contract["pushes"], contract["effect"]
            if terminated:
                raise SystemExit(f"{opname}.{operator_name}: instruction follows terminal primitive")
            if depth < pops:
                raise SystemExit(f"{opname}.{operator_name}: semantic stack underflow at {token}")
            depth = depth - pops + pushes
            if depth > 16:
                raise SystemExit(f"{opname}.{operator_name}: semantic stack limit exceeded")
            saw_stateful |= kind != "expression"
            if kind in ("terminal", "branch", "conditional_branch") and index != len(expression.split()) - 1:
                raise SystemExit(f"{opname}.{operator_name}: control-flow primitive must be last")
            terminated = kind in ("terminal", "branch", "conditional_branch")
        if (not saw_stateful and depth != 1) or (saw_stateful and depth != 0):
            raise SystemExit(f"{opname}.{operator_name}: invalid final semantic stack depth {depth}")
    operations[opname] = (opid, operators, operand_bytes, control_flow, programs)
    operation_ids.add(opid)
if not operations:
    raise SystemExit("semantic machine must define operations")
semantic_defs = spec.get("semantic", [])
if not isinstance(semantic_defs, list) or not semantic_defs:
    raise SystemExit("semantic definitions are required")
semantic_defs_by_name = {}
for definition in semantic_defs:
    semantic_name = definition.get("name")
    operation = definition.get("operation")
    operator = definition.get("operator")
    if (not isinstance(semantic_name, str) or not semantic_name.isidentifier()
            or semantic_name in semantic_defs_by_name):
        raise SystemExit(f"invalid/duplicate semantic definition: {semantic_name!r}")
    if operation not in operations:
        raise SystemExit(f"unsupported semantic operation: {operation!r}")
    operation_id, operators, _operand_bytes, _control_flow, _programs = operations[operation]
    if not operators:
        if operator is not None:
            raise SystemExit(f"{semantic_name}: operation {operation} takes no operator")
        argument = 0
    else:
        if operator not in operators:
            raise SystemExit(f"{semantic_name}: invalid {operation} operator {operator!r}")
        argument = operators[operator]
    semantic_defs_by_name[semantic_name] = (operation_id, argument, operation)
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
    if (type(x.get("pops")) is not int or type(x.get("pushes")) is not int
            or min(x["pops"], x["pushes"]) < 0 or max(x["pops"], x["pushes"]) > 255):
        raise SystemExit(f"invalid stack effect: {name}")
    semantic_program = [semantic_defs_by_name[item] for item in semantics]
    for operation_id, _argument, operation_name in semantic_program:
        required = operations[operation_name][2]
        if widths[operand] != required:
            raise SystemExit(f"{name}: semantic operation {operation_name} requires {required}-byte operand")
    has_branch = any(operations[operation_name][3]
                     for _operation_id, _argument, operation_name in semantic_program)
    offset = len(program)
    program.extend(semantics)
    flow = x.get("control_flow", "none")
    if not isinstance(flow, str) or flow not in ("none", "relative_i16", "conditional_relative_i16"):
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

# C enum identifiers share a translation-unit namespace. Reject collisions
# before emitting a header that would otherwise fail during compilation.
generated_identifiers = [f"CGVM_{row[0]}" for row in rows]
generated_identifiers += [f"CGVM_PRIM_{name.upper()}" for name in operations]
for name, item in operations.items():
    generated_identifiers += [f"CGVM_{name.upper()}_{operator.upper()}"
                              for operator in item[1]]
if len(generated_identifiers) != len(set(generated_identifiers)):
    raise SystemExit("semantic machine and instruction names produce colliding C identifiers")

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
    "enum cgvm_primitive { " + ", ".join(f"CGVM_PRIM_{name.upper()} = {item[0]}" for name, item in operations.items()) + " };",
    *[f"enum cgvm_{name}_operator {{ " + ", ".join(f"CGVM_{name.upper()}_{operator.upper()} = {value}" for operator, value in item[1].items()) + " };" for name, item in operations.items() if item[1]],
    "struct cgvm_operator_program { uint8_t operation, argument; const char *expression; };",
    "static const struct cgvm_operator_program cgvm_operator_programs[] = {",
    *[("    {" + str(item[0]) + ", " + str(item[1][operator]) + ', "' + expression + '"},') for name, item in operations.items() for operator, expression in item[4].items()],
    "};",
    "enum cgvm_control_flow { CGVM_FLOW_NONE, CGVM_FLOW_RELATIVE_I16, CGVM_FLOW_CONDITIONAL_RELATIVE_I16 };",
    "struct cgvm_semantic { uint8_t operation, argument; };",
    "struct cgvm_instruction { uint8_t opcode, operand_bytes; uint16_t semantic_offset; uint8_t semantic_count, pops, pushes, control_flow; const char *name; };",
    "static const struct cgvm_semantic cgvm_semantics[] = {",
]
for name in program:
    operation, argument, _operation_name = semantic_defs_by_name[name]
    out.append(f"    {{{operation}, {argument}}},")
out += ["};", "static const struct cgvm_instruction cgvm_instructions[] = {"]
for name, op, width, offset, count, pops, pushes, flow in rows:
    flow_id = {"none": "CGVM_FLOW_NONE", "relative_i16": "CGVM_FLOW_RELATIVE_I16", "conditional_relative_i16": "CGVM_FLOW_CONDITIONAL_RELATIVE_I16"}[flow]
    out.append(f'    {{{op}, {width}, {offset}, {count}, {pops}, {pushes}, {flow_id}, "{name}"}},')
out += [
    "};",
    "#define CGVM_OPERATOR_PROGRAM_COUNT (sizeof(cgvm_operator_programs) / sizeof(cgvm_operator_programs[0]))",
    "#define CGVM_SEMANTIC_COUNT (sizeof(cgvm_semantics) / sizeof(cgvm_semantics[0]))",
    "#define CGVM_INSTRUCTION_COUNT (sizeof(cgvm_instructions) / sizeof(cgvm_instructions[0]))",
    "#endif", "",
]
pathlib.Path(sys.argv[2]).write_text("\n".join(out))
