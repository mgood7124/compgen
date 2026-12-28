#!/usr/bin/env python3
"""Assemble CGVM source using the instruction and container specification."""
import pathlib
import re
import struct
import sys
import tomllib

USAGE = "usage: asm-vm.py SPEC.toml INPUT.asm OUTPUT.cgvm"

def fail(path, line, message):
    raise SystemExit(f"{path}:{line}: error: {message}")

def number(text, lo, hi, path, line):
    try:
        value = int(text, 0)
    except ValueError:
        fail(path, line, f"expected integer, got {text!r}")
    if not lo <= value <= hi:
        fail(path, line, f"integer {value} outside [{lo}, {hi}]")
    return value

def assemble(spec_path, source_path):
    spec = tomllib.loads(pathlib.Path(spec_path).read_text())
    container = spec["container"]
    instructions = spec["instruction"]
    by_name = {x["name"].upper(): x for x in instructions}
    if len(by_name) != len(instructions):
        raise SystemExit("VM specification contains duplicate instruction names")
    source = pathlib.Path(source_path)
    statements, labels = [], {}
    entry_name = None
    pc = 0
    for lineno, raw in enumerate(source.read_text().splitlines(), 1):
        line = raw.split(";", 1)[0].strip()
        if not line:
            continue
        if line.endswith(":"):
            name = line[:-1].strip()
            if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
                fail(source, lineno, "invalid label")
            if name in labels:
                fail(source, lineno, f"duplicate label {name}")
            labels[name] = pc
            continue
        if line.startswith("."):
            fields = line.split()
            if len(fields) != 2 or fields[0].lower() != ".entry":
                fail(source, lineno, "only '.entry LABEL' is supported")
            if entry_name is not None:
                fail(source, lineno, "duplicate .entry directive")
            entry_name = fields[1]
            continue
        fields = line.split(None, 1)
        name = fields[0].upper()
        ins = by_name.get(name)
        if ins is None:
            fail(source, lineno, f"unknown instruction {name}")
        operand = fields[1].strip() if len(fields) == 2 else ""
        if ins["operands"] and not operand:
            fail(source, lineno, f"{name} requires an operand")
        if not ins["operands"] and operand:
            fail(source, lineno, f"{name} takes no operand")
        width = {"": 0, "u8": 1, "i16": 2, "i32": 4}[ins["operands"]]
        statements.append((lineno, name, operand, pc, width))
        pc += 1 + width
    if pc == 0:
        raise SystemExit(f"{source}: error: empty program")
    if pc > 0xffffffff:
        raise SystemExit(f"{source}: error: program exceeds CGVM container limit")
    entry = 0
    if entry_name is not None:
        if entry_name not in labels:
            raise SystemExit(f"{source}: error: undefined entry label {entry_name}")
        entry = labels[entry_name]
    code = bytearray()
    for lineno, name, operand, at, width in statements:
        ins = by_name[name]
        code.append(ins["opcode"])
        if width == 1:
            code.extend(struct.pack("<B", number(operand, 0, 255, source, lineno)))
        elif width == 4:
            code.extend(struct.pack("<i", number(operand, -(1 << 31), (1 << 31) - 1, source, lineno)))
        elif width == 2:
            if any(s in {"branch_i16", "branch_zero_i16"} for s in ins["semantics"]) and operand in labels:
                value = labels[operand] - (at + 1 + width)
                if not -(1 << 15) <= value < (1 << 15):
                    fail(source, lineno, "branch target out of signed 16-bit range")
            else:
                value = number(operand, -(1 << 15), (1 << 15) - 1, source, lineno)
            code.extend(struct.pack("<h", value))
    magic = container["magic"].encode("ascii")
    if len(magic) != 4:
        raise SystemExit("container magic must be four ASCII bytes")
    return magic + struct.pack("<HHII", container["version"], container["flags"], len(code), entry) + code

def main():
    if len(sys.argv) != 4:
        raise SystemExit(USAGE)
    pathlib.Path(sys.argv[3]).write_bytes(assemble(sys.argv[1], sys.argv[2]))

if __name__ == "__main__":
    main()
