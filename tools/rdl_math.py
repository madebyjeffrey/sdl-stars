#!/usr/bin/env python3
"""Small review evaluator for the declarative race-math RDL subset.

This is not a production RDL runtime or a typechecker. Its primitives are
generic arithmetic/record/collection operations; game formulas live in .rdl.
"""

import argparse
import json
import math
from pathlib import Path
import re
import struct


TOKEN = re.compile(r'\s+|//[^\n]*|"(?:\\.|[^"\\])*"|\d+(?:\.\d+)?|[A-Za-z_]\w*|=>|==|!=|<=|>=|<<|>>|[{}\[\](),.;:=+*/%&|^~<>!-]')
PRECEDENCE = {"OR": 1, "AND": 2, "|": 3, "^": 4, "&": 5,
              "==": 6, "!=": 6, "<": 7, ">": 7, "<=": 7, ">=": 7,
              "<<": 8, ">>": 8, "+": 9, "-": 9, "*": 10, "/": 10, "%": 10}


def ObjectFieldOrder(fields):
    """Resolve explicit self.field dependencies without declaration-order effects."""
    expressions = {name: expression for _, name, expression in fields}
    if len(expressions) != len(fields):
        raise ValueError("duplicate object property")

    def References(value):
        if isinstance(value, tuple) and len(value) == 3 and value[:2] == ("field", ("name", "self")):
            yield value[2]
        elif value == ("name", "self"):
            raise ValueError("object properties use self.property; whole-object self is not a value")
        elif isinstance(value, (tuple, list)):
            for child in value:
                yield from References(child)

    order, active, seen = [], set(), set()

    def Visit(name):
        if name not in expressions:
            raise ValueError("unknown object property self." + name)
        if name in active:
            raise ValueError("cyclic object property self." + name)
        if name in seen:
            return
        active.add(name)
        for child in References(expressions[name]):
            Visit(child)
        active.remove(name)
        seen.add(name)
        order.append(name)

    for name in expressions:
        Visit(name)
    return order


