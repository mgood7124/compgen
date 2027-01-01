#!/usr/bin/env python3
"""Parse the CGVM MiniC subset and lower it to VM assembly."""
import re
from dataclasses import dataclass

MIN_I32 = -(1 << 31)
MAX_I32 = (1 << 31) - 1
MAX_LITERAL_MAGNITUDE = 1 << 31
KEYWORDS = {"else", "if", "int", "main", "return", "while"}


@dataclass(frozen=True)
class Token:
    kind: str
    value: str
    line: int
    column: int


class CompileError(Exception):
    pass


def tokenize(source, path):
    pattern = re.compile(
        r"(?P<space>\s+)|(?P<line_comment>//[^\r\n]*)|"
        r"(?P<block_comment>/\*[\s\S]*?\*/)|(?P<integer>[0-9]+)|"
        r"(?P<identifier>[A-Za-z_][A-Za-z0-9_]*)|"
        r"(?P<symbol>==|[=+\-*/{}();])|(?P<bad>.)"
    )
    tokens = []
    line, column = 1, 1
    for match in pattern.finditer(source):
        value = match.group()
        kind = match.lastgroup
        token_line, token_column = line, column
        if kind == "bad":
            raise CompileError(
                f"{path}:{line}:{column}: error: unexpected character {value!r}"
            )
        if kind not in ("space", "line_comment", "block_comment"):
            tokens.append(Token(kind, value, token_line, token_column))
        newlines = value.count("\n")
        if newlines:
            line += newlines
            column = len(value.rsplit("\n", 1)[-1]) + 1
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
        if ((value is not None and token.value != value)
                or (kind is not None and token.kind != kind)):
            expected = repr(value) if value is not None else kind
            got = "end of file" if token.kind == "eof" else repr(token.value)
            self.fail(f"expected {expected}, got {got}")
        self.index += 1
        return token

    def identifier(self):
        token = self.take(kind="identifier")
        if token.value in KEYWORDS:
            raise CompileError(
                f"{self.path}:{token.line}:{token.column}: error: "
                f"reserved word {token.value!r} cannot be an identifier"
            )
        return token

    def parse(self):
        self.take("int")
        self.take("main")
        self.take("(")
        self.take(")")
        body = self.parse_block()
        self.take(kind="eof")
        return body

    def parse_block(self):
        start = self.take("{")
        items = []
        while self.token.value != "}":
            if self.token.kind == "eof":
                self.fail("expected '}' before end of file")
            if self.token.value == "int":
                items.append(self.parse_declaration())
            else:
                items.append(self.parse_statement())
        self.take("}")
        return ("block", items, start)

    def parse_declaration(self):
        self.take("int")
        name = self.identifier()
        initializer = None
        if self.token.value == "=":
            self.take("=")
            initializer = self.parse_expression()
        self.take(";")
        return ("declaration", name.value, initializer, name)

    def parse_statement(self):
        if self.token.value == "{":
            return self.parse_block()
        if self.token.value == "return":
            keyword = self.take("return")
            expression = self.parse_expression()
            self.take(";")
            return ("return", expression, keyword)
        if self.token.value == "if":
            keyword = self.take("if")
            self.take("(")
            condition = self.parse_expression()
            self.take(")")
            consequent = self.parse_statement()
            alternate = None
            if self.token.value == "else":
                self.take("else")
                alternate = self.parse_statement()
            return ("if", condition, consequent, alternate, keyword)
        if self.token.value == "while":
            keyword = self.take("while")
            self.take("(")
            condition = self.parse_expression()
            self.take(")")
            body = self.parse_statement()
            return ("while", condition, body, keyword)
        if self.token.kind == "identifier":
            name = self.identifier()
            self.take("=")
            expression = self.parse_expression()
            self.take(";")
            return ("assignment", name.value, expression, name)
        self.fail("expected declaration, assignment, return, if, while, or block")

    def parse_expression(self):
        return self.parse_equality()

    def parse_equality(self):
        expression = self.parse_additive()
        while self.token.value == "==":
            operator = self.take("==")
            expression = (
                "binary", "==", expression, self.parse_additive(), operator
            )
        return expression

    def parse_additive(self):
        expression = self.parse_multiplicative()
        while self.token.value in ("+", "-"):
            operator = self.take()
            expression = (
                "binary", operator.value, expression,
                self.parse_multiplicative(), operator
            )
        return expression

    def parse_multiplicative(self):
        expression = self.parse_unary()
        while self.token.value in ("*", "/"):
            operator = self.take()
            expression = (
                "binary", operator.value, expression, self.parse_unary(), operator
            )
        return expression

    def parse_unary(self):
        if self.token.value == "-":
            operator = self.take("-")
            return ("negate", self.parse_unary(), operator)
        return self.parse_primary()

    def parse_primary(self):
        if self.token.kind == "integer":
            token = self.take(kind="integer")
            value = int(token.value, 10)
            if value > MAX_LITERAL_MAGNITUDE:
                raise CompileError(
                    f"{self.path}:{token.line}:{token.column}: error: "
                    "integer literal outside signed 32-bit range"
                )
            return ("constant", value, token)
        if self.token.kind == "identifier":
            token = self.identifier()
            return ("variable", token.value, token)
        if self.token.value == "(":
            self.take("(")
            expression = self.parse_expression()
            self.take(")")
            return expression
        self.fail("expected integer, variable, or parenthesized expression")


