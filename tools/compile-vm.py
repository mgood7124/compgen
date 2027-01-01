#!/usr/bin/env python3
"""Compile a small MiniC return-expression program to a CGVM container."""
import pathlib
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass

USAGE = "usage: compile-vm.py ASSEMBLER.json INPUT.mc OUTPUT.cgvm"
MAX_I32 = (1 << 31) - 1
MIN_I32 = -(1 << 31)
MAX_LITERAL_MAGNITUDE = 1 << 31


@dataclass
class Token:
    kind: str
    value: str
    line: int
    column: int


class CompileError(Exception):
    pass


def tokenize(source, path):
    pattern = re.compile(
        r"(?P<space>\s+)|(?P<number>[0-9]+)|"
        r"(?P<ident>[A-Za-z_][A-Za-z_0-9]*)|"
        r"(?P<symbol>==|[()+\-*/{};])|(?P<bad>.)"
    )
    tokens = []
    line, column = 1, 1
    for match in pattern.finditer(source):
        value = match.group()
        kind = match.lastgroup
        token_line, token_column = line, column
        if kind == "bad":
            raise CompileError(f"{path}:{line}:{column}: error: unexpected character {value!r}")
        if kind != "space":
            tokens.append(Token(kind, value, line, column))
        lines = value.split("\n")
        if len(lines) > 1:
            line += len(lines) - 1
            column = len(lines[-1]) + 1
        else:
            column += len(value)
    tokens.append(Token("eof", "", line, column))
    return tokens


class Parser:
    def __init__(self, tokens, path):
        self.tokens = tokens
        self.path = path
        self.index = 0

    @property
    def token(self):
        return self.tokens[self.index]

    def fail(self, message):
        token = self.token
        raise CompileError(
            f"{self.path}:{token.line}:{token.column}: error: {message}"
        )

    def take(self, value=None, kind=None):
        token = self.token
        if (value is not None and token.value != value) or (
            kind is not None and token.kind != kind
        ):
            expected = repr(value) if value is not None else kind
            got = "end of file" if token.kind == "eof" else repr(token.value)
            self.fail(f"expected {expected}, got {got}")
        self.index += 1
        return token

    def parse(self):
        self.take("int")
        self.take("main")
        self.take("(")
        self.take(")")
        self.take("{")
        self.take("return")
        expression = self.parse_equality()
        self.take(";")
        self.take("}")
        self.take(kind="eof")
        return expression

    def parse_equality(self):
        expression = self.parse_additive()
        while self.token.value == "==":
            self.take("==")
            expression = ("binary", "==", expression, self.parse_additive())
        return expression

    def parse_additive(self):
        expression = self.parse_multiplicative()
        while self.token.value in ("+", "-"):
            operator = self.take().value
            expression = ("binary", operator, expression, self.parse_multiplicative())
        return expression

    def parse_multiplicative(self):
        expression = self.parse_unary()
        while self.token.value in ("*", "/"):
            operator = self.take().value
            expression = ("binary", operator, expression, self.parse_unary())
        return expression

    def parse_unary(self):
        if self.token.value == "-":
            self.take("-")
            return ("negate", self.parse_unary())
        return self.parse_primary()

    def parse_primary(self):
        if self.token.kind == "number":
            token = self.take(kind="number")
            value = int(token.value, 10)
            if value > MAX_LITERAL_MAGNITUDE:
                raise CompileError(
                    f"{self.path}:{token.line}:{token.column}: error: "
                    "integer literal outside signed 32-bit range"
                )
            return ("constant", value)
        if self.token.value == "(":
            self.take("(")
            expression = self.parse_equality()
            self.take(")")
            return expression
        self.fail("expected integer literal or parenthesized expression")


def emit(expression, lines, path, location):
    kind = expression[0]
    if kind == "constant":
        value = expression[1]
        if not MIN_I32 <= value <= MAX_I32:
            raise CompileError(
                f"{path}:{location.line}:{location.column}: error: "
                "integer literal outside signed 32-bit range"
            )
        lines.append(f"CONST_I32 {value}")
    elif kind == "negate":
        operand = expression[1]
        if operand[0] == "constant":
            value = -operand[1]
            if not MIN_I32 <= value <= MAX_I32:
                raise CompileError(
                    f"{path}:{location.line}:{location.column}: error: "
                    "integer literal outside signed 32-bit range"
                )
            lines.append(f"CONST_I32 {value}")
        else:
            lines.append("CONST_I32 0")
            emit(operand, lines, path, location)
            lines.append("SUB")
    else:
        _, operator, left, right = expression
        emit(left, lines, path, location)
        emit(right, lines, path, location)
        lines.append({"+": "ADD", "-": "SUB", "*": "MUL",
                      "/": "DIV_S", "==": "EQ"}[operator])


def compile_source(assembler_path, input_path, output_path):
    source_path = pathlib.Path(input_path)
    source = source_path.read_text(encoding="utf-8")
    parser = Parser(tokenize(source, source_path), source_path)
    expression = parser.parse()
    lines = [".entry start", "start:"]
    emit(expression, lines, source_path, parser.tokens[0])
    lines.append("HALT")

    assembler = pathlib.Path(__file__).with_name("asm-vm.py")
    with tempfile.TemporaryDirectory(prefix="cgvm-compile-") as directory:
        assembly_path = pathlib.Path(directory) / "program.asm"
        assembly_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        result = subprocess.run(
            [sys.executable, str(assembler), str(assembler_path),
             str(assembly_path), str(output_path)],
            check=False,
        )
    return result.returncode


def main():
    if len(sys.argv) != 4:
        raise SystemExit(USAGE)
    try:
        return compile_source(sys.argv[1], sys.argv[2], sys.argv[3])
    except (OSError, UnicodeError, CompileError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
