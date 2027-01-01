#!/usr/bin/env python3
"""Generate a data-driven assembler description for the generic VM assembler."""
import json
import pathlib
import re
import sys
import tomllib


def fail(message):
    raise SystemExit(f"VM assembler specification: error: {message}")


def load(path):
    try:
        return tomllib.loads(pathlib.Path(path).read_text(encoding="utf-8"))
    except (OSError, tomllib.TOMLDecodeError) as error:
        fail(f"cannot load {path}: {error}")


def main():
    if len(sys.argv) != 4:
        raise SystemExit(
            "usage: gen-vm-assembler.py VM-SPEC.toml ASSEMBLER-SPEC.toml OUTPUT.json"
        )
    vm_path, assembler_path, output_path = sys.argv[1:]
    vm = load(vm_path)
    spec = load(assembler_path)
    if vm.get("format") != "CGVM" or vm.get("version") != 1:
        fail("unsupported VM format/version")
    if spec.get("schema") != "CGVM-ASSEMBLER" or spec.get("version") != 1:
        fail("unsupported assembler schema/version")

    syntax = {
        "comment_prefix": spec.get("comment_prefix"),
        "label_suffix": spec.get("label_suffix"),
        "identifier_pattern": spec.get("identifier_pattern"),
        "entry_directive": spec.get("entry_directive"),
        "instruction_case": spec.get("instruction_case"),
        "opcode_width": spec.get("opcode_width"),
        "default_entry": spec.get("default_entry"),
    }
    if (not isinstance(syntax["comment_prefix"], str)
            or len(syntax["comment_prefix"]) != 1
            or not isinstance(syntax["label_suffix"], str)
            or len(syntax["label_suffix"]) != 1
            or not isinstance(syntax["entry_directive"], str)
            or not syntax["entry_directive"].startswith(".")
            or syntax["instruction_case"] not in ("upper", "lower", "preserve")
            or type(syntax["opcode_width"]) is not int
            or syntax["opcode_width"] != 1
            or type(syntax["default_entry"]) is not int
            or syntax["default_entry"] < 0):
        fail("invalid assembler syntax contract")
    pattern = syntax["identifier_pattern"]
    if not isinstance(pattern, str):
        fail("identifier_pattern must be a regular expression")
    try:
        identifier = re.compile(pattern)
    except re.error as error:
        fail(f"invalid identifier_pattern: {error}")
    if not identifier.fullmatch("cgvm_label"):
        fail("identifier_pattern must accept ordinary identifiers")

    operand_encodings = spec.get("operand_encoding")
    if not isinstance(operand_encodings, dict) or not operand_encodings:
        fail("operand_encoding table is required")
    for name, encoding in operand_encodings.items():
        if (not isinstance(name, str) or not name
                or not isinstance(encoding, dict)
                or type(encoding.get("width")) is not int
                or not 0 <= encoding["width"] <= 8
                or type(encoding.get("signed")) is not bool):
            fail(f"invalid operand encoding {name!r}")
        if (encoding["width"] == 0) != (name == "none"):
            fail(f"{name}: only the none encoding may have zero width")

    fixups = spec.get("fixup")
    if not isinstance(fixups, dict):
        fail("fixup table is required")
    for name, fixup in fixups.items():
        if not isinstance(fixup, dict):
            fail(f"invalid fixup {name!r}")
        encoding = operand_encodings.get(fixup.get("operand"))
        if (encoding is None
                or fixup.get("base") != "end_of_instruction"
                or fixup.get("target") != "label"
                or type(fixup.get("width")) is not int
                or fixup["width"] != encoding["width"]
                or type(fixup.get("signed")) is not bool
                or fixup["signed"] != encoding["signed"]):
            fail(f"invalid fixup {name!r}")

    instructions = []
    names, opcodes = set(), set()
    for instruction in vm.get("instruction", []):
        name, opcode = instruction.get("name"), instruction.get("opcode")
        operand_name = instruction.get("operands")
        encoding = operand_encodings.get(operand_name or "none")
        fixup_name = instruction.get("fixup")
        if (not isinstance(name, str) or not name.isidentifier()
                or name in names or type(opcode) is not int
                or not 0 <= opcode <= 255 or opcode in opcodes
                or encoding is None):
            fail(f"invalid instruction declaration {name!r}")
        if fixup_name is not None:
            fixup = fixups.get(fixup_name)
            if not isinstance(fixup, dict) or fixup["operand"] != (operand_name or "none"):
                fail(f"{name}: fixup does not match its operand encoding")
        flow = instruction.get("control_flow", "none")
        if flow not in ("none", "relative_i16", "conditional_relative_i16"):
            fail(f"{name}: unsupported control_flow {flow!r}")
        if (flow != "none") != (fixup_name is not None):
            fail(f"{name}: control_flow and assembler fixup must agree")
        instructions.append({
            "name": name,
            "opcode": opcode,
            "operand": operand_name or "none",
            "width": encoding["width"],
            "signed": encoding["signed"],
            "fixup": fixup_name,
        })
        names.add(name)
        opcodes.add(opcode)
    if not instructions:
        fail("VM specification contains no instructions")

    container = vm.get("container", {})
    fields = spec.get("container_header", {}).get("fields")
    expected_fields = ["version:u16", "flags:u16", "code_size:u32", "entry:u32"]
    if fields != expected_fields:
        fail(f"container_header.fields must be {expected_fields!r}")
    if (container.get("header_size") != 16
            or container.get("version") != vm.get("version")
            or container.get("code_size_width") != 4
            or container.get("entry_width") != 4):
        fail("container header does not match the CGVM v1 layout")
    magic = container.get("magic")
    if not isinstance(magic, str) or not magic.isascii() or len(magic) != 4:
        fail("container magic must be four ASCII bytes")
    if vm.get("byte_order") not in ("little", "big"):
        fail("VM byte_order must be little or big")
    if type(container.get("flags")) is not int or not 0 <= container["flags"] <= 0xffff:
        fail("container.flags must fit in u16")

    result = {
        "schema": "CGVM-ASSEMBLER-IR",
        "version": 1,
        "syntax": syntax,
        "operand_encoding": operand_encodings,
        "fixup": fixups,
        "instructions": instructions,
        "container": {
            "magic": magic,
            "byte_order": vm.get("byte_order"),
            "version": container["version"],
            "flags": container["flags"],
            "header_size": container["header_size"],
            "header_fields": fields,
        },
    }
    pathlib.Path(output_path).write_text(
        json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )


if __name__ == "__main__":
    main()
