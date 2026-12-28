#!/usr/bin/env python3
"""Validate a target profile against its execution-environment contract."""
import pathlib
import sys
import tomllib

def die(message):
    raise SystemExit(f"target validation: error: {message}")

def load(path):
    try:
        return tomllib.loads(path.read_text())
    except (OSError, tomllib.TOMLDecodeError) as exc:
        die(f"cannot read {path}: {exc}")

def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: validate-target.py TARGET.toml")
    path = pathlib.Path(sys.argv[1]).resolve()
    target_doc = load(path)
    target = target_doc.get("target")
    if not isinstance(target, dict):
        die("missing [target] table")
    env_name = target.get("execution_environment")
    if not isinstance(env_name, str):
        die("target.execution_environment must select hosted, freestanding or bare_metal")
    env_path_value = target.get("environment_specification")
    if not isinstance(env_path_value, str):
        die("target.environment_specification must name a contract TOML file")
    env_path = (path.parent / env_path_value).resolve()
    env_doc = load(env_path)
    if env_doc.get("schema") != "CGEXEC" or env_doc.get("version") != 1:
        die(f"{env_path}: unsupported execution-environment schema")
    environments = env_doc.get("environment", {})
    if env_name not in environments:
        die(f"unknown execution environment {env_name!r}")
    requirements = env_doc.get("profile_requirements", {})
    for field in requirements.get("required", []):
        if field not in target:
            die(f"[target] is missing required field {field!r}")
    for field in requirements.get(f"{env_name}_required", []):
        if field not in target:
            die(f"{env_name} target is missing required field {field!r}")
    for field in ("object_model", "container_definition"):
        value = target.get(field)
        if not isinstance(value, str):
            die(f"target.{field} must be a relative specification path")
        resolved = (path.parent / value).resolve()
        if not resolved.is_file():
            die(f"target.{field} does not exist: {resolved}")
    if env_name == "bare_metal":
        for field in ("memory_map", "startup_definition"):
            value = target.get(field)
            if not isinstance(value, str):
                die(f"bare_metal target.{field} must be a relative specification path")
            resolved = (path.parent / value).resolve()
            if not resolved.is_file():
                die(f"target.{field} does not exist: {resolved}")
        stack = target.get("stack")
        if not isinstance(stack, dict) or not stack.get("region") or not stack.get("initial_value"):
            die("bare_metal target.stack must define region and initial_value")
        if not isinstance(target.get("entry_point"), (str, int)):
            die("bare_metal target.entry_point must be a symbol or address")
    print(f"valid target: {target.get('name', path.stem)} ({env_name})")

if __name__ == "__main__":
    main()
