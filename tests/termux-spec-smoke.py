#!/usr/bin/env python3
"""Validate that the native Termux target references its authored definitions."""
from pathlib import Path
import tomllib

root = Path(__file__).resolve().parents[1]
target_path = root / "specs/termux-aarch64/target.toml"\nelf_path = target_path.parent / "elf64.toml"\nwith elf_path.open("rb") as stream:\n    elf = tomllib.load(stream)\nassert elf["elf"]["class"] == 2\nassert elf["elf"]["data"] == 1\nassert elf["elf"]["machine"] == 183\nassert elf["relocations"]["R_AARCH64_CALL26"]["expression"] == "S+A-P"\nassert elf["relocations"]["R_AARCH64_CALL26"]["signed_bits"] == 26
with target_path.open("rb") as stream:
    target = tomllib.load(stream)

assert target["target"]["cross_compilation"] is False
assert target["bootstrap"]["ndk_required"] is False
assert target["system"]["use_system_libc"] is True
assert target["system"]["use_system_dynamic_loader"] is True

for key in ("definition", "isa_definition", "language_grammar", "debugger_definition"):
    path = target_path.parent / target["abi"][key] if key == "definition" else target_path.parent / target["abi"][key]
    assert path.is_file(), f"missing {key}: {path}"

isa = (target_path.parent / target["abi"]["isa_definition"]).read_text()
abi = (target_path.parent / target["abi"]["definition"]).read_text()
grammar = (target_path.parent / target["abi"]["language_grammar"]).read_text()
debugger = (target_path.parent / target["abi"]["debugger_definition"]).read_text()
for token in ("MOVZ_W", "MOVK_W", "R_AARCH64_CALL26", "RET", "0x52800000", "0x72800000", "0xd65f0000"):
    assert token in isa, f"ISA definition missing {token}"
for token in ("AAPCS64_Termux", "bionic", "system_defined"):
    assert token in abi, f"ABI definition missing {token}"
for token in ("function-definition", "return-statement", "integer-literal"):
    assert token in grammar, f"MiniC grammar missing {token}"
for token in ("native_ptrace", "single_step", "software"):
    assert token in debugger, f"debugger definition missing {token}"

print("Termux target specifications are present and internally referenced")