class Parser:
    def __init__(self, text):
        self.tokens = []
        i = 0
        while i < len(text):
            match = TOKEN.match(text, i)
            if not match:
                raise ValueError(f"unrecognized RDL at {text[i:i+50]!r}")
            token = match.group()
            if not token.isspace() and not token.startswith("//"):
                self.tokens.append(token)
            i = match.end()
        self.tokens.append("<end>")
        self.i = 0

    def take(self, expected=None):
        token = self.tokens[self.i]
        if expected is not None and token != expected:
            raise ValueError(f"expected {expected}, got {token}; near {self.tokens[max(0,self.i-6):self.i+6]}")
        self.i += 1
        return token

    def peek(self):
        return self.tokens[self.i]

    def expression(self, minimum=0):
        token = self.take()
        if token in ("-", "+", "~", "NOT"):
            left = ("unary", token, self.expression(11))
        elif token == "IF":
            condition = self.expression()
            self.take("THEN")
            yes = self.expression()
            self.take("ELSE")
            left = ("if", condition, yes, self.expression())
        elif token == "LET":
            bindings = []
            while True:
                name = self.take()
                self.take("=")
                bindings.append((name, self.expression()))
                if self.peek() != "LET":
                    break
                self.take()
            self.take("RETURN")
            left = ("let", bindings, self.expression())
        elif token == "FROM":
            clauses = []
            while True:
                source = self.expression()
                self.take("AS")
                clauses.append(("from", self.take(), source))
                while self.peek() in ("WHERE", "LET"):
                    clause = self.take()
                    if clause == "WHERE":
                        clauses.append(("where", self.expression()))
                    else:
                        name = self.take()
                        self.take("=")
                        clauses.append(("let", name, self.expression()))
                if self.peek() != "FROM":
                    break
                self.take()
            self.take("RETURN")
            left = ("query", clauses, self.expression())
        elif token == "(":
            left = self.expression()
            self.take(")")
        elif token == "[":
            values = []
            while self.peek() != "]":
                values.append(self.expression())
                if self.peek() != ",":
                    break
                self.take()
            self.take("]")
            left = ("list", values)
        elif token == "{":
            fields = []
            while self.peek() != "}":
                key = self.take()
                key = json.loads(key) if key.startswith('"') else key
                self.take(":")
                fields.append((key, self.expression()))
                if self.peek() != ",":
                    break
                self.take()
            self.take("}")
            left = ("record", fields)
        elif token.startswith('"'):
            left = ("literal", json.loads(token))
        elif token[0].isdigit():
            left = ("literal", float(token) if "." in token else int(token))
        elif token in ("true", "false"):
            left = ("literal", token == "true")
        elif self.peek() == "=>":
            self.take()
            left = ("lambda", token, self.expression())
        else:
            left = ("name", token)
        while True:
            token = self.peek()
            if token == ".":
                self.take()
                left = ("field", left, self.take())
            elif token == "[":
                self.take()
                index = self.expression()
                self.take("]")
                left = ("index", left, index)
            elif token == "(":
                self.take()
                args = []
                while self.peek() != ")":
                    args.append(self.expression())
                    if self.peek() != ",":
                        break
                    self.take()
                self.take(")")
                left = ("call", left, args)
            elif token in PRECEDENCE and PRECEDENCE[token] >= minimum:
                self.take()
                left = ("binary", token, left, self.expression(PRECEDENCE[token] + 1))
            else:
                break
        return left

    def declarations(self):
        results = []
        while self.peek() != "<end>":
            if self.peek() == "include":
                self.take()
                path = json.loads(self.take())
                self.take(";")
                results.append(("include", path))
                continue
            typename, name = self.take(), self.take()
            parameters = None
            if self.peek() == "{":
                self.take()
                fields = []
                while self.peek() != "}":
                    fieldtype, fieldname = self.take(), self.take()
                    self.take("=")
                    fields.append((fieldtype, fieldname, self.expression()))
                    self.take(";")
                self.take("}")
                if self.peek() == ";":
                    self.take()
                ObjectFieldOrder(fields)
                results.append((typename, name, None, ("object", fields)))
                continue
            if self.peek() == "(":
                self.take()
                parameters = []
                while self.peek() != ")":
                    self.take()  # Parameter type is documentary in this evaluator.
                    parameters.append(self.take())
                    if self.peek() != ",":
                        break
                    self.take()
                self.take(")")
            self.take("=")
            body = self.expression()
            self.take(";")
            results.append((typename, name, parameters, body))
        return results


