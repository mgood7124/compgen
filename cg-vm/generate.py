#!/usr/bin/env python3
"""Generate a CGVM bytecode container from the CGVM MiniC source subset."""
import argparse
import pathlib
import subprocess
import sys
import tempfile
import tomllib

from compiler import CompileError, compile_source


def load_config(path):
    try:
        config = tomllib.loads(path.read_text(encoding="utf-8"))
    except (OSError, tomllib.TOMLDecodeError) as error:
        raise CompileError(f"{path}: error: cannot load generator config: {error}")
    if config.get("schema") != "CGVM-GENERATOR" or config.get("version") != 1:
        raise CompileError(f"{path}: error: unsupported generator config")
    for key in ("language", "vm_spec", "assembler_spec"):
        if not isinstance(config.get(key), str):
            raise CompileError(f"{path}: error: {key} must name a file")
    return config


def positive_limit(spec, key):
    value = spec.get(key)
    if type(value) is not int or value < 1:
        raise CompileError(f"VM specification: {key} must be a positive integer")
    return value


def generate(source_path, output_path, config_path):
    config = load_config(config_path)
    base = config_path.parent
    language_path = (base / config["language"]).resolve()
    vm_path = (base / config["vm_spec"]).resolve()
    assembler_spec_path = (base / config["assembler_spec"]).resolve()
    try:
        language_path.read_text(encoding="utf-8")
        vm_spec = tomllib.loads(vm_path.read_text(encoding="utf-8"))
    except (OSError, tomllib.TOMLDecodeError) as error:
        raise CompileError(f"generator specification: error: {error}")
    if vm_spec.get("format") != "CGVM" or vm_spec.get("version") != 1:
        raise CompileError(f"{vm_path}: error: unsupported CGVM specification")
    local_limit = positive_limit(vm_spec, "local_limit")
    stack_limit = positive_limit(vm_spec, "stack_limit")
    if local_limit > 256:
        raise CompileError(f"{vm_path}: error: local_limit exceeds u8 address space")

    source_path = source_path.resolve()
    output_path = output_path.resolve()
    assembly = compile_source(
        source_path.read_text(encoding="utf-8"),
        source_path,
        local_limit,
        stack_limit,
    )

    repository = pathlib.Path(__file__).resolve().parents[1]
    assembler_generator = repository / "tools" / "gen-vm-assembler.py"
    assembler = repository / "tools" / "asm-vm.py"
    with tempfile.TemporaryDirectory(prefix="cgvm-generator-") as directory:
        temporary = pathlib.Path(directory)
        assembler_description = temporary / "assembler.json"
        assembly_path = temporary / "program.asm"
        assembly_path.write_text(assembly, encoding="utf-8")
        result = subprocess.run([
            sys.executable,
            str(assembler_generator),
            str(vm_path),
            str(assembler_spec_path),
            str(assembler_description),
        ], check=False)
        if result.returncode:
            return result.returncode
        result = subprocess.run([
            sys.executable,
            str(assembler),
            str(assembler_description),
            str(assembly_path),
            str(output_path),
        ], check=False)
        return result.returncode


def main():
    parser = argparse.ArgumentParser(
        description="Compile a CGVM MiniC source file to executable bytecode."
    )
    parser.add_argument("input", type=pathlib.Path, help="input MiniC source")
    parser.add_argument("output", type=pathlib.Path, help="output CGVM container")
    parser.add_argument(
        "--config",
        type=pathlib.Path,
        default=pathlib.Path(__file__).with_name("generator.toml"),
        help="generator target/config TOML",
    )
    arguments = parser.parse_args()
    try:
        return generate(arguments.input, arguments.output, arguments.config.resolve())
    except (OSError, UnicodeError, CompileError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