class Compiler:
    def __init__(self, source_path, local_limit, stack_limit):
        self.source_path = source_path
        self.local_limit = local_limit
        self.stack_limit = stack_limit
        self.lines = []
        self.scopes = []
        self.next_local = 0
        self.next_label = 0

    def label(self):
        value = f"L{self.next_label}"
        self.next_label += 1
        return value

    def declare(self, name, token):
        scope = self.scopes[-1]
        if name in scope:
            self.fail(token, f"duplicate local {name!r}")
        if self.next_local >= self.local_limit:
            self.fail(token, f"VM local limit ({self.local_limit}) exceeded")
        slot = self.next_local
        self.next_local += 1
        scope[name] = slot
        return slot

    def lookup(self, name, token):
        for scope in reversed(self.scopes):
            if name in scope:
                return scope[name]
        self.fail(token, f"unknown local {name!r}")

    def fail(self, token, message):
        raise CompileError(
            f"{self.source_path}:{token.line}:{token.column}: error: {message}"
        )

    def expression_peak(self, expression):
        kind = expression[0]
        if kind in ("constant", "variable"):
            return 1
        if kind == "negate":
            operand = expression[1]
            if operand[0] == "constant":
                return 1
            return 1 + self.expression_peak(operand)
        left_peak = self.expression_peak(expression[2])
        right_peak = self.expression_peak(expression[3])
        return max(left_peak, 1 + right_peak)

    def emit_expression(self, expression):
        token = expression[-1]
        peak = self.expression_peak(expression)
        if peak > self.stack_limit:
            self.fail(token, f"VM stack limit ({self.stack_limit}) exceeded")
        self._emit_expression(expression)

    def _emit_expression(self, expression):
        kind = expression[0]
        if kind == "constant":
            value = expression[1]
            token = expression[2]
            if value > MAX_I32:
                self.fail(token, "integer literal outside signed 32-bit range")
            self.lines.append(f"CONST_I32 {value}")
        elif kind == "variable":
            slot = self.lookup(expression[1], expression[2])
            self.lines.append(f"LOAD_LOCAL {slot}")
        elif kind == "negate":
            operand = expression[1]
            if operand[0] == "constant":
                value = -operand[1]
                if not MIN_I32 <= value <= MAX_I32:
                    self.fail(expression[2], "integer literal outside signed 32-bit range")
                self.lines.append(f"CONST_I32 {value}")
            else:
                self.lines.append("CONST_I32 0")
                self._emit_expression(operand)
                self.lines.append("SUB")
        else:
            _, operator, left, right, _token = expression
            self._emit_expression(left)
            self._emit_expression(right)
            self.lines.append({
                "+": "ADD",
                "-": "SUB",
                "*": "MUL",
                "/": "DIV_S",
                "==": "EQ",
            }[operator])

    def compile_block(self, items, new_scope=True):
        if new_scope:
            self.scopes.append({})
        for item in items:
            self.compile_item(item)
        if new_scope:
            self.scopes.pop()

    def compile_item(self, item):
        kind = item[0]
        if kind == "declaration":
            _, name, initializer, token = item
            slot = self.declare(name, token)
            if initializer is None:
                self.lines.append("CONST_I32 0")
            else:
                self.emit_expression(initializer)
            self.lines.append(f"STORE_LOCAL {slot}")
        elif kind == "block":
            self.compile_block(item[1])
        elif kind == "assignment":
            _, name, expression, token = item
            slot = self.lookup(name, token)
            self.emit_expression(expression)
            self.lines.append(f"STORE_LOCAL {slot}")
        elif kind == "return":
            self.emit_expression(item[1])
            self.lines.append("HALT")
        elif kind == "if":
            _, condition, consequent, alternate, _token = item
            else_label = self.label()
            self.emit_expression(condition)
            self.lines.append(f"JZ {else_label}")
            self.compile_item(consequent)
            if alternate is None:
                self.lines.append(f"{else_label}:")
            else:
                end_label = self.label()
                self.lines.append(f"JMP {end_label}")
                self.lines.append(f"{else_label}:")
                self.compile_item(alternate)
                self.lines.append(f"{end_label}:")
        elif kind == "while":
            _, condition, body, _token = item
            start_label = self.label()
            end_label = self.label()
            self.lines.append(f"{start_label}:")
            self.emit_expression(condition)
            self.lines.append(f"JZ {end_label}")
            self.compile_item(body)
            self.lines.append(f"JMP {start_label}")
            self.lines.append(f"{end_label}:")
        else:
            self.fail(item[-1], f"unsupported statement {kind!r}")

    def compile(self, body):
        self.lines.extend([".entry entry", "entry:"])
        self.compile_block(body[1])
        self.lines.extend(["CONST_I32 0", "HALT"])
        return "\n".join(self.lines) + "\n"


def compile_source(source, source_path, local_limit, stack_limit):
    parser = Parser(tokenize(source, source_path), source_path)
    body = parser.parse()
    return Compiler(source_path, local_limit, stack_limit).compile(body)