def Div(x, y):
    if not isinstance(x, int) or not isinstance(y, int):
        raise ValueError("DIV requires integer operands")
    if y == 0:
        raise ValueError("undefined integer division by zero")
    return (abs(x) // abs(y)) * (-1 if (x < 0) != (y < 0) else 1)


def Wrap(x, bits, signed):
    x = int(x) % (1 << bits)
    return x - (1 << bits) if signed and x >= (1 << (bits - 1)) else x


def Freeze(value):
    if isinstance(value, dict):
        return ("record", tuple((k, Freeze(v)) for k, v in sorted(value.items())))
    if isinstance(value, list):
        return ("list", tuple(Freeze(v) for v in value))
    if isinstance(value, float):
        return ("float", struct.pack("!d", value))
    return (type(value).__name__, value)


class Runtime:
    def __init__(self, path):
        self.definitions = {}
        self.types = {}
        self.constants = {}
        self.files = set()
        self.active = set()
        self.builtins = {
            "ABS": abs, "MIN": min, "MAX": max, "CLAMP": lambda x, low, high: min(high, max(low, x)),
            "DIV": Div, "LEN": len, "RANGE": lambda low, high: list(range(low, high)),
            "F64": float, "SQRT64": math.sqrt, "TRUNC_I32": lambda x: Wrap(math.trunc(x), 32, True),
            "UTF8": lambda value: list(value.encode("utf-8")),
            "I8": lambda x: Wrap(x, 8, True), "U8": lambda x: Wrap(x, 8, False),
            "I16": lambda x: Wrap(x, 16, True), "U16": lambda x: Wrap(x, 16, False),
            "I32": lambda x: Wrap(x, 32, True), "U32": lambda x: Wrap(x, 32, False),
            "WITH": lambda original, changes: {**original, **changes},
            "SET": lambda original, index, value: [value if i == index else x for i, x in enumerate(original)],
        }
        self._load(Path(path))
        self.cache = {}
        self.calls = 0
        self.validate()

    def validate(self):
        reducers = {"MAP", "ALL", "ANY", "FOLD", "SUM", "SUM_I32", "SUM_F64", "PRODUCT_I32"}
        globals_ = set(self.definitions) | set(self.builtins) | reducers
        dependencies = {}

        def Check(node, bound, used):
            kind = node[0]
            if kind == "name":
                if node[1] not in bound and node[1] not in globals_:
                    raise ValueError("unbound RDL name " + node[1])
                if node[1] in self.definitions and node[1] not in bound:
                    used.add(node[1])
            elif kind in ("literal",):
                return
            elif kind == "let":
                bound = set(bound)
                for name, expression in node[1]:
                    Check(expression, bound, used)
                    bound.add(name)
                Check(node[2], bound, used)
            elif kind == "query":
                bound = set(bound)
                for clause in node[1]:
                    Check(clause[-1], bound, used)
                    if clause[0] != "where":
                        bound.add(clause[1])
                Check(node[2], bound, used)
            elif kind == "lambda":
                Check(node[2], bound | {node[1]}, used)
            elif kind == "field":
                Check(node[1], bound, used)
            elif kind == "record":
                for _, expression in node[1]:
                    Check(expression, bound, used)
            elif kind == "object":
                ObjectFieldOrder(node[1])
                for _, _, expression in node[1]:
                    Check(expression, bound | {"self"}, used)
            elif kind == "list":
                for expression in node[1]:
                    Check(expression, bound, used)
            elif kind == "call":
                Check(node[1], bound, used)
                for expression in node[2]:
                    Check(expression, bound, used)
            else:
                for expression in node[1:]:
                    if isinstance(expression, tuple):
                        Check(expression, bound, used)

        for name, (parameters, body) in self.definitions.items():
            used = set()
            Check(body, set(parameters or []), used)
            dependencies[name] = used
        seen, active = set(), set()

        def Visit(name):
            if name in active:
                raise ValueError("cyclic declarative dependency " + name)
            if name in seen:
                return
            active.add(name)
            for child in dependencies[name]:
                Visit(child)
            active.remove(name)
            seen.add(name)

        for name in dependencies:
            Visit(name)

    def _load(self, path):
        path = path.resolve()
        if path in self.files:
            return
        self.files.add(path)
        for declaration in Parser(path.read_text(encoding="utf-8")).declarations():
            if declaration[0] == "include":
                self._load(path.parent / declaration[1])
            else:
                typename, name, parameters, body = declaration
                if name in self.definitions:
                    raise ValueError("duplicate definition " + name)
                self.definitions[name] = (parameters, body)
                self.types[name] = typename

    def constant(self, name):
        if name not in self.constants:
            if name in self.active:
                raise ValueError("cyclic constant " + name)
            self.active.add(name)
            parameters, body = self.definitions[name]
            if parameters is not None:
                raise ValueError("function requires arguments: " + name)
            self.constants[name] = self.evaluate(body, {})
            self.active.remove(name)
        return self.constants[name]

    def call(self, name, *args):
        if name in self.builtins:
            return self.builtins[name](*args)
        parameters, body = self.definitions[name]
        if parameters is None or len(parameters) != len(args):
            raise ValueError("argument count for " + name)
        key = (name, Freeze(list(args)))
        if key not in self.cache:
            if key in self.active:
                raise ValueError("recursive function dependency " + name)
            self.active.add(key)
            self.calls += 1
            result = self.evaluate(body, dict(zip(parameters, args)))
            self.active.remove(key)
            if len(self.cache) > 100000:
                self.cache.clear()
            self.cache[key] = result
        return self.cache[key]

    def evaluate(self, node, env):
        kind = node[0]
        if kind == "literal":
            return node[1]
        if kind == "name":
            return env[node[1]] if node[1] in env else self.constant(node[1])
        if kind == "list":
            return [self.evaluate(n, env) for n in node[1]]
        if kind == "record":
            return {k: self.evaluate(n, env) for k, n in node[1]}
        if kind == "object":
            expressions = {name: expression for _, name, expression in node[1]}
            result = {}
            for name in ObjectFieldOrder(node[1]):
                result[name] = self.evaluate(expressions[name], {**env, "self": result})
            return result
        if kind == "field":
            return self.evaluate(node[1], env)[node[2]]
        if kind == "index":
            container = self.evaluate(node[1], env)
            index = self.evaluate(node[2], env)
            if isinstance(container, list) and not 0 <= index < len(container):
                raise ValueError("array index outside domain")
            return container[index]
        if kind == "if":
            return self.evaluate(node[2] if self.evaluate(node[1], env) else node[3], env)
        if kind == "let":
            env = dict(env)
            for name, value in node[1]:
                env[name] = self.evaluate(value, env)
            return self.evaluate(node[2], env)
        if kind == "call":
            if node[1][0] != "name":
                raise ValueError("only named pure functions are callable")
            return self.call(node[1][1], *(self.evaluate(n, env) for n in node[2]))
        if kind == "unary":
            value = self.evaluate(node[2], env)
            return {"-": lambda: -value, "+": lambda: value, "~": lambda: ~value,
                    "NOT": lambda: not value}[node[1]]()
        if kind == "binary":
            op = node[1]
            x = self.evaluate(node[2], env)
            if op == "AND":
                return bool(x and self.evaluate(node[3], env))
            if op == "OR":
                return bool(x or self.evaluate(node[3], env))
            y = self.evaluate(node[3], env)
            if op == "/" and (not isinstance(x, float) or not isinstance(y, float)):
                raise ValueError("use DIV for integers; / requires two binary64 operands")
            return {"+": lambda: x+y, "-": lambda: x-y, "*": lambda: x*y, "/": lambda: x/y,
                    "%": lambda: x-Div(x,y)*y, "<<": lambda: x << y, ">>": lambda: x >> y,
                    "&": lambda: x & y, "|": lambda: x | y, "^": lambda: x ^ y,
                    "==": lambda: x==y, "!=": lambda: x!=y, "<": lambda: x<y,
                    ">": lambda: x>y, "<=": lambda: x<=y, ">=": lambda: x>=y}[op]()
        if kind == "query":
            rows = [dict(env)]
            for clause in node[1]:
                if clause[0] == "from":
                    rows = [{**row, clause[1]: value} for row in rows for value in self.evaluate(clause[2], row)]
                elif clause[0] == "where":
                    rows = [row for row in rows if self.evaluate(clause[1], row)]
                else:
                    rows = [{**row, clause[1]: self.evaluate(clause[2], row)} for row in rows]
            result = node[2]
            if result[0] != "call" or result[1][0] != "name":
                raise ValueError("query RETURN requires an explicit reducer")
            name, args = result[1][1], result[2]
            if name == "FOLD":
                value = self.evaluate(args[0], env)
                if args[1][0] != "lambda":
                    raise ValueError("FOLD requires an accumulator binding")
                for row in rows:
                    value = self.evaluate(args[1][2], {**row, args[1][1]: value})
                return value
            values = [self.evaluate(args[0], row) for row in rows]
            if name == "MAP":
                return values
            if name == "ALL":
                return all(values)
            if name == "ANY":
                return any(values)
            if name in ("SUM", "SUM_I32", "SUM_F64", "PRODUCT_I32"):
                value = 0.0 if name == "SUM_F64" else 1 if name == "PRODUCT_I32" else 0
                for x in values:
                    value = value * x if name == "PRODUCT_I32" else value + x
                    if name in ("SUM_I32", "PRODUCT_I32"):
                        value = Wrap(value, 32, True)
                return value
            raise ValueError("unknown reducer " + name)
        raise ValueError("unknown expression " + kind)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("entry", type=Path)
    parser.add_argument("--function")
    parser.add_argument("--args", default="[]", help="JSON array of function arguments")
    args = parser.parse_args()
    runtime = Runtime(args.entry)
    if args.function:
        print(json.dumps(runtime.call(args.function, *json.loads(args.args)), ensure_ascii=False, indent=2))
    else:
        print(f"Parsed {len(runtime.definitions)} definitions from {len(runtime.files)} files")


if __name__ == "__main__":
    main()
