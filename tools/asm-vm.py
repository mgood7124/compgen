#!/usr/bin/env python3
"""Assemble VM source using generated, declarative assembler metadata."""
import json
import pathlib
import re
import sys

USAGE = "usage: asm-vm.py ASSEMBLER.json INPUT.asm OUTPUT.cgvm"


class AssemblyError(Exception):
    pass


def fail(path, line, message):
    raise AssemblyError(f"{path}:{line}: error: {message}")


def parse_integer(text, encoding, path, line):
    try:
        value = int(text, 0)
    except ValueError:
        fail(path, line, f"expected integer, got {text!r}")
    width = encoding["width"]
    bits = width * 8
    if encoding["signed"]:
        minimum, maximum = -(1 << (bits - 1)), (1 << (bits - 1)) - 1
    else:
        minimum, maximum = 0, (1 << bits) - 1
    if not minimum <= value <= maximum:
        fail(path, line, f"integer {value} outside [{minimum}, {maximum}]")
    return value


def encode_integer(value, width, signed, byte_order):
    return value.to_bytes(width, byte_order, signed=signed)


def assemble(manifest_path, source_path):
    manifest = json.loads(pathlib.Path(manifest_path).read_text(encoding="utf-8"))
    if manifest.get("schema") != "CGVM-ASSEMBLER-IR" or manifest.get("version") != 1:
        raise AssemblyError(f"{manifest_path}: unsupported assembler metadata")
    syntax = manifest["syntax"]
    container = manifest["container"]
    byte_order = container["byte_order"]
    if byte_order not in ("little", "big"):
        raise AssemblyError("unsupported container byte order")
    by_name = {}
    for instruction in manifest["instructions"]:
        name = instruction["name"]
        if syntax["instruction_case"] == "upper":
            name = name.upper()
        elif syntax["instruction_case"] == "lower":
            name = name.lower()
        if name in by_name:
            raise AssemblyError(f"duplicate instruction name {name}")
        by_name[name] = instruction

    source = pathlib.Path(source_path)
    identifier = re.compile(syntax["identifier_pattern"])
    statements, labels = [], {}
    entry_name = None
    pc = 0
    for lineno, raw in enumerate(source.read_text().splitlines(), 1):
        line = raw.split(syntax["comment_prefix"], 1)[0].strip()
        if not line:
            continue
        if line.endswith(syntax["label_suffix"]):
            name = line[:-len(syntax["label_suffix"])].strip()
            if not identifier.fullmatch(name):
                fail(source, lineno, "invalid label")
            if name in labels:
                fail(source, lineno, f"duplicate label {name}")
            labels[name] = pc
            continue
        if line.startswith(syntax["entry_directive"]):
            fields = line.split()
            if len(fields) != 2 or fields[0] != syntax["entry_directive"]:
                fail(source, lineno, f"expected '{syntax['entry_directive']} IDENTIFIER'")
            if entry_name is not None:
                fail(source, lineno, "duplicate entry directive")
            if not identifier.fullmatch(fields[1]):
                fail(source, lineno, "invalid entry label")
            entry_name = fields[1]
            continue
        fields = line.split(None, 1)
        name = fields[0].upper()
        if syntax["instruction_case"] == "lower":
            name = name.lower()
        elif syntax["instruction_case"] == "preserve":
            name = fields[0]
        ins = by_name.get(name)
        if ins is None:
            fail(source, lineno, f"unknown instruction {fields[0]}")
        operand = fields[1].strip() if len(fields) == 2 else ""
        if ins["width"] and not operand:
            fail(source, lineno, f"{name} requires an operand")
        if not ins["width"] and operand:
            fail(source, lineno, f"{name} takes no operand")
        statements.append((lineno, ins, operand, pc))
        pc += syntax["opcode_width"] + ins["width"]
    if pc == 0:
        raise SystemExit(f"{source}: error: empty program")
    code_size_field = next(
        field for field in container["header_fields"]
        if field.startswith("code_size:")
    )
    code_size_width = int(code_size_field.split(":", 1)[1][1:]) // 8
    if pc > (1 << (code_size_width * 8)) - 1:
        raise AssemblyError(f"{source}: error: program exceeds container limit")
    entry = syntax["default_entry"]
    if entry_name is not None:
        if entry_name not in labels:
            raise AssemblyError(f"{source}: error: undefined entry label {entry_name}")
        entry = labels[entry_name]
    boundaries = {at for _lineno, _instruction, _operand, at in statements}
    if entry not in boundaries:
        raise AssemblyError(f"{source}: error: entry point is not an instruction boundary")
    for lineno, ins, operand, at in statements:
        if not ins["fixup"]:
            continue
        fixup = manifest["fixup"][ins["fixup"]]
        if operand in labels:
            target = labels[operand]
        else:
            encoding = {
                "width": fixup["width"],
                "signed": fixup["signed"],
            }
            displacement = parse_integer(operand, encoding, source, lineno)
            target = at + syntax["opcode_width"] + ins["width"] + displacement
        if target not in boundaries:
            fail(source, lineno, "branch target is not an instruction boundary")
    code = bytearray()
    for lineno, ins, operand, at in statements:
        code.extend(encode_integer(ins["opcode"], syntax["opcode_width"], False, byte_order))
        width = ins["width"]
        if not width:
            continue
        fixup = manifest["fixup"].get(ins["fixup"]) if ins["fixup"] else None
        if fixup and operand in labels:
            value = labels[operand] - (at + syntax["opcode_width"] + width)
            encoding = {"width": fixup["width"], "signed": fixup["signed"]}
            checked = parse_integer(str(value), encoding, source, lineno)
        else:
            encoding = manifest["operand_encoding"][ins["operand"]]
            checked = parse_integer(operand, encoding, source, lineno)
        code.extend(encode_integer(checked, width, ins["signed"], byte_order))

    header_values = {
        "version": container["version"],
        "flags": container["flags"],
        "code_size": len(code),
        "entry": entry,
    }
    header = bytearray(container["magic"].encode("ascii"))
    for field in container["header_fields"]:
        name, width_name = field.split(":")
        width = int(width_name[1:]) // 8
        header.extend(encode_integer(header_values[name], width, False, byte_order))
    if len(header) != container["header_size"]:
        raise AssemblyError("generated container header size mismatch")
    return bytes(header + code)

def main():
    if len(sys.argv) != 4:
        raise SystemExit(USAGE)
    try:
        result = assemble(sys.argv[1], sys.argv[2])
        pathlib.Path(sys.argv[3]).write_bytes(result)
    except (OSError, UnicodeError, json.JSONDecodeError, KeyError, ValueError,
            AssemblyError) as error:
        print(error, file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
