#!/usr/bin/env python3
"""Mathot Language Server (LSP 3.17 over stdio) and static analyzer.

Usage:
  python3 tools/mathot_lsp.py [--root <dir>]
  python3 tools/mathot_lsp.py --check <file_or_dir> [--root <dir>] [--json]
  python3 tools/mathot_lsp.py --print-editor-config <vscode|neovim|zed|helix>
  python3 tools/mathot_lsp.py --help

Standard library only (Python 3.9+). No third-party packages.
"""

from __future__ import annotations

from dataclasses import dataclass, field
import json
import os
from pathlib import Path
import re
import struct
import sys
from urllib.parse import urlparse
from urllib.request import url2pathname

sys.dont_write_bytecode = True

TOOLS_DIR = Path(__file__).resolve().parent
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import rules_bridge as rb  # noqa: E402

SEVERITY_ERROR = 1
SEVERITY_WARNING = 2
SEVERITY_INFO = 3
SEVERITY_HINT = 4

SCRIPT_SUFFIXES = (".mt2", ".mtscript")
SCENE_SUFFIX = ".mtscene"
INPUT_SUFFIX = ".input"
RULES_SUFFIX = ".rules"
UI_SUFFIX = ".ui"

SKIP_DIR_NAMES = {".git", "dist", "__pycache__", ".hg", ".svn", "node_modules"}

SCANCODE_NAMES: dict[int, str] = {
    4: "A", 5: "B", 6: "C", 7: "D", 8: "E", 9: "F", 10: "G", 11: "H",
    12: "I", 13: "J", 14: "K", 15: "L", 16: "M", 17: "N", 18: "O", 19: "P",
    20: "Q", 21: "R", 22: "S", 23: "T", 24: "U", 25: "V", 26: "W", 27: "X",
    28: "Y", 29: "Z",
    30: "1", 31: "2", 32: "3", 33: "4", 34: "5", 35: "6", 36: "7", 37: "8",
    38: "9", 39: "0",
    40: "Enter", 41: "Escape", 42: "Backspace", 43: "Tab", 44: "Space",
    45: "Minus", 46: "Equals", 47: "LeftBracket", 48: "RightBracket",
    49: "Backslash", 50: "NonUsHash", 51: "Semicolon", 52: "Apostrophe",
    53: "Grave", 54: "Comma", 55: "Period", 56: "Slash", 57: "CapsLock",
    58: "F1", 59: "F2", 60: "F3", 61: "F4", 62: "F5", 63: "F6", 64: "F7",
    65: "F8", 66: "F9", 67: "F10", 68: "F11", 69: "F12",
    70: "PrintScreen", 71: "ScrollLock", 72: "Pause", 73: "Insert",
    74: "Home", 75: "PageUp", 76: "Delete", 77: "End", 78: "PageDown",
    79: "Right", 80: "Left", 81: "Down", 82: "Up",
    83: "NumLockClear", 84: "KpDivide", 85: "KpMultiply", 86: "KpMinus",
    87: "KpPlus", 88: "KpEnter", 89: "Kp1", 90: "Kp2", 91: "Kp3", 92: "Kp4",
    93: "Kp5", 94: "Kp6", 95: "Kp7", 96: "Kp8", 97: "Kp9", 98: "Kp0",
    99: "KpPeriod",
    224: "LCtrl", 225: "LShift", 226: "LAlt", 227: "LGui",
    228: "RCtrl", 229: "RShift", 230: "RAlt", 231: "RGui",
}

GAMEPAD_BUTTON_NAMES: dict[int, str] = {
    1: "South", 2: "East", 3: "West", 4: "North", 5: "Back", 6: "Guide",
    7: "Start", 8: "LeftStick", 9: "RightStick", 10: "LeftShoulder",
    11: "RightShoulder", 12: "DpadUp",
}

GAMEPAD_AXIS_NAMES: dict[int, str] = {
    0: "LeftX", 1: "LeftY", 2: "RightX", 3: "RightY", 4: "TriggerLeft",
    5: "TriggerRight",
}

SCRIPT_KEYWORDS = (
    "let", "if", "else", "while", "return", "fn", "struct", "enum", "array",
    "true", "false", "yield", "wait_frames", "wait_seconds", "await_event",
    "len", "int", "bool", "fixed",
)

TYPE_KEYWORDS = ("int", "bool", "fixed")

PLAYGROUND_HOST_SPECS: tuple[tuple[str, tuple[str, ...], str, str, str], ...] = (
    ("clear", ("int", "int", "int"), "int", "world_write",
     "Clear the playground canvas with an RGB colour."),
    ("rect", ("int", "int", "int", "int", "int", "int", "int"), "int",
     "world_write", "Fill a rectangle with an RGB colour."),
    ("circle", ("int", "int", "int", "int", "int", "int"), "int",
     "world_write", "Fill a circle with an RGB colour."),
    ("glow", ("int", "int", "int", "int", "int", "int"), "int",
     "world_write", "Draw a soft glow disc."),
    ("line", ("int", "int", "int", "int", "int", "int", "int"), "int",
     "world_write", "Stroke a line with an RGB colour."),
    ("log_int", ("int",), "int", "ui", "Append an integer to the log panel."),
    ("key_x", (), "int", "world_read", "Horizontal input direction (-1, 0, 1)."),
    ("key_y", (), "int", "world_read", "Vertical input direction (-1, 0, 1)."),
    ("key_action", (), "int", "world_read", "Action key state (0 or 1)."),
    ("frame", (), "int", "world_read", "Frames elapsed since start."),
    ("canvas_w", (), "int", "world_read", "Canvas width in pixels."),
    ("canvas_h", (), "int", "world_read", "Canvas height in pixels."),
)

ALL_HOST_SPECS = tuple(rb.HOST_SPECS) + PLAYGROUND_HOST_SPECS
HOST_BY_NAME = {spec[0]: spec for spec in ALL_HOST_SPECS}


def utf16_len(text: str) -> int:
    total = 0
    for ch in text:
        total += 2 if ord(ch) > 0xFFFF else 1
    return total


def index_to_utf16_col(line_text: str, index: int) -> int:
    if index <= 0:
        return 0
    if index > len(line_text):
        index = len(line_text)
    return utf16_len(line_text[:index])


def utf16_col_to_index(line_text: str, utf16_col: int) -> int:
    if utf16_col <= 0:
        return 0
    units = 0
    for i, ch in enumerate(line_text):
        width = 2 if ord(ch) > 0xFFFF else 1
        if units + width > utf16_col:
            return i
        units += width
        if units == utf16_col:
            return i + 1
    return len(line_text)


def path_to_uri(path: Path) -> str:
    try:
        return path.resolve().as_uri()
    except ValueError:
        return "file://" + str(path)


def uri_to_path(uri: str) -> Path:
    parsed = urlparse(uri)
    if parsed.scheme and parsed.scheme != "file":
        raise ValueError(f"unsupported URI scheme: {parsed.scheme}")
    raw = url2pathname(parsed.path)
    if parsed.netloc and parsed.netloc not in ("", "localhost"):
        raw = f"//{parsed.netloc}{raw}"
    if os.name == "nt" and raw.startswith("/") and len(raw) > 2 and raw[2] == ":":
        raw = raw[1:]
    return Path(raw)


@dataclass
class Diagnostic:
    line: int
    col: int
    end_line: int
    end_col: int
    severity: int
    message: str
    code: str = ""

    def to_lsp(self, lines: list[str]) -> dict:
        return {
            "range": {
                "start": {
                    "line": self.line,
                    "character": index_to_utf16_col(
                        lines[self.line] if self.line < len(lines) else "", self.col),
                },
                "end": {
                    "line": self.end_line,
                    "character": index_to_utf16_col(
                        lines[self.end_line] if self.end_line < len(lines) else "",
                        self.end_col),
                },
            },
            "severity": self.severity,
            "source": "mathot",
            "message": self.message,
            **({"code": self.code} if self.code else {}),
        }


@dataclass
class Symbol:
    kind: str
    name: str
    line: int
    col: int
    end_line: int
    end_col: int
    detail: str = ""
    type_name: str = ""
    struct_name: str = ""
    elem: str = ""
    container: str = ""
    value: int = 0

    def to_lsp(self, lines: list[str]) -> dict:
        kinds = {
            "enum": 10, "enum_member": 22, "struct": 23, "struct_field": 8,
            "fn": 12, "param": 13, "var": 13, "event": 24, "node": 19,
            "action": 13,
        }
        return {
            "name": self.name,
            "detail": self.detail,
            "kind": kinds.get(self.kind, 13),
            "range": {
                "start": {"line": self.line,
                          "character": index_to_utf16_col(
                              lines[self.line] if self.line < len(lines) else "",
                              self.col)},
                "end": {"line": self.end_line,
                        "character": index_to_utf16_col(
                            lines[self.end_line] if self.end_line < len(lines) else "",
                            self.end_col)},
            },
            "selectionRange": {
                "start": {"line": self.line,
                          "character": index_to_utf16_col(
                              lines[self.line] if self.line < len(lines) else "",
                              self.col)},
                "end": {"line": self.end_line,
                        "character": index_to_utf16_col(
                            lines[self.end_line] if self.end_line < len(lines) else "",
                            self.end_col)},
            },
        }


@dataclass
class Token:
    kind: str
    text: str
    line: int
    col: int
    end_line: int
    end_col: int
    num: int = 0


class _ParseError(Exception):
    pass


class Lexer:
    """Mirror of the Script 2.0 lexer in src/script/script2_compiler.c."""

    def __init__(self, text: str) -> None:
        self.text = text
        self.pos = 0
        self.line = 0
        self.col = 0
        self.tokens: list[Token] = []
        self.diags: list[Diagnostic] = []

    def _peek(self, offset: int = 0) -> str:
        idx = self.pos + offset
        return self.text[idx] if idx < len(self.text) else ""

    def _advance(self) -> str:
        ch = self.text[self.pos]
        self.pos += 1
        if ch == "\n":
            self.line += 1
            self.col = 0
        else:
            self.col += 1
        return ch

    def _fail(self, line: int, col: int, message: str) -> None:
        self.diags.append(Diagnostic(line, col, line, col + 1, SEVERITY_ERROR,
                                     message, "syntax"))

    def _skip_ws(self) -> None:
        while True:
            while self._peek() and self._peek() in " \t\r\n\v\f":
                self._advance()
            if self._peek() == "/" and self._peek(1) == "/":
                while self._peek() and self._peek() != "\n":
                    self._advance()
            else:
                break

    def tokenize(self) -> list[Token]:
        while True:
            self._skip_ws()
            if not self._peek():
                break
            start_line, start_col = self.line, self.col
            ch = self._peek()
            if ch.isdigit() and ch.isascii():
                self._lex_number(start_line, start_col)
                continue
            if ch == '"':
                self._lex_string(start_line, start_col)
                continue
            if ch.isascii() and (ch.isalpha() or ch == "_"):
                self._lex_ident(start_line, start_col)
                continue
            self._lex_operator(start_line, start_col)
        self.tokens.append(Token("eof", "", self.line, self.col, self.line,
                                 self.col))
        return self.tokens

    def _lex_number(self, line: int, col: int) -> None:
        whole = 0
        while self._peek().isdigit() and self._peek().isascii():
            d = ord(self._advance()) - 48
            if whole > (rb.INT64_MAX - d) // 10:
                self._fail(line, col, "integer literal overflow")
                self.tokens.append(Token("invalid", "", line, col, self.line,
                                         self.col))
                return
            whole = whole * 10 + d
        if self._peek() == "." and self._peek(1).isdigit():
            self._advance()
            frac = 0
            digits = 0
            while self._peek().isdigit() and self._peek().isascii():
                if digits >= 6:
                    self._fail(line, col, "fixed literal exceeds 6 decimals")
                    self.tokens.append(Token("invalid", "", line, col,
                                             self.line, self.col))
                    return
                frac = frac * 10 + (ord(self._advance()) - 48)
                digits += 1
            while digits < 6:
                frac *= 10
                digits += 1
            if whole > (rb.INT64_MAX - frac) // rb.FIXED_SCALE:
                self._fail(line, col, "fixed literal overflow")
                self.tokens.append(Token("invalid", "", line, col, self.line,
                                         self.col))
                return
            self.tokens.append(Token("fixed", "", line, col, self.line,
                                     self.col,
                                     whole * rb.FIXED_SCALE + frac))
            return
        self.tokens.append(Token("int", "", line, col, self.line, self.col,
                                 whole))

    def _lex_string(self, line: int, col: int) -> None:
        self._advance()
        chars: list[str] = []
        while self._peek() and self._peek() != '"':
            ch = self._advance()
            if ord(ch) < 32 or ord(ch) == 127:
                self._fail(line, col, "control character in string literal")
                self.tokens.append(Token("invalid", "", line, col, self.line,
                                         self.col))
                return
            if len("".join(chars).encode("utf-8")) + len(ch.encode("utf-8")) >= 32:
                self._fail(line, col, "string literal exceeds 31 bytes")
                self.tokens.append(Token("invalid", "", line, col, self.line,
                                         self.col))
                return
            chars.append(ch)
        if self._peek() != '"':
            self._fail(line, col, "unterminated string literal")
            self.tokens.append(Token("invalid", "", line, col, self.line,
                                     self.col))
            return
        self._advance()
        text = "".join(chars)
        if not text:
            self._fail(line, col, "empty event string literal")
            self.tokens.append(Token("invalid", "", line, col, self.line,
                                     self.col))
            return
        self.tokens.append(Token("string", text, line, col, self.line,
                                 self.col))

    def _lex_ident(self, line: int, col: int) -> None:
        chars: list[str] = []
        while True:
            ch = self._peek()
            if ch and ch.isascii() and (ch.isalnum() or ch == "_"):
                if len(chars) >= 31:
                    self._fail(line, col, "identifier exceeds 31 chars")
                    self.tokens.append(Token("invalid", "", line, col,
                                             self.line, self.col))
                    return
                chars.append(self._advance())
            else:
                break
        text = "".join(chars)
        kind = "kw" if text in SCRIPT_KEYWORDS else "ident"
        self.tokens.append(Token(kind, text, line, col, self.line, self.col))

    def _lex_operator(self, line: int, col: int) -> None:
        two = self.text[self.pos:self.pos + 2]
        if two in ("->", "==", "!=", "<=", ">=", "&&", "||"):
            self._advance()
            self._advance()
            self.tokens.append(Token("op", two, line, col, self.line, self.col))
            return
        ch = self._advance()
        if ch in "(){}[];,:.":
            self.tokens.append(Token("op", ch, line, col, self.line, self.col))
            return
        if ch in "=+-*/%<>!":
            self.tokens.append(Token("op", ch, line, col, self.line, self.col))
            return
        self._fail(line, col, "unexpected character")
        self.tokens.append(Token("invalid", ch, line, col, self.line, self.col))


@dataclass
class EnumInfo:
    name: str
    line: int
    col: int
    end_line: int
    end_col: int
    members: dict[str, tuple[int, int, int, int, int]] = field(default_factory=dict)


@dataclass
class StructInfo:
    name: str
    line: int
    col: int
    end_line: int
    end_col: int
    fields: dict[str, tuple[str, int, int, int, int]] = field(default_factory=dict)


@dataclass
class FuncInfo:
    name: str
    line: int
    col: int
    end_line: int
    end_col: int
    params: list[tuple[str, str, int, int, int, int]] = field(default_factory=list)
    ret: str = "int"


@dataclass
class LocalInfo:
    name: str
    type_name: str
    struct_name: str
    elem: str
    line: int
    col: int
    end_line: int
    end_col: int
    container: str = ""
    is_param: bool = False


@dataclass
class ScriptAnalysis:
    diagnostics: list[Diagnostic] = field(default_factory=list)
    symbols: list[Symbol] = field(default_factory=list)
    refs: list[tuple[str, int, int, int, int]] = field(default_factory=list)
    events: list[tuple[str, int, int, int, int]] = field(default_factory=list)
    enums: dict[str, EnumInfo] = field(default_factory=dict)
    structs: dict[str, StructInfo] = field(default_factory=dict)
    funcs: dict[str, FuncInfo] = field(default_factory=dict)
    locals: list[LocalInfo] = field(default_factory=list)
    tokens: list[Token] = field(default_factory=list)


class ScriptParser:
    """Tolerant mirror of the Script 2.0 recursive-descent compiler."""

    def __init__(self, text: str) -> None:
        self.text = text
        lexer = Lexer(text)
        self.tokens = lexer.tokenize()
        self.diags: list[Diagnostic] = list(lexer.diags)
        self.i = 0
        self.result = ScriptAnalysis()
        self.result.tokens = self.tokens
        self.locals: list[LocalInfo] = []
        self.in_func = False
        self.cur_ret = "int"
        self.cur_func = ""
        self.depth = 0

    # -- token helpers ---------------------------------------------------
    @property
    def cur(self) -> Token:
        return self.tokens[self.i]

    def peek(self, offset: int = 1) -> Token:
        idx = min(self.i + offset, len(self.tokens) - 1)
        return self.tokens[idx]

    def advance(self) -> Token:
        tok = self.tokens[self.i]
        if self.i < len(self.tokens) - 1:
            self.i += 1
        return tok

    def at_op(self, text: str) -> bool:
        return self.cur.kind == "op" and self.cur.text == text

    def at_kw(self, text: str) -> bool:
        return self.cur.kind == "kw" and self.cur.text == text

    def fail(self, message: str, tok: Token | None = None) -> None:
        tok = tok or self.cur
        self.diags.append(Diagnostic(tok.line, tok.col, tok.end_line,
                                     max(tok.end_col, tok.col + 1),
                                     SEVERITY_ERROR, message, "syntax"))
        raise _ParseError(message)

    def expect_op(self, text: str, message: str) -> Token:
        if not self.at_op(text):
            self.fail(message)
        return self.advance()

    def expect_kw(self, text: str, message: str) -> Token:
        if not self.at_kw(text):
            self.fail(message)
        return self.advance()

    def sync(self) -> None:
        depth = 0
        while self.cur.kind != "eof":
            if self.cur.kind == "op":
                if self.cur.text == "{":
                    depth += 1
                elif self.cur.text == "}":
                    if depth == 0:
                        return
                    depth -= 1
                    if depth == 0:
                        return
                elif self.cur.text == ";" and depth == 0:
                    self.advance()
                    return
            elif self.cur.kind == "kw" and self.cur.text in (
                    "fn", "struct", "enum") and depth == 0:
                return
            self.advance()

    # -- program ---------------------------------------------------------
    def parse(self) -> ScriptAnalysis:
        while self.cur.kind != "eof":
            start = self.i
            try:
                if self.at_kw("enum"):
                    self.parse_enum()
                elif self.at_kw("struct"):
                    self.parse_struct()
                elif self.at_kw("fn"):
                    self.parse_fn()
                else:
                    self.parse_stmt()
            except _ParseError:
                if not self._at_boundary(start):
                    self.sync()
        self.result.diagnostics = self.diags
        return self.result

    def _at_boundary(self, start: int) -> bool:
        if self.i <= start:
            self.advance()
            return True
        prev = self.tokens[self.i - 1]
        return prev.kind == "op" and prev.text in (";", "{", "}")

    def _add_symbol(self, sym: Symbol) -> None:
        self.result.symbols.append(sym)

    def _add_ref(self, tok: Token) -> None:
        self.result.refs.append(
            (tok.text, tok.line, tok.col, tok.end_line, tok.end_col))

    def parse_enum(self) -> None:
        start = self.advance()
        if self.cur.kind != "ident":
            self.fail("expected enum name")
        name_tok = self.advance()
        if name_tok.text in self.result.enums or name_tok.text in self.result.structs:
            self.fail("duplicate type name", name_tok)
        info = EnumInfo(name_tok.text, start.line, start.col, name_tok.end_line,
                        name_tok.end_col)
        self.result.enums[name_tok.text] = info
        self.expect_op("{", "expected '{' after enum name")
        next_val = 0
        while self.cur.kind != "eof" and not self.at_op("}"):
            if self.cur.kind != "ident":
                self.fail("expected enum member name")
            member = self.advance()
            if member.text in info.members:
                self.fail("duplicate enum member name", member)
            if self.at_op("="):
                self.advance()
                neg = False
                if self.at_op("-"):
                    neg = True
                    self.advance()
                if self.cur.kind != "int":
                    self.fail("enum value must be an integer literal")
                next_val = -self.cur.num if neg else self.cur.num
                self.advance()
            info.members[member.text] = (next_val, member.line, member.col,
                                         member.end_line, member.end_col)
            self._add_symbol(Symbol("enum_member", member.text, member.line,
                                    member.col, member.end_line, member.end_col,
                                    f"{name_tok.text}.{member.text} = {next_val}",
                                    container=name_tok.text, value=next_val))
            if next_val != rb.INT64_MAX:
                next_val += 1
            if self.at_op(","):
                self.advance()
                if self.at_op("}"):
                    break
            elif not self.at_op("}"):
                self.fail("expected ',' or '}' in enum")
        self.expect_op("}", "expected '}' closing enum")
        if self.at_op(";"):
            self.advance()
        self._add_symbol(Symbol("enum", name_tok.text, name_tok.line,
                                name_tok.col, name_tok.end_line,
                                name_tok.end_col,
                                f"enum {name_tok.text} ({len(info.members)} members)"))

    def parse_struct(self) -> None:
        start = self.advance()
        if self.cur.kind != "ident":
            self.fail("expected struct name")
        name_tok = self.advance()
        if name_tok.text in self.result.structs or name_tok.text in self.result.enums:
            self.fail("duplicate type name", name_tok)
        info = StructInfo(name_tok.text, start.line, start.col,
                          name_tok.end_line, name_tok.end_col)
        self.result.structs[name_tok.text] = info
        self.expect_op("{", "expected '{' after struct name")
        while self.cur.kind != "eof" and not self.at_op("}"):
            if len(info.fields) >= 8:
                self.fail("struct exceeds 8 fields")
            if self.cur.kind != "ident":
                self.fail("expected struct field name")
            field_tok = self.advance()
            if field_tok.text in info.fields:
                self.fail("duplicate struct field name", field_tok)
            self.expect_op(":", "expected ':' after field name")
            ftype = self.parse_scalar_type()
            info.fields[field_tok.text] = (ftype, field_tok.line, field_tok.col,
                                           field_tok.end_line, field_tok.end_col)
            self._add_symbol(Symbol("struct_field", field_tok.text,
                                    field_tok.line, field_tok.col,
                                    field_tok.end_line, field_tok.end_col,
                                    f"{name_tok.text}.{field_tok.text}: {ftype}",
                                    type_name=ftype, container=name_tok.text))
            if self.at_op(";") or self.at_op(","):
                self.advance()
            elif not self.at_op("}"):
                self.fail("expected ';', ',' or '}' in struct")
        self.expect_op("}", "expected '}' closing struct")
        if not info.fields:
            self.fail("struct must declare at least one field")
        if self.at_op(";"):
            self.advance()
        self._add_symbol(Symbol("struct", name_tok.text, name_tok.line,
                                name_tok.col, name_tok.end_line,
                                name_tok.end_col,
                                f"struct {name_tok.text} ({len(info.fields)} fields)"))

    def parse_scalar_type(self) -> str:
        if self.cur.kind == "kw" and self.cur.text in TYPE_KEYWORDS:
            kind = self.cur.text
            self.advance()
            return kind
        self.fail("expected scalar type (int, bool, fixed)")
        return "int"

    def parse_fn(self) -> None:
        if self.in_func:
            self.fail("nested function declarations are not supported")
        self.advance()
        if self.cur.kind != "ident":
            self.fail("expected function name")
        name_tok = self.advance()
        if name_tok.text in self.result.funcs or name_tok.text in HOST_BY_NAME:
            self.fail("duplicate function name", name_tok)
        info = FuncInfo(name_tok.text, name_tok.line, name_tok.col,
                        name_tok.end_line, name_tok.end_col)
        self.result.funcs[name_tok.text] = info
        saved_locals = list(self.locals)
        self.locals = []
        self.in_func = True
        self.cur_func = name_tok.text
        self.expect_op("(", "expected '(' after function name")
        if not self.at_op(")"):
            while True:
                if len(info.params) >= 8:
                    self.fail("function exceeds 8 parameters")
                if self.cur.kind != "ident":
                    self.fail("expected parameter name")
                param_tok = self.advance()
                self.expect_op(":", "expected ':' after parameter name")
                ptype = self.parse_scalar_type()
                info.params.append((param_tok.text, ptype, param_tok.line,
                                    param_tok.col, param_tok.end_line,
                                    param_tok.end_col))
                self.locals.append(LocalInfo(
                    param_tok.text, ptype, "", "", param_tok.line,
                    param_tok.col, param_tok.end_line, param_tok.end_col,
                    name_tok.text, True))
                self.result.locals.append(self.locals[-1])
                self._add_symbol(Symbol("param", param_tok.text, param_tok.line,
                                        param_tok.col, param_tok.end_line,
                                        param_tok.end_col,
                                        f"{param_tok.text}: {ptype}",
                                        type_name=ptype,
                                        container=name_tok.text))
                if not self.at_op(","):
                    break
                self.advance()
        self.expect_op(")", "expected ')' after parameter list")
        self.expect_op("->", "expected '->' and return type")
        info.ret = self.parse_scalar_type()
        self.cur_ret = info.ret
        self.parse_block()
        self.in_func = False
        self.cur_func = ""
        self.locals = saved_locals
        signature = ", ".join(f"{n}: {t}" for n, t, *_ in info.params)
        self._add_symbol(Symbol("fn", name_tok.text, name_tok.line,
                                name_tok.col, name_tok.end_line,
                                name_tok.end_col,
                                f"fn {name_tok.text}({signature}) -> {info.ret}",
                                type_name=info.ret))

    def parse_block(self) -> None:
        if self.depth >= 64:
            self.fail("block nesting exceeds limit")
        self.expect_op("{", "expected '{'")
        self.depth += 1
        while self.cur.kind != "eof" and not self.at_op("}"):
            start = self.i
            try:
                self.parse_stmt()
            except _ParseError:
                if not self._at_boundary(start):
                    self.sync()
                if self.at_op("}"):
                    break
        self.depth -= 1
        self.expect_op("}", "expected '}'")

    def find_local(self, name: str) -> LocalInfo | None:
        for local in reversed(self.locals):
            if local.name == name:
                return local
        return None

    def parse_stmt(self) -> None:
        if self.at_kw("let"):
            self.parse_let()
            return
        if self.at_kw("if"):
            self.parse_if()
            return
        if self.at_kw("while"):
            self.parse_while()
            return
        if self.at_kw("return"):
            self.advance()
            vtype = self.parse_expr()
            self.expect_op(";", "expected ';' after return")
            if vtype is None:
                return
            if vtype[0] not in TYPE_KEYWORDS:
                self.fail("return requires scalar value")
            if self.in_func and vtype[0] != self.cur_ret:
                self.fail("return value type does not match function signature")
            return
        if self.at_kw("yield"):
            self.advance()
            if self.at_op(";"):
                self.advance()
                return
            vtype = self.parse_expr()
            self.expect_op(";", "expected ';' after yield")
            if vtype is not None and vtype[0] not in TYPE_KEYWORDS:
                self.fail("yield requires scalar value")
            return
        if self.at_kw("wait_frames"):
            self.advance()
            self.expect_op("(", "expected '(' after wait_frames")
            vtype = self.parse_expr()
            self.expect_op(")", "expected ')' after wait_frames argument")
            self.expect_op(";", "expected ';' after wait_frames")
            if vtype is not None and vtype[0] != "int":
                self.fail("wait_frames requires int argument")
            return
        if self.at_kw("wait_seconds"):
            self.advance()
            self.expect_op("(", "expected '(' after wait_seconds")
            vtype = self.parse_expr()
            self.expect_op(")", "expected ')' after wait_seconds argument")
            self.expect_op(";", "expected ';' after wait_seconds")
            if vtype is not None and vtype[0] not in ("int", "fixed"):
                self.fail("wait_seconds requires int or fixed argument")
            return
        if self.at_kw("await_event"):
            self.parse_await()
            self.expect_op(";", "expected ';' after await_event")
            return
        if self.cur.kind == "ident":
            self.parse_ident_stmt()
            return
        self.fail("expected statement")

    def parse_if(self) -> None:
        self.advance()
        self.expect_op("(", "expected '(' after if")
        ctype = self.parse_expr()
        self.expect_op(")", "expected ')' after if condition")
        if ctype is not None and ctype[0] != "bool":
            self.fail("if condition must be bool")
        self.parse_block()
        if self.at_kw("else"):
            self.advance()
            self.parse_block()

    def parse_while(self) -> None:
        self.advance()
        self.expect_op("(", "expected '(' after while")
        ctype = self.parse_expr()
        self.expect_op(")", "expected ')' after while condition")
        if ctype is not None and ctype[0] != "bool":
            self.fail("while condition must be bool")
        self.parse_block()

    def parse_let(self) -> None:
        self.advance()
        if self.cur.kind != "ident":
            self.fail("expected variable name after let")
        name_tok = self.advance()
        if self.find_local(name_tok.text) is not None:
            self.fail("duplicate variable declaration", name_tok)
        ann: str | None = None
        ann_struct = ""
        if self.at_op(":"):
            self.advance()
            if self.cur.kind == "ident":
                if self.cur.text not in self.result.structs:
                    self.fail("unknown type annotation")
                ann = "struct"
                ann_struct = self.cur.text
                self.advance()
            else:
                ann = self.parse_scalar_type()
        self.expect_op("=", "expected '=' in let statement")
        if self.at_kw("array"):
            if ann is not None:
                self.fail("type annotation not allowed on array<T, N> initializer")
            self.advance()
            elem = self.parse_array_init()
            self.expect_op(";", "expected ';' after let array statement")
            self.declare(name_tok, "array", "", elem or "int")
            return
        if self.cur.kind == "ident" and self.cur.text in self.result.structs:
            struct_name = self.cur.text
            self.advance()
            if not self.at_op("{"):
                self.fail("expected '{' after struct type name")
            if ann is not None and (ann != "struct" or ann_struct != struct_name):
                self.fail("struct literal type does not match annotation")
            self.parse_struct_literal(struct_name)
            self.expect_op(";", "expected ';' after struct declaration")
            self.declare(name_tok, "struct", struct_name, "")
            return
        vtype = self.parse_expr()
        self.expect_op(";", "expected ';' after let statement")
        if vtype is None:
            self.declare(name_tok, "int", "", "")
            return
        if vtype[0] == "array":
            self.fail("cannot alias array variable")
        if vtype[0] == "struct":
            if ann is not None and (ann != "struct" or ann_struct != vtype[1]):
                self.fail("struct type mismatch in let")
            self.declare(name_tok, "struct", vtype[1], "")
            return
        if ann is not None and vtype[0] != ann:
            self.fail("let initializer type does not match annotation")
        self.declare(name_tok, vtype[0], "", "")

    def declare(self, name_tok: Token, type_name: str, struct_name: str,
                elem: str) -> None:
        self.locals.append(LocalInfo(name_tok.text, type_name, struct_name, elem,
                                     name_tok.line, name_tok.col,
                                     name_tok.end_line, name_tok.end_col,
                                     self.cur_func))
        self.result.locals.append(self.locals[-1])
        detail = type_name
        if type_name == "struct":
            detail = struct_name
        elif type_name == "array":
            detail = f"array<{elem}>"
        self._add_symbol(Symbol("var", name_tok.text, name_tok.line,
                                name_tok.col, name_tok.end_line,
                                name_tok.end_col, f"{name_tok.text}: {detail}",
                                type_name=type_name, struct_name=struct_name,
                                elem=elem, container=self.cur_func))

    def parse_ident_stmt(self) -> None:
        name_tok = self.cur
        saved = self.i
        self.advance()
        if self.at_op("="):
            local = self.find_local(name_tok.text)
            if local is None:
                self.fail("assignment to undefined variable", name_tok)
            self.advance()
            vtype = self.parse_expr()
            self.expect_op(";", "expected ';' after assignment")
            if vtype is None:
                return
            if local.type_name == "array":
                self.fail("cannot reassign array handle")
            if local.type_name == "struct":
                if vtype[0] != "struct" or vtype[1] != local.struct_name:
                    self.fail("struct assignment type mismatch")
                return
            if vtype[0] != local.type_name:
                self.fail("assignment type mismatch")
            return
        if self.at_op("."):
            local = self.find_local(name_tok.text)
            if local is None or local.type_name != "struct":
                self.fail("field assignment requires struct variable", name_tok)
            self.advance()
            if self.cur.kind != "ident":
                self.fail("expected struct field name")
            field_tok = self.advance()
            self._add_ref(field_tok)
            info = self.result.structs.get(local.struct_name)
            if info is None or field_tok.text not in info.fields:
                self.fail("unknown struct field", field_tok)
            self.expect_op("=", "expected '=' in field assignment")
            vtype = self.parse_expr()
            self.expect_op(";", "expected ';' after field assignment")
            if vtype is None:
                return
            if vtype[0] != info.fields[field_tok.text][0]:
                self.fail("struct field assignment type mismatch")
            return
        if self.at_op("["):
            local = self.find_local(name_tok.text)
            if local is None or local.type_name != "array":
                self.fail("indexed assignment requires array variable", name_tok)
            self.advance()
            itype = self.parse_expr()
            self.expect_op("]", "expected ']' closing index")
            if itype is not None and itype[0] != "int":
                self.fail("array index must be int")
            self.expect_op("=", "expected '=' after array index")
            vtype = self.parse_expr()
            self.expect_op(";", "expected ';' after array assignment")
            if vtype is not None and vtype[0] != local.elem:
                self.fail("array element assignment type mismatch")
            return
        self.i = saved
        self.parse_expr()
        self.expect_op(";", "expected ';' after expression statement")

    def parse_await(self) -> tuple[str, str, str]:
        self.advance()
        self.expect_op("(", "expected '(' after await_event")
        if self.cur.kind != "string":
            self.fail("await_event expects a string literal")
        tok = self.advance()
        self.result.events.append((tok.text, tok.line, tok.col, tok.end_line,
                                   tok.end_col))
        self._add_symbol(Symbol("event", tok.text, tok.line, tok.col,
                                tok.end_line, tok.end_col,
                                f'await_event("{tok.text}")'))
        self.expect_op(")", "expected ')' after await_event string")
        return ("int", "", "")

    def parse_struct_literal(self, struct_name: str) -> tuple[str, str, str]:
        info = self.result.structs[struct_name]
        self.expect_op("{", "expected '{' for struct literal")
        seen: set[str] = set()
        while self.cur.kind != "eof" and not self.at_op("}"):
            if self.cur.kind != "ident":
                self.fail("expected struct field name")
            field_tok = self.advance()
            self._add_ref(field_tok)
            if field_tok.text not in info.fields:
                self.fail("unknown struct field", field_tok)
            if field_tok.text in seen:
                self.fail("duplicate struct field initializer", field_tok)
            self.expect_op(":", "expected ':' after struct field")
            vtype = self.parse_expr()
            if vtype is not None and vtype[0] != info.fields[field_tok.text][0]:
                self.fail("struct field initializer type mismatch")
            seen.add(field_tok.text)
            if self.at_op(","):
                self.advance()
                if self.at_op("}"):
                    break
            elif not self.at_op("}"):
                self.fail("expected ',' or '}' in struct literal")
        self.expect_op("}", "expected '}' closing struct literal")
        for name in info.fields:
            if name not in seen:
                self.fail("missing struct field initializer")
        return ("struct", struct_name, "")

    def parse_array_init(self) -> str:
        self.expect_op("<", "expected '<' after array")
        elem = self.parse_scalar_type()
        self.expect_op(",", "expected ',' in array<T, N>")
        if self.cur.kind != "int" or self.cur.num <= 0 or self.cur.num > 64:
            self.fail("array length must be 1..64")
        self.advance()
        self.expect_op(">", "expected '>' closing array type")
        self.expect_op("(", "expected '(' for array initializer")
        itype = self.parse_expr()
        if itype is not None and itype[0] != elem:
            self.fail("array initializer type mismatch")
        self.expect_op(")", "expected ')' after array initializer")
        return elem

    # -- expressions -----------------------------------------------------
    def parse_expr(self):
        lhs = self.parse_and()
        while self.at_op("||"):
            if lhs is not None and lhs[0] != "bool":
                self.fail("'||' requires bool operands")
            self.advance()
            rhs = self.parse_and()
            if rhs is not None and rhs[0] != "bool":
                self.fail("'||' requires bool operands")
            lhs = ("bool", "", "")
        return lhs

    def parse_and(self):
        lhs = self.parse_eq()
        while self.at_op("&&"):
            if lhs is not None and lhs[0] != "bool":
                self.fail("'&&' requires bool operands")
            self.advance()
            rhs = self.parse_eq()
            if rhs is not None and rhs[0] != "bool":
                self.fail("'&&' requires bool operands")
            lhs = ("bool", "", "")
        return lhs

    def parse_eq(self):
        lhs = self.parse_rel()
        while self.at_op("==") or self.at_op("!="):
            self.advance()
            rhs = self.parse_rel()
            if lhs is not None and rhs is not None:
                if lhs[0] != rhs[0] or lhs[0] not in TYPE_KEYWORDS:
                    self.fail("equality requires matching scalar operands")
            lhs = ("bool", "", "")
        return lhs

    def parse_rel(self):
        lhs = self.parse_add()
        while self.at_op("<") or self.at_op("<=") or self.at_op(">") or self.at_op(">="):
            self.advance()
            rhs = self.parse_add()
            if lhs is not None and rhs is not None:
                if lhs[0] != rhs[0] or lhs[0] not in ("int", "fixed"):
                    self.fail("comparison requires matching int or fixed operands")
            lhs = ("bool", "", "")
        return lhs

    def parse_add(self):
        lhs = self.parse_mul()
        while self.at_op("+") or self.at_op("-"):
            self.advance()
            rhs = self.parse_mul()
            if lhs is not None and rhs is not None:
                if lhs[0] != rhs[0] or lhs[0] not in ("int", "fixed"):
                    self.fail("'+'/'-' require matching int or fixed operands")
            lhs = lhs
        return lhs

    def parse_mul(self):
        lhs = self.parse_unary()
        while self.at_op("*") or self.at_op("/") or self.at_op("%"):
            op = self.cur.text
            self.advance()
            rhs = self.parse_unary()
            if lhs is not None and rhs is not None:
                if lhs[0] != rhs[0]:
                    self.fail("binary arithmetic operands must have identical type")
                if op == "%":
                    if lhs[0] != "int":
                        self.fail("'%' requires int operands")
                elif lhs[0] not in ("int", "fixed"):
                    self.fail("operator requires int or fixed")
            lhs = lhs
        return lhs

    def parse_unary(self):
        if self.at_op("-"):
            self.advance()
            vtype = self.parse_unary()
            if vtype is not None and vtype[0] not in ("int", "fixed"):
                self.fail("unary '-' requires int or fixed")
            return vtype
        if self.at_op("!"):
            self.advance()
            vtype = self.parse_unary()
            if vtype is not None and vtype[0] != "bool":
                self.fail("unary '!' requires bool")
            return ("bool", "", "")
        return self.parse_primary()

    def parse_primary(self):
        tok = self.cur
        if tok.kind == "int":
            self.advance()
            return ("int", "", "")
        if tok.kind == "fixed":
            self.advance()
            return ("fixed", "", "")
        if tok.kind == "kw" and tok.text in ("true", "false"):
            self.advance()
            return ("bool", "", "")
        if self.at_op("("):
            self.advance()
            inner = self.parse_expr()
            self.expect_op(")", "expected ')'")
            return inner
        if self.at_kw("await_event"):
            return self.parse_await()
        if tok.kind == "kw" and tok.text in ("int", "fixed"):
            target = tok.text
            self.advance()
            self.expect_op("(", "expected '(' for type cast")
            inner = self.parse_expr()
            self.expect_op(")", "expected ')' closing type cast")
            if inner is not None and inner[0] not in ("int", "fixed"):
                self.fail("cast only supports int and fixed")
            return (target, "", "")
        if self.at_kw("len"):
            self.advance()
            self.expect_op("(", "expected '(' after len")
            arr = self.parse_expr()
            self.expect_op(")", "expected ')' after len argument")
            if arr is not None and arr[0] != "array":
                self.fail("len() requires an array")
            return ("int", "", "")
        if tok.kind == "ident":
            self.advance()
            self._add_ref(tok)
            if self.at_op("("):
                return self.parse_call(tok.text)
            if self.at_op("{"):
                if tok.text not in self.result.structs:
                    self.fail("unknown struct type", tok)
                return self.parse_struct_literal(tok.text)
            if self.at_op("."):
                if tok.text in self.result.enums:
                    self.advance()
                    if self.cur.kind != "ident":
                        self.fail("expected enum member identifier")
                    member = self.advance()
                    self._add_ref(member)
                    info = self.result.enums[tok.text]
                    if member.text not in info.members:
                        self.fail("unknown enum member", member)
                    return ("int", "", "")
                local = self.find_local(tok.text)
                if local is None or local.type_name != "struct":
                    self.fail("dot access requires enum or struct variable", tok)
                self.advance()
                if self.cur.kind != "ident":
                    self.fail("expected struct field name")
                field_tok = self.advance()
                self._add_ref(field_tok)
                info = self.result.structs.get(local.struct_name)
                if info is None or field_tok.text not in info.fields:
                    self.fail("unknown struct field", field_tok)
                return (info.fields[field_tok.text][0], "", "")
            local = self.find_local(tok.text)
            if local is None:
                self.fail("undefined variable", tok)
            if self.at_op("["):
                if local.type_name != "array":
                    self.fail("indexing requires an array variable")
                self.advance()
                itype = self.parse_expr()
                self.expect_op("]", "expected ']' closing index")
                if itype is not None and itype[0] != "int":
                    self.fail("array index must be int")
                return (local.elem or "int", "", "")
            return (local.type_name, local.struct_name, local.elem)
        self.fail("expected expression")
        return None

    def parse_call(self, name: str):
        if name in self.result.funcs:
            info = self.result.funcs[name]
            expected = len(info.params)
            ptypes = [p[1] for p in info.params]
            ret = info.ret
        elif name in HOST_BY_NAME:
            spec = HOST_BY_NAME[name]
            expected = len(spec[1])
            ptypes = list(spec[1])
            ret = spec[2]
        else:
            self.fail("unknown function or host binding")
            return None
        self.expect_op("(", "expected '(' for call")
        argc = 0
        if not self.at_op(")"):
            while True:
                if argc >= expected:
                    self.fail("too many arguments in call")
                atype = self.parse_expr()
                if atype is not None:
                    if atype[0] != ptypes[argc]:
                        self.fail("call argument type mismatch")
                    if atype[0] not in TYPE_KEYWORDS:
                        self.fail("only scalar arguments supported in calls")
                argc += 1
                if not self.at_op(","):
                    break
                self.advance()
        self.expect_op(")", "expected ')' closing call")
        if argc != expected:
            self.fail("wrong argument count in call")
        return (ret, "", "")


def analyze_script(text: str) -> ScriptAnalysis:
    return ScriptParser(text).parse()


@dataclass
class SceneNode:
    node_id: int
    parent_id: int
    x: float
    y: float
    rad: float
    sx: float
    sy: float
    visible: bool
    name: str
    asset: str
    line: int
    name_col: int
    name_end_col: int
    parent_col: int
    parent_end_col: int
    asset_col: int
    asset_end_col: int
    id_col: int
    id_end_col: int


@dataclass
class SceneAnalysis:
    diagnostics: list[Diagnostic] = field(default_factory=list)
    nodes: list[SceneNode] = field(default_factory=list)
    symbols: list[Symbol] = field(default_factory=list)


@dataclass
class InputAction:
    name: str
    key_primary: int
    key_secondary: int
    gamepad_button: int
    gamepad_axis: int
    deadzone: float
    line: int
    col: int
    end_col: int


@dataclass
class InputAnalysis:
    diagnostics: list[Diagnostic] = field(default_factory=list)
    actions: list[InputAction] = field(default_factory=list)
    symbols: list[Symbol] = field(default_factory=list)


@dataclass
class RulesAnalysis:
    diagnostics: list[Diagnostic] = field(default_factory=list)
    symbols: list[Symbol] = field(default_factory=list)
    version: int = 0


def _field_spans(line: str, sep: str = "|") -> list[tuple[int, int]]:
    spans: list[tuple[int, int]] = []
    start = 0
    for i, ch in enumerate(line):
        if ch == sep:
            spans.append((start, i))
            start = i + 1
    spans.append((start, len(line)))
    return spans


def _decode_hex_float(text: str) -> float | None:
    if len(text) != 8:
        return None
    try:
        raw = bytes.fromhex(text)
    except ValueError:
        return None
    value = struct.unpack(">f", raw)[0]
    if value != value or value in (float("inf"), float("-inf")):
        return None
    return value


def _safe_rel_path(rel: str) -> bool:
    if not rel or rel.startswith(("/", "\\")) or "\\" in rel or ":" in rel:
        return False
    if any(ord(c) < 32 or ord(c) == 127 for c in rel):
        return False
    return all(part not in ("", ".", "..") for part in rel.split("/"))


def analyze_scene(text: str, path: Path, root: Path | None) -> SceneAnalysis:
    result = SceneAnalysis()
    lines = text.split("\n")
    raw = text.encode("utf-8")
    header = b"mathot-scene-v1\nchecksum="
    if b"\x00" in raw:
        result.diagnostics.append(Diagnostic(0, 0, 0, 1, SEVERITY_ERROR,
                                             "scene document contains a NUL byte",
                                             "scene"))
        return result
    if not raw.startswith(header):
        result.diagnostics.append(Diagnostic(0, 0, 0, 1, SEVERITY_ERROR,
                                             "invalid scene header (mathot-scene-v1)",
                                             "scene"))
        return result
    if len(raw) < len(header) + 17:
        result.diagnostics.append(Diagnostic(1, 0, 1, 1, SEVERITY_ERROR,
                                             "truncated scene checksum line",
                                             "scene"))
        return result
    hex_bytes = raw[len(header):len(header) + 16]
    try:
        expected = int(hex_bytes.decode("ascii"), 16)
    except (UnicodeDecodeError, ValueError):
        result.diagnostics.append(Diagnostic(1, 0, 1, 1, SEVERITY_ERROR,
                                             "invalid scene checksum format",
                                             "scene"))
        return result
    body = raw[len(header) + 17:]
    if rb.fnv1a_64(body) != f"{expected:016x}":
        result.diagnostics.append(Diagnostic(1, 0, 1, 1, SEVERITY_ERROR,
                                             "scene checksum mismatch", "scene"))
        return result
    if body and not body.endswith(b"\n"):
        result.diagnostics.append(Diagnostic(len(lines) - 1, 0,
                                             len(lines) - 1, 1, SEVERITY_ERROR,
                                             "scene body is missing a trailing newline",
                                             "scene"))
        return result

    seen: dict[int, SceneNode] = {}
    for index in range(2, len(lines)):
        line = lines[index]
        if not line:
            continue
        spans = _field_spans(line)
        if len(spans) != 10:
            result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                 SEVERITY_ERROR,
                                                 "scene node line requires 10 pipe fields",
                                                 "scene"))
            continue
        fields = [line[a:b] for a, b in spans]
        try:
            node_id = rb._parse_u64(fields[0])
            parent_id = rb._parse_u64(fields[1])
        except ValueError:
            result.diagnostics.append(Diagnostic(index, spans[0][0], index,
                                                 spans[1][1], SEVERITY_ERROR,
                                                 "invalid scene node identifier",
                                                 "scene"))
            continue
        floats = []
        bad_float = False
        for k in range(2, 7):
            value = _decode_hex_float(fields[k])
            if value is None:
                bad_float = True
                break
            floats.append(value)
        if bad_float:
            result.diagnostics.append(Diagnostic(index, spans[2][0], index,
                                                 spans[6][1], SEVERITY_ERROR,
                                                 "invalid IEEE-754 float32 hex field",
                                                 "scene"))
            continue
        if fields[7] not in ("0", "1"):
            result.diagnostics.append(Diagnostic(index, spans[7][0], index,
                                                 spans[7][1], SEVERITY_ERROR,
                                                 "visible field must be 0 or 1",
                                                 "scene"))
            continue
        if not fields[8]:
            result.diagnostics.append(Diagnostic(index, spans[8][0], index,
                                                 spans[8][1], SEVERITY_ERROR,
                                                 "scene node name must not be empty",
                                                 "scene"))
            continue
        if node_id == 0:
            result.diagnostics.append(Diagnostic(index, spans[0][0], index,
                                                 spans[0][1], SEVERITY_ERROR,
                                                 "scene node id must be positive",
                                                 "scene"))
            continue
        if node_id in seen:
            result.diagnostics.append(Diagnostic(index, spans[0][0], index,
                                                 spans[0][1], SEVERITY_ERROR,
                                                 f"duplicate scene node id {node_id}",
                                                 "scene"))
            continue
        node = SceneNode(
            node_id, parent_id, floats[0], floats[1], floats[2], floats[3],
            floats[4], fields[7] == "1", fields[8], fields[9], index,
            spans[8][0], spans[8][1], spans[1][0], spans[1][1],
            spans[9][0], spans[9][1], spans[0][0], spans[0][1])
        seen[node_id] = node
        result.nodes.append(node)
        result.symbols.append(Symbol(
            "node", node.name, index, spans[8][0], index, spans[8][1],
            f"node {node.node_id} ({node.x:g}, {node.y:g})"))

    for node in result.nodes:
        if node.parent_id and node.parent_id not in seen:
            result.diagnostics.append(Diagnostic(
                node.line, node.parent_col, node.line, node.parent_end_col,
                SEVERITY_ERROR,
                f"parent node {node.parent_id} does not exist", "scene"))
    for node in result.nodes:
        chain: set[int] = set()
        current = node
        while current.parent_id:
            if current.node_id in chain:
                result.diagnostics.append(Diagnostic(
                    node.line, node.parent_col, node.line,
                    node.parent_end_col, SEVERITY_ERROR,
                    "scene parent chain contains a cycle", "scene"))
                break
            chain.add(current.node_id)
            parent = seen.get(current.parent_id)
            if parent is None:
                break
            current = parent

    for node in result.nodes:
        asset = node.asset
        if not asset:
            continue
        if not _safe_rel_path(asset):
            result.diagnostics.append(Diagnostic(
                node.line, node.asset_col, node.line, node.asset_end_col,
                SEVERITY_ERROR, f"unsafe scene asset path: {asset}", "scene"))
            continue
        if asset.startswith("assets/") and root is not None:
            if not (root / asset).is_file():
                result.diagnostics.append(Diagnostic(
                    node.line, node.asset_col, node.line, node.asset_end_col,
                    SEVERITY_WARNING,
                    f"asset file not found in workspace: {asset}", "scene"))
    return result


def _parse_float_field(text: str) -> float | None:
    try:
        value = float(text)
    except ValueError:
        return None
    if value != value or value in (float("inf"), float("-inf")):
        return None
    return value


def analyze_input(text: str) -> InputAnalysis:
    result = InputAnalysis()
    lines = text.split("\n")
    if not lines or lines[0].strip() != "mathot-input-v1":
        result.diagnostics.append(Diagnostic(0, 0, 0, max(1, len(lines[0]) if lines else 1),
                                             SEVERITY_ERROR,
                                             "invalid input header (mathot-input-v1)",
                                             "input"))
        return result
    declared: int | None = None
    names: set[str] = set()
    for index in range(1, len(lines)):
        line = lines[index]
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if stripped.startswith("count="):
            if declared is not None:
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     "duplicate count= line", "input"))
                continue
            try:
                declared = int(stripped[6:], 10)
            except ValueError:
                declared = -1
            if declared < 0 or declared > 64:
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     "count must be 0..64", "input"))
                declared = -1
            continue
        if stripped.startswith("action="):
            parts = stripped[7:].split()
            if len(parts) != 6:
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     "action line requires 6 fields",
                                                     "input"))
                continue
            name = parts[0]
            try:
                k1 = int(parts[1], 10)
                k2 = int(parts[2], 10)
                gb = int(parts[3], 10)
                ga = int(parts[4], 10)
            except ValueError:
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     "action line requires integer fields",
                                                     "input"))
                continue
            dz = _parse_float_field(parts[5])
            ok = True
            if name in names:
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     f"duplicate action name: {name}",
                                                     "input"))
                ok = False
            if not (0 <= k1 <= 511) or not (0 <= k2 <= 511):
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     "scancode must be 0..511", "input"))
                ok = False
            if gb != -1 and not (1 <= gb <= 12):
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     "gamepad button must be -1 or 1..12",
                                                     "input"))
                ok = False
            if not (-1 <= ga <= 5):
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     "gamepad axis must be -1..5", "input"))
                ok = False
            if dz is None or dz < 0.0 or dz > 0.95:
                result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                                     SEVERITY_ERROR,
                                                     "deadzone must be within 0.0..0.95",
                                                     "input"))
                ok = False
            if not ok:
                continue
            names.add(name)
            action = InputAction(name, k1, k2, gb, ga, dz, index, 0, len(line))
            result.actions.append(action)
            result.symbols.append(Symbol(
                "action", name, index, 0, index, len(line),
                f"action {name} = {scancode_name(k1)} / {scancode_name(k2)}"))
            continue
        result.diagnostics.append(Diagnostic(index, 0, index, len(line),
                                             SEVERITY_ERROR,
                                             "unexpected input line", "input"))
    if declared is not None and declared >= 0 and declared != len(result.actions):
        result.diagnostics.append(Diagnostic(
            1, 0, 1, max(1, len(lines[1]) if len(lines) > 1 else 1),
            SEVERITY_ERROR,
            f"count={declared} does not match {len(result.actions)} action lines",
            "input"))
    return result


def scancode_name(code: int) -> str:
    return SCANCODE_NAMES.get(code, f"Scancode{code}")


def gamepad_button_name(code: int) -> str:
    if code == -1:
        return "none"
    return GAMEPAD_BUTTON_NAMES.get(code, f"Button{code}")


def gamepad_axis_name(code: int) -> str:
    if code == -1:
        return "none"
    return GAMEPAD_AXIS_NAMES.get(code, f"Axis{code}")


@dataclass
class UiAnalysis:
    version: int = 0
    widget_count: int = 0
    binding_count: int = 0
    diagnostics: list[Diagnostic] = field(default_factory=list)


def analyze_ui(text: str, path: Path, index: "WorkspaceIndex") -> UiAnalysis:
    result = UiAnalysis()
    try:
        version, widgets, bindings = rb.parse_ui_bytes(text.encode("utf-8"))
    except ValueError as exc:
        result.diagnostics.append(Diagnostic(0, 0, 0, 1, SEVERITY_ERROR,
                                             f"invalid UI document: {exc}",
                                             "ui"))
        return result
    result.version = version
    result.widget_count = len(widgets)
    result.binding_count = len(bindings)
    project_root = index.project_root_for(path)
    lines = text.split("\n")
    for w in widgets:
        if w.kind != rb.UI_KIND_IMAGE or not w.text.startswith("assets/"):
            continue
        line_idx = 0
        prefix = f"widget={w.widget_id}|"
        for idx, line in enumerate(lines):
            if line.startswith(prefix):
                line_idx = idx
                break
        if not _safe_rel_path(w.text):
            result.diagnostics.append(Diagnostic(
                line_idx, 0, line_idx, max(1, len(lines[line_idx])),
                SEVERITY_ERROR, f"unsafe UI image asset path: {w.text}", "ui"))
        elif project_root is not None and not (project_root / w.text).is_file():
            result.diagnostics.append(Diagnostic(
                line_idx, 0, line_idx, max(1, len(lines[line_idx])),
                SEVERITY_WARNING,
                f"asset file not found in workspace: {w.text}", "ui"))
    return result


def analyze_rules(text: str, path: Path, index: "WorkspaceIndex") -> RulesAnalysis:
    result = RulesAnalysis()
    raw = text.encode("utf-8")
    try:
        version, rules = rb.parse_rules_bytes(raw)
        if version < 3:
            rb.upgrade_rules_v3(rules)
    except ValueError as exc:
        result.diagnostics.append(Diagnostic(0, 0, 0, 1, SEVERITY_ERROR,
                                             f"invalid rules document: {exc}",
                                             "rules"))
        return result
    result.version = version
    lines = text.split("\n")
    scene_path = Path(str(path)[:-len(RULES_SUFFIX)]) if str(path).endswith(RULES_SUFFIX) else None
    scene = index.scene(scene_path) if scene_path is not None else None
    node_ids = {n.node_id for n in scene.nodes} if scene is not None else None
    project_root = index.project_root_for(path)
    for i, rule in enumerate(rules):
        line_index = 2 + i
        line = lines[line_index] if line_index < len(lines) else ""
        spans = _field_spans(line)
        payload_span = (
            spans[8] if version >= 3 and len(spans) == 9
            else (spans[7] if len(spans) == 8 else (len(line), len(line)))
        )
        if version == 1 and rule.effect == rb.ACT_CALL_SCRIPT:
            result.diagnostics.append(Diagnostic(
                line_index, 0, line_index, max(1, len(line)), SEVERITY_ERROR,
                "mathot-rules-v1 forbids effect 8 (SR_ACT_CALL_SCRIPT)", "rules"))
        if rule.trigger == rb.TRIG_TIMER and rule.interval_ms == 0:
            result.diagnostics.append(Diagnostic(
                line_index, 0, line_index, max(1, len(line)), SEVERITY_ERROR,
                "TIMER trigger requires interval_ms > 0", "rules"))
        if node_ids is not None:
            if rule.source_id and rule.source_id not in node_ids:
                result.diagnostics.append(Diagnostic(
                    line_index, spans[3][0], line_index, spans[3][1],
                    SEVERITY_ERROR,
                    f"source_id {rule.source_id} is not a node in the sibling scene",
                    "rules"))
            if rule.target_id and rule.target_id not in node_ids:
                result.diagnostics.append(Diagnostic(
                    line_index, spans[4][0], line_index, spans[4][1],
                    SEVERITY_ERROR,
                    f"target_id {rule.target_id} is not a node in the sibling scene",
                    "rules"))
        payload = rule.payload
        if payload.startswith("assets/"):
            if not _safe_rel_path(payload):
                result.diagnostics.append(Diagnostic(
                    line_index, payload_span[0], line_index, payload_span[1],
                    SEVERITY_ERROR, f"unsafe rule asset path: {payload}", "rules"))
            elif project_root is not None and not (project_root / payload).is_file():
                result.diagnostics.append(Diagnostic(
                    line_index, payload_span[0], line_index, payload_span[1],
                    SEVERITY_WARNING,
                    f"asset file not found in workspace: {payload}", "rules"))
        if rule.effect != rb.ACT_CALL_SCRIPT:
            continue
        try:
            call = rb.parse_script_call(payload)
        except ValueError as exc:
            result.diagnostics.append(Diagnostic(
                line_index, payload_span[0], line_index, payload_span[1],
                SEVERITY_ERROR, f"invalid script call: {exc}", "rules"))
            continue
        target = index.resolve_script(project_root, call.script_path)
        if target is None:
            result.diagnostics.append(Diagnostic(
                line_index, payload_span[0], line_index, payload_span[1],
                SEVERITY_ERROR,
                f"script file not found in workspace: {call.script_path}", "rules"))
            continue
        analysis = index.script(target)
        if analysis is None:
            continue
        info = analysis.funcs.get(call.func_name)
        if info is None:
            result.diagnostics.append(Diagnostic(
                line_index, payload_span[0], line_index, payload_span[1],
                SEVERITY_ERROR,
                f"function '{call.func_name}' is not declared in {call.script_path}",
                "rules"))
            continue
        if len(call.args) != len(info.params):
            result.diagnostics.append(Diagnostic(
                line_index, payload_span[0], line_index, payload_span[1],
                SEVERITY_ERROR,
                f"'{call.func_name}' expects {len(info.params)} argument(s) "
                f"but the rule passes {len(call.args)}", "rules"))
            continue
        for k, arg in enumerate(call.args):
            want = info.params[k][1]
            have = "bool" if arg.kind == rb.ARG_BOOL else (
                "fixed" if arg.kind == rb.ARG_FIXED else "int")
            if want != have:
                result.diagnostics.append(Diagnostic(
                    line_index, payload_span[0], line_index, payload_span[1],
                    SEVERITY_ERROR,
                    f"argument {k + 1} of '{call.func_name}' expects {want} "
                    f"but the rule passes {have}", "rules"))
    return result


class Document:
    def __init__(self, path: Path, uri: str, text: str,
                 version: int | None = None) -> None:
        self.path = path
        self.uri = uri
        self.text = text
        self.version = version
        self._cache: object | None = None
        self._cache_key: tuple | None = None

    @property
    def lines(self) -> list[str]:
        return self.text.split("\n")

    def analysis(self, index: "WorkspaceIndex"):
        key = (id(self.text), index.generation)
        if self._cache is not None and self._cache_key == key:
            return self._cache
        suffix = self.path.suffix.lower()
        if suffix in SCRIPT_SUFFIXES:
            value = analyze_script(self.text)
        elif suffix == SCENE_SUFFIX:
            value = analyze_scene(self.text, self.path, index.root)
        elif suffix == INPUT_SUFFIX:
            value = analyze_input(self.text)
        elif suffix == RULES_SUFFIX:
            value = analyze_rules(self.text, self.path, index)
        elif suffix == UI_SUFFIX:
            value = analyze_ui(self.text, self.path, index)
        else:
            value = None
        self._cache = value
        self._cache_key = key
        return value

    def invalidate(self) -> None:
        self._cache = None
        self._cache_key = None


class WorkspaceIndex:
    def __init__(self, root: Path | None = None) -> None:
        self.root = root
        self.docs: dict[str, Document] = {}
        self.generation = 0

    def bump(self) -> None:
        self.generation += 1

    def key(self, path: Path) -> str:
        try:
            return str(path.resolve())
        except OSError:
            return str(path)

    def scan(self) -> None:
        if self.root is None or not self.root.is_dir():
            return
        for dirpath, dirnames, filenames in os.walk(self.root, followlinks=False):
            dirnames[:] = sorted(
                d for d in dirnames
                if d not in SKIP_DIR_NAMES and not d.startswith("build")
                and not (Path(dirpath) / d).is_symlink())
            for name in sorted(filenames):
                full = Path(dirpath) / name
                if full.is_symlink() or not full.is_file():
                    continue
                if full.suffix.lower() not in (
                        *SCRIPT_SUFFIXES, SCENE_SUFFIX, INPUT_SUFFIX,
                        RULES_SUFFIX, UI_SUFFIX):
                    continue
                self.ensure(full)
        self.bump()

    def ensure(self, path: Path) -> Document | None:
        key = self.key(path)
        doc = self.docs.get(key)
        if doc is not None:
            return doc
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError):
            return None
        doc = Document(path, path_to_uri(path), text)
        self.docs[key] = doc
        return doc

    def open(self, path: Path, text: str, version: int | None) -> Document:
        key = self.key(path)
        doc = self.docs.get(key)
        if doc is None:
            doc = Document(path, path_to_uri(path), text, version)
            self.docs[key] = doc
        else:
            doc.text = text
            doc.version = version
            doc.invalidate()
        self.bump()
        return doc

    def update(self, path: Path, text: str, version: int | None) -> Document:
        return self.open(path, text, version)

    def close(self, path: Path) -> None:
        key = self.key(path)
        doc = self.docs.get(key)
        if doc is None:
            return
        try:
            doc.text = path.read_text(encoding="utf-8")
            doc.invalidate()
        except (OSError, UnicodeDecodeError):
            self.docs.pop(key, None)
        self.bump()

    def get(self, path: Path) -> Document | None:
        return self.docs.get(self.key(path))

    def documents(self) -> list[Document]:
        return list(self.docs.values())

    def project_root_for(self, path: Path) -> Path | None:
        if self.root is not None:
            return self.root
        parent = path.parent
        if parent.name == "scenes":
            return parent.parent
        return parent

    def resolve_script(self, project_root: Path | None, rel: str) -> Path | None:
        candidates: list[Path] = []
        if project_root is not None:
            candidates.append(project_root / rel)
        if self.root is not None:
            candidates.append(self.root / rel)
        for candidate in candidates:
            if candidate.is_file():
                return candidate
            doc = self.get(candidate)
            if doc is not None:
                return candidate
        return None

    def script(self, path: Path) -> ScriptAnalysis | None:
        doc = self.ensure(path)
        if doc is None:
            doc = self.get(path)
        if doc is None:
            return None
        analysis = doc.analysis(self)
        return analysis if isinstance(analysis, ScriptAnalysis) else None

    def scene(self, path: Path | None) -> SceneAnalysis | None:
        if path is None:
            return None
        doc = self.ensure(path)
        if doc is None:
            doc = self.get(path)
        if doc is None:
            return None
        analysis = doc.analysis(self)
        return analysis if isinstance(analysis, SceneAnalysis) else None

    def input_map(self, path: Path | None) -> InputAnalysis | None:
        if path is None:
            return None
        doc = self.ensure(path)
        if doc is None:
            doc = self.get(path)
        if doc is None:
            return None
        analysis = doc.analysis(self)
        return analysis if isinstance(analysis, InputAnalysis) else None

    def all_scene_nodes(self) -> list[tuple[Document, SceneNode]]:
        out: list[tuple[Document, SceneNode]] = []
        for doc in self.documents():
            if doc.path.suffix.lower() != SCENE_SUFFIX:
                continue
            analysis = doc.analysis(self)
            if isinstance(analysis, SceneAnalysis):
                for node in analysis.nodes:
                    out.append((doc, node))
        return out

    def all_input_actions(self) -> list[tuple[Document, InputAction]]:
        out: list[tuple[Document, InputAction]] = []
        for doc in self.documents():
            if doc.path.suffix.lower() != INPUT_SUFFIX:
                continue
            analysis = doc.analysis(self)
            if isinstance(analysis, InputAnalysis):
                for action in analysis.actions:
                    out.append((doc, action))
        return out


def word_at(line: str, col: int) -> tuple[str, int, int]:
    start = col
    while start > 0 and (line[start - 1].isalnum() or line[start - 1] == "_"):
        start -= 1
    end = col
    while end < len(line) and (line[end].isalnum() or line[end] == "_"):
        end += 1
    return line[start:end], start, end


def _symbol_at(analysis: ScriptAnalysis, name: str, line: int, col: int) -> Symbol | None:
    for sym in analysis.symbols:
        if sym.name != name:
            continue
        if sym.line == line and sym.col <= col <= sym.end_col:
            return sym
    for sym in analysis.symbols:
        if sym.name == name and sym.kind in ("fn", "struct", "enum", "var", "param"):
            return sym
    return None


def _resolve_member(analysis: ScriptAnalysis, container: str, member: str) -> Symbol | None:
    for sym in analysis.symbols:
        if sym.container == container and sym.name == member:
            return sym
    return None


def _local_at(analysis: ScriptAnalysis, name: str, line: int) -> LocalInfo | None:
    found = None
    for local in analysis.locals:
        if local.name == name and local.line <= line:
            found = local
    return found


def _enclosing_string(text: str, line: int, col: int) -> tuple[str, int] | None:
    lines = text.split("\n")
    if line >= len(lines):
        return None
    current = lines[line]
    start = current.rfind('"', 0, col)
    if start < 0:
        return None
    end = current.find('"', start + 1)
    if end < 0 or end < col:
        return None
    prefix = current[:start]
    if "await_event" not in prefix:
        return None
    return current[start + 1:end], start + 1


def _rules_payload_span(line: str) -> tuple[int, int]:
    spans = _field_spans(line)
    if len(spans) == 9:
        return spans[8]
    if len(spans) >= 8:
        return spans[7]
    return (len(line), len(line))


def _rules_call_span(line: str) -> tuple[int, int, int, int] | None:
    start, end = _rules_payload_span(line)
    payload = line[start:end]
    hash_at = payload.find("#")
    if hash_at <= 0:
        return None
    lparen = payload.find("(", hash_at + 1)
    if lparen < 0:
        lparen = len(payload)
    return (start, start + hash_at, start + hash_at + 1, start + lparen)


COMPLETION_KIND = {
    "fn": 3, "struct": 22, "enum": 13, "enum_member": 20, "struct_field": 5,
    "var": 6, "param": 6, "keyword": 14, "type": 25, "host": 3,
    "node": 19, "action": 6, "event": 23, "placeholder": 6,
}


def _item(label: str, kind: int, detail: str = "",
          documentation: str = "") -> dict:
    item = {"label": label, "kind": kind}
    if detail:
        item["detail"] = detail
    if documentation:
        item["documentation"] = {"kind": "markdown", "value": documentation}
    return item


class Server:
    def __init__(self, index: WorkspaceIndex, stdin, stdout) -> None:
        self.index = index
        self.stdin = stdin
        self.stdout = stdout
        self.shutdown_requested = False
        self.exit_code = 1
        self.running = True

    # -- transport -------------------------------------------------------
    def send(self, payload: dict) -> None:
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        header = b"Content-Length: " + str(len(body)).encode("ascii") + b"\r\n\r\n"
        self.stdout.write(header + body)
        self.stdout.flush()

    def respond(self, msg_id, result) -> None:
        self.send({"jsonrpc": "2.0", "id": msg_id, "result": result})

    def respond_error(self, msg_id, code: int, message: str) -> None:
        self.send({"jsonrpc": "2.0", "id": msg_id,
                   "error": {"code": code, "message": message}})

    def notify(self, method: str, params: dict) -> None:
        self.send({"jsonrpc": "2.0", "method": method, "params": params})

    def _read_message(self):
        headers: dict[str, str] = {}
        while True:
            line = self.stdin.readline()
            if not line:
                return None
            if line in (b"\r\n", b"\n"):
                break
            try:
                text = line.decode("ascii").strip()
            except UnicodeDecodeError:
                return None
            if ":" in text:
                key, value = text.split(":", 1)
                headers[key.strip().lower()] = value.strip()
        try:
            length = int(headers.get("content-length", "0"))
        except ValueError:
            return None
        if length <= 0:
            return None
        body = b""
        while len(body) < length:
            chunk = self.stdin.read(length - len(body))
            if not chunk:
                return None
            body += chunk
        return body

    def run(self) -> int:
        while self.running:
            body = self._read_message()
            if body is None:
                break
            try:
                message = json.loads(body.decode("utf-8"))
            except (UnicodeDecodeError, json.JSONDecodeError):
                self.respond_error(None, -32700, "Parse error")
                continue
            if not isinstance(message, dict):
                self.respond_error(None, -32700, "Parse error")
                continue
            self.dispatch(message)
        return self.exit_code

    def dispatch(self, message: dict) -> None:
        method = message.get("method")
        msg_id = message.get("id")
        params = message.get("params") or {}
        is_request = "id" in message
        if method == "exit":
            self.exit_code = 0 if self.shutdown_requested else 1
            self.running = False
            return
        if method == "initialize":
            self.respond(msg_id, self.on_initialize(params))
            return
        if method == "shutdown":
            self.shutdown_requested = True
            self.respond(msg_id, None)
            return
        if not is_request:
            self.on_notification(method, params)
            return
        handlers = {
            "textDocument/completion": self.on_completion,
            "textDocument/definition": self.on_definition,
            "textDocument/hover": self.on_hover,
            "textDocument/documentSymbol": self.on_document_symbol,
            "workspace/symbol": self.on_workspace_symbol,
            "textDocument/references": self.on_references,
            "textDocument/signatureHelp": self.on_signature_help,
        }
        handler = handlers.get(method)
        if handler is None:
            self.respond_error(msg_id, -32601, f"Method not found: {method}")
            return
        try:
            self.respond(msg_id, handler(params))
        except Exception as exc:  # noqa: BLE001 - keep the server alive
            self.respond_error(msg_id, -32603, f"Internal error: {exc}")

    def on_notification(self, method, params) -> None:
        if method == "initialized":
            return
        if method == "textDocument/didOpen":
            item = params.get("textDocument") or {}
            path = uri_to_path(item.get("uri", ""))
            doc = self.index.open(path, item.get("text", ""), item.get("version"))
            self.publish(doc)
            return
        if method == "textDocument/didChange":
            item = params.get("textDocument") or {}
            path = uri_to_path(item.get("uri", ""))
            changes = params.get("contentChanges") or []
            text = changes[-1].get("text", "") if changes else ""
            doc = self.index.update(path, text, item.get("version"))
            self.publish(doc)
            return
        if method == "textDocument/didSave":
            item = params.get("textDocument") or {}
            path = uri_to_path(item.get("uri", ""))
            doc = self.index.get(path)
            if doc is not None and "text" in params:
                doc.text = params["text"]
                doc.invalidate()
                self.index.bump()
            if doc is None:
                doc = self.index.ensure(path)
            if doc is not None:
                self.publish(doc)
            return
        if method == "textDocument/didClose":
            item = params.get("textDocument") or {}
            path = uri_to_path(item.get("uri", ""))
            self.index.close(path)
            self.notify("textDocument/publishDiagnostics",
                        {"uri": item.get("uri", ""), "diagnostics": []})
            return
        if method == "workspace/didChangeWatchedFiles":
            self.index.scan()
            for doc in self.index.documents():
                self.publish(doc)
            return
        return

    def publish(self, doc: Document | None) -> None:
        if doc is None:
            return
        analysis = doc.analysis(self.index)
        diags = getattr(analysis, "diagnostics", []) if analysis is not None else []
        lines = doc.lines
        self.notify("textDocument/publishDiagnostics", {
            "uri": doc.uri,
            "diagnostics": [d.to_lsp(lines) for d in diags],
        })

    # -- lifecycle -------------------------------------------------------
    def on_initialize(self, params: dict) -> dict:
        root_uri = params.get("rootUri")
        folders = params.get("workspaceFolders") or []
        if self.index.root is None:
            candidate = None
            if folders and isinstance(folders, list):
                candidate = folders[0].get("uri")
            if not candidate:
                candidate = root_uri
            if candidate:
                try:
                    self.index.root = uri_to_path(candidate)
                except ValueError:
                    self.index.root = None
            self.index.scan()
        return {
            "capabilities": {
                "textDocumentSync": 1,
                "completionProvider": {
                    "triggerCharacters": [".", "#", "$", '"', "(", ","],
                    "resolveProvider": False,
                },
                "definitionProvider": True,
                "hoverProvider": True,
                "documentSymbolProvider": True,
                "workspaceSymbolProvider": True,
                "referencesProvider": True,
                "signatureHelpProvider": {"triggerCharacters": ["(", ","]},
            },
            "serverInfo": {"name": "mathot-lsp", "version": "2.0.0"},
        }

    # -- helpers ---------------------------------------------------------
    def _doc(self, params: dict) -> tuple[Document | None, int, int]:
        item = params.get("textDocument") or {}
        position = params.get("position") or {}
        try:
            path = uri_to_path(item.get("uri", ""))
        except ValueError:
            return None, 0, 0
        doc = self.index.get(path)
        if doc is None:
            doc = self.index.ensure(path)
        line = int(position.get("line", 0))
        character = int(position.get("character", 0))
        if doc is None:
            return None, line, character
        lines = doc.lines
        text = lines[line] if 0 <= line < len(lines) else ""
        return doc, line, utf16_col_to_index(text, character)

    def _location(self, path: Path, line: int, col: int, end_col: int,
                  lines: list[str]) -> dict:
        return {
            "uri": path_to_uri(path),
            "range": {
                "start": {"line": line,
                          "character": index_to_utf16_col(
                              lines[line] if line < len(lines) else "", col)},
                "end": {"line": line,
                        "character": index_to_utf16_col(
                            lines[line] if line < len(lines) else "", end_col)},
            },
        }

    # -- completion ------------------------------------------------------
    def on_completion(self, params: dict):
        doc, line, col = self._doc(params)
        if doc is None:
            return {"isIncomplete": False, "items": []}
        suffix = doc.path.suffix.lower()
        if suffix in SCRIPT_SUFFIXES:
            items = self._completion_script(doc, line, col)
        elif suffix == RULES_SUFFIX:
            items = self._completion_rules(doc, line, col)
        else:
            items = []
        return {"isIncomplete": False, "items": items}

    def _completion_script(self, doc: Document, line: int, col: int) -> list[dict]:
        analysis = doc.analysis(self.index)
        if not isinstance(analysis, ScriptAnalysis):
            return []
        text = doc.text
        lines = doc.lines
        line_text = lines[line] if line < len(lines) else ""
        event = _enclosing_string(text, line, col)
        if event is not None:
            items: list[dict] = []
            for other, action in self.index.all_input_actions():
                items.append(_item(action.name, COMPLETION_KIND["action"],
                                   f"input action ({other.path.name})",
                                   f"Input action `{action.name}` from "
                                   f"`{other.path.name}`."))
            for other, node in self.index.all_scene_nodes():
                items.append(_item(node.name, COMPLETION_KIND["node"],
                                   f"scene node {node.node_id}",
                                   f"Scene node `{node.name}` (id {node.node_id}) "
                                   f"from `{other.path.name}`."))
            return items
        prefix = line_text[:col]
        stripped = prefix.rstrip()
        if stripped.endswith("."):
            base = stripped[:-1]
            name, _, _ = word_at(base, len(base))
            if name in analysis.enums:
                info = analysis.enums[name]
                return [_item(member, COMPLETION_KIND["enum_member"],
                              f"{name}.{member} = {value}",
                              f"Enum member `{name}.{member}` = {value}.")
                        for member, (value, *_rest) in info.members.items()]
            local = _local_at(analysis, name, line)
            if local is not None and local.type_name == "struct":
                info = analysis.structs.get(local.struct_name)
                if info is not None:
                    return [_item(field, COMPLETION_KIND["struct_field"],
                                  f"{local.struct_name}.{field}: {ftype}",
                                  f"Field `{field}: {ftype}` of struct "
                                  f"`{local.struct_name}`.")
                            for field, (ftype, *_rest) in info.fields.items()]
            return []
        items = []
        seen: set[str] = set()
        for local in analysis.locals:
            if local.line > line or local.name in seen:
                continue
            seen.add(local.name)
            items.append(_item(local.name, COMPLETION_KIND["var"],
                               f"{local.name}: {local.type_name}",
                               f"Local `{local.name}: {local.type_name}`."))
        for name, info in analysis.funcs.items():
            if name in seen:
                continue
            seen.add(name)
            signature = ", ".join(f"{n}: {t}" for n, t, *_ in info.params)
            items.append(_item(name, COMPLETION_KIND["fn"],
                               f"fn {name}({signature}) -> {info.ret}",
                               f"```mathot\nfn {name}({signature}) -> {info.ret}\n```"))
        for name, info in analysis.structs.items():
            if name in seen:
                continue
            seen.add(name)
            items.append(_item(name, COMPLETION_KIND["struct"],
                               f"struct {name}",
                               f"Struct `{name}` with {len(info.fields)} field(s)."))
        for name, info in analysis.enums.items():
            if name in seen:
                continue
            seen.add(name)
            items.append(_item(name, COMPLETION_KIND["enum"], f"enum {name}",
                               f"Enum `{name}` with {len(info.members)} member(s)."))
        for keyword in SCRIPT_KEYWORDS:
            if keyword in seen:
                continue
            seen.add(keyword)
            items.append(_item(keyword, COMPLETION_KIND["keyword"]))
        for name, spec in HOST_BY_NAME.items():
            if name in seen:
                continue
            seen.add(name)
            signature = ", ".join(spec[1])
            items.append(_item(name, COMPLETION_KIND["host"],
                               f"fn {name}({signature}) -> {spec[2]}",
                               f"Host binding `{name}` ({spec[3]}). {spec[4]}"))
        for other, node in self.index.all_scene_nodes():
            if node.name in seen:
                continue
            seen.add(node.name)
            items.append(_item(node.name, COMPLETION_KIND["node"],
                               f"scene node {node.node_id}",
                               f"Scene node `{node.name}` (id {node.node_id}) "
                               f"from `{other.path.name}`."))
        for other, action in self.index.all_input_actions():
            if action.name in seen:
                continue
            seen.add(action.name)
            items.append(_item(action.name, COMPLETION_KIND["action"],
                               f"input action ({other.path.name})",
                               f"Input action `{action.name}` from "
                               f"`{other.path.name}`."))
        return items

    def _completion_rules(self, doc: Document, line: int, col: int) -> list[dict]:
        lines = doc.lines
        line_text = lines[line] if line < len(lines) else ""
        start, end = _rules_payload_span(line_text)
        if not (start <= col <= end):
            return []
        payload = line_text[start:end]
        head = payload[:max(0, col - start)]
        hash_at = head.find("#")
        project_root = self.index.project_root_for(doc.path)
        if hash_at >= 0:
            lparen = head.find("(", hash_at)
            if lparen < 0:
                rel = payload[:hash_at]
                target = self.index.resolve_script(project_root, rel)
                analysis = self.index.script(target) if target else None
                if analysis is None:
                    return []
                items = []
                for name, info in analysis.funcs.items():
                    signature = ", ".join(f"{n}: {t}" for n, t, *_ in info.params)
                    items.append(_item(
                        name, COMPLETION_KIND["fn"],
                        f"fn {name}({signature}) -> {info.ret}",
                        f"```mathot\nfn {name}({signature}) -> {info.ret}\n```"))
                return items
            segment = head[lparen + 1:]
            last = segment.split(",")[-1].strip()
            if last == "" or last.startswith("$"):
                return [_item(name, COMPLETION_KIND["placeholder"], name,
                              f"Rule placeholder `{name}`.")
                        for name in ("$source_id", "$target_id", "$score",
                                     "$dx", "$dy", "$var:")]
            return []
        if "$" in head:
            return [_item(name, COMPLETION_KIND["placeholder"], name,
                          f"Rule placeholder `{name}`.")
                    for name in ("$source_id", "$target_id", "$score", "$dx",
                                 "$dy", "$var:")]
        return []

    # -- definition ------------------------------------------------------
    def on_definition(self, params: dict):
        doc, line, col = self._doc(params)
        if doc is None:
            return None
        suffix = doc.path.suffix.lower()
        if suffix in SCRIPT_SUFFIXES:
            return self._definition_script(doc, line, col)
        if suffix == RULES_SUFFIX:
            return self._definition_rules(doc, line, col)
        if suffix == SCENE_SUFFIX:
            return self._definition_scene(doc, line, col)
        return None

    def _definition_script(self, doc: Document, line: int, col: int):
        analysis = doc.analysis(self.index)
        if not isinstance(analysis, ScriptAnalysis):
            return None
        lines = doc.lines
        line_text = lines[line] if line < len(lines) else ""
        event = _enclosing_string(doc.text, line, col)
        if event is not None:
            name = event[0]
            for other, action in self.index.all_input_actions():
                if action.name == name:
                    return [self._location(other.path, action.line, action.col,
                                           action.end_col, other.lines)]
            for other, node in self.index.all_scene_nodes():
                if node.name == name:
                    return [self._location(other.path, node.line, node.name_col,
                                           node.name_end_col, other.lines)]
            return None
        name, start, _end = word_at(line_text, col)
        if not name:
            return None
        before = line_text[:start].rstrip()
        if before.endswith("."):
            base = before[:-1]
            container, _, _ = word_at(base, len(base))
            if container in analysis.enums:
                info = analysis.enums[container]
                if name in info.members:
                    value, mline, mcol, mel, mec = info.members[name]
                    return [self._location(doc.path, mline, mcol, mec, lines)]
            local = _local_at(analysis, container, line)
            if local is not None and local.type_name == "struct":
                info = analysis.structs.get(local.struct_name)
                if info is not None and name in info.fields:
                    ftype, fline, fcol, fel, fec = info.fields[name]
                    return [self._location(doc.path, fline, fcol, fec, lines)]
            return None
        sym = _symbol_at(analysis, name, line, col)
        if sym is not None:
            return [self._location(doc.path, sym.line, sym.col, sym.end_col, lines)]
        for other, node in self.index.all_scene_nodes():
            if node.name == name:
                return [self._location(other.path, node.line, node.name_col,
                                       node.name_end_col, other.lines)]
        for other, action in self.index.all_input_actions():
            if action.name == name:
                return [self._location(other.path, action.line, action.col,
                                       action.end_col, other.lines)]
        return None

    def _definition_rules(self, doc: Document, line: int, col: int):
        lines = doc.lines
        line_text = lines[line] if line < len(lines) else ""
        span = _rules_call_span(line_text)
        if span is not None:
            p0, p1, f0, f1 = span
            if p0 <= col <= f1:
                rel = line_text[p0:p1]
                fn = line_text[f0:f1]
                project_root = self.index.project_root_for(doc.path)
                target = self.index.resolve_script(project_root, rel)
                analysis = self.index.script(target) if target else None
                if analysis is not None and fn in analysis.funcs:
                    info = analysis.funcs[fn]
                    return [self._location(target, info.line, info.col,
                                           info.end_col, target.read_text(
                                               encoding="utf-8").split("\n"))]
                return None
        spans = _field_spans(line_text)
        if len(spans) in (8, 9):
            for k in (3, 4):
                a, b = spans[k]
                if a <= col <= b:
                    try:
                        node_id = int(line_text[a:b], 10)
                    except ValueError:
                        return None
                    scene_path = Path(str(doc.path)[:-len(RULES_SUFFIX)])
                    scene = self.index.scene(scene_path)
                    if scene is None:
                        return None
                    for node in scene.nodes:
                        if node.node_id == node_id:
                            scene_doc = self.index.get(scene_path)
                            scene_lines = (scene_doc.lines if scene_doc is not None
                                           else scene_path.read_text(
                                               encoding="utf-8").split("\n"))
                            return [self._location(scene_path, node.line,
                                                   node.name_col,
                                                   node.name_end_col,
                                                   scene_lines)]
        return None

    def _definition_scene(self, doc: Document, line: int, col: int):
        analysis = doc.analysis(self.index)
        if not isinstance(analysis, SceneAnalysis):
            return None
        lines = doc.lines
        for node in analysis.nodes:
            if node.line != line:
                continue
            if node.parent_col <= col <= node.parent_end_col and node.parent_id:
                for parent in analysis.nodes:
                    if parent.node_id == node.parent_id:
                        return [self._location(doc.path, parent.line,
                                               parent.name_col,
                                               parent.name_end_col, lines)]
        return None

    # -- hover -----------------------------------------------------------
    def on_hover(self, params: dict):
        doc, line, col = self._doc(params)
        if doc is None:
            return None
        suffix = doc.path.suffix.lower()
        if suffix in SCRIPT_SUFFIXES:
            return self._hover_script(doc, line, col)
        if suffix == RULES_SUFFIX:
            return self._hover_rules(doc, line, col)
        if suffix == SCENE_SUFFIX:
            return self._hover_scene(doc, line, col)
        if suffix == INPUT_SUFFIX:
            return self._hover_input(doc, line, col)
        return None

    def _hover_range(self, doc: Document, line: int, start: int, end: int) -> dict:
        lines = doc.lines
        text = lines[line] if line < len(lines) else ""
        return {"start": {"line": line,
                          "character": index_to_utf16_col(text, start)},
                "end": {"line": line,
                        "character": index_to_utf16_col(text, end)}}

    def _hover_script(self, doc: Document, line: int, col: int):
        analysis = doc.analysis(self.index)
        if not isinstance(analysis, ScriptAnalysis):
            return None
        lines = doc.lines
        line_text = lines[line] if line < len(lines) else ""
        event = _enclosing_string(doc.text, line, col)
        if event is not None:
            name, start = event
            for other, action in self.index.all_input_actions():
                if action.name == name:
                    return {"contents": {"kind": "markdown", "value": (
                        f"**input action** `{action.name}`\n\n"
                        f"- primary: `{scancode_name(action.key_primary)}`\n"
                        f"- secondary: `{scancode_name(action.key_secondary)}`\n"
                        f"- gamepad: `{gamepad_button_name(action.gamepad_button)}` "
                        f"/ `{gamepad_axis_name(action.gamepad_axis)}`\n"
                        f"- deadzone: `{action.deadzone:.3f}`\n"
                        f"- source: `{other.path.name}`")},
                        "range": self._hover_range(doc, line, start,
                                                   start + len(name))}
            for other, node in self.index.all_scene_nodes():
                if node.name == name:
                    return {"contents": {"kind": "markdown", "value": (
                        f"**scene node** `{node.name}` (id {node.node_id})\n\n"
                        f"- source: `{other.path.name}`")},
                        "range": self._hover_range(doc, line, start,
                                                   start + len(name))}
            return None
        name, start, end = word_at(line_text, col)
        if not name:
            return None
        before = line_text[:start].rstrip()
        if before.endswith("."):
            base = before[:-1]
            container, _, _ = word_at(base, len(base))
            if container in analysis.enums:
                info = analysis.enums[container]
                if name in info.members:
                    value = info.members[name][0]
                    return {"contents": {"kind": "markdown", "value": (
                        f"**enum member** `{container}.{name}` = `{value}`")},
                        "range": self._hover_range(doc, line, start, end)}
            local = _local_at(analysis, container, line)
            if local is not None and local.type_name == "struct":
                info = analysis.structs.get(local.struct_name)
                if info is not None and name in info.fields:
                    ftype = info.fields[name][0]
                    return {"contents": {"kind": "markdown", "value": (
                        f"**field** `{local.struct_name}.{name}: {ftype}`")},
                        "range": self._hover_range(doc, line, start, end)}
            return None
        local = _local_at(analysis, name, line)
        if local is not None:
            detail = local.type_name
            if local.type_name == "struct":
                detail = local.struct_name
            elif local.type_name == "array":
                detail = f"array<{local.elem}>"
            return {"contents": {"kind": "markdown", "value": (
                f"**{'parameter' if local.is_param else 'variable'}** "
                f"`{name}: {detail}`")},
                "range": self._hover_range(doc, line, start, end)}
        if name in analysis.funcs:
            info = analysis.funcs[name]
            signature = ", ".join(f"{n}: {t}" for n, t, *_ in info.params)
            return {"contents": {"kind": "markdown", "value": (
                f"```mathot\nfn {name}({signature}) -> {info.ret}\n```")},
                "range": self._hover_range(doc, line, start, end)}
        if name in analysis.structs:
            info = analysis.structs[name]
            fields = "\n".join(f"- `{f}: {t}`" for f, (t, *_r) in info.fields.items())
            return {"contents": {"kind": "markdown", "value": (
                f"**struct** `{name}`\n\n{fields}")},
                "range": self._hover_range(doc, line, start, end)}
        if name in analysis.enums:
            info = analysis.enums[name]
            members = ", ".join(f"{m} = {v[0]}" for m, v in info.members.items())
            return {"contents": {"kind": "markdown", "value": (
                f"**enum** `{name}`\n\n`{members}`")},
                "range": self._hover_range(doc, line, start, end)}
        if name in HOST_BY_NAME:
            spec = HOST_BY_NAME[name]
            signature = ", ".join(spec[1])
            return {"contents": {"kind": "markdown", "value": (
                f"```mathot\nfn {name}({signature}) -> {spec[2]}\n```\n\n"
                f"{spec[4]}\n\n_capability: `{spec[3]}`_")},
                "range": self._hover_range(doc, line, start, end)}
        for other, node in self.index.all_scene_nodes():
            if node.name == name:
                return {"contents": {"kind": "markdown", "value": (
                    f"**scene node** `{node.name}` (id {node.node_id})\n\n"
                    f"- position: `({node.x:g}, {node.y:g})`\n"
                    f"- source: `{other.path.name}`")},
                    "range": self._hover_range(doc, line, start, end)}
        for other, action in self.index.all_input_actions():
            if action.name == name:
                return {"contents": {"kind": "markdown", "value": (
                    f"**input action** `{action.name}`\n\n"
                    f"- primary: `{scancode_name(action.key_primary)}`\n"
                    f"- source: `{other.path.name}`")},
                    "range": self._hover_range(doc, line, start, end)}
        return None

    def _hover_rules(self, doc: Document, line: int, col: int):
        analysis = doc.analysis(self.index)
        if not isinstance(analysis, RulesAnalysis):
            return None
        lines = doc.lines
        line_text = lines[line] if line < len(lines) else ""
        spans = _field_spans(line_text)
        if len(spans) not in (8, 9):
            return None
        if len(spans) == 9:
            cond_start, cond_end = spans[7]
            if cond_start <= col <= cond_end:
                cond_text = line_text[cond_start:cond_end]
                try:
                    cond = rb.parse_condition(cond_text)
                except ValueError as exc:
                    return {"contents": {"kind": "markdown", "value": (
                        f"**condition** `{cond_text}`\n\n_invalid: {exc}_")},
                        "range": self._hover_range(doc, line, cond_start,
                                                   cond_end)}
                if cond.kind == rb.COND_NONE:
                    body = "Always matches (unconditional rule)."
                else:
                    body = (f"Variable `{cond.var_name}` "
                            f"(`{rb.VAR_TYPE_TAG[cond.value_type]}`) "
                            f"`{rb.CMP_OP_TEXT[cond.op]}`")
                return {"contents": {"kind": "markdown", "value": (
                    f"**condition** `{cond_text}`\n\n{body}")},
                    "range": self._hover_range(doc, line, cond_start,
                                               cond_end)}
        payload_start, payload_end = spans[8] if len(spans) == 9 else spans[7]
        if payload_start <= col <= payload_end:
            payload = line_text[payload_start:payload_end]
            try:
                call = rb.parse_script_call(payload)
            except ValueError:
                return {"contents": {"kind": "markdown", "value": (
                    f"**script call** `{payload}`\n\n_invalid payload_")},
                    "range": self._hover_range(doc, line, payload_start,
                                               payload_end)}
            project_root = self.index.project_root_for(doc.path)
            target = self.index.resolve_script(project_root, call.script_path)
            script = self.index.script(target) if target else None
            info = script.funcs.get(call.func_name) if script else None
            if info is not None:
                signature = ", ".join(f"{n}: {t}" for n, t, *_ in info.params)
                body = (f"```mathot\nfn {call.func_name}({signature}) -> "
                        f"{info.ret}\n```")
            else:
                body = "_target function not found_"
            return {"contents": {"kind": "markdown", "value": (
                f"**script call** `{call.script_path}#{call.func_name}`\n\n{body}")},
                "range": self._hover_range(doc, line, payload_start, payload_end)}
        for k, label in ((3, "source_id"), (4, "target_id")):
            a, b = spans[k]
            if a <= col <= b:
                scene_path = Path(str(doc.path)[:-len(RULES_SUFFIX)])
                scene = self.index.scene(scene_path)
                try:
                    node_id = int(line_text[a:b], 10)
                except ValueError:
                    return None
                if scene is not None:
                    for node in scene.nodes:
                        if node.node_id == node_id:
                            return {"contents": {"kind": "markdown", "value": (
                                f"**{label}** `{node_id}` -> node `{node.name}`\n\n"
                                f"- position: `({node.x:g}, {node.y:g})`\n"
                                f"- source: `{scene_path.name}`")},
                                "range": self._hover_range(doc, line, a, b)}
                return {"contents": {"kind": "markdown", "value": (
                    f"**{label}** `{node_id}` (no matching scene node)")},
                    "range": self._hover_range(doc, line, a, b)}
        return None

    def _hover_scene(self, doc: Document, line: int, col: int):
        analysis = doc.analysis(self.index)
        if not isinstance(analysis, SceneAnalysis):
            return None
        lines = doc.lines
        for node in analysis.nodes:
            if node.line != line:
                continue
            if node.parent_col <= col <= node.parent_end_col:
                parent = next((n for n in analysis.nodes
                               if n.node_id == node.parent_id), None)
                label = parent.name if parent is not None else "root"
                return {"contents": {"kind": "markdown", "value": (
                    f"**parent_id** `{node.parent_id}` -> `{label}`")},
                    "range": self._hover_range(doc, line, node.parent_col,
                                               node.parent_end_col)}
            if node.asset_col <= col <= node.asset_end_col:
                return {"contents": {"kind": "markdown", "value": (
                    f"**asset** `{node.asset or '(none)'}`")},
                    "range": self._hover_range(doc, line, node.asset_col,
                                               node.asset_end_col)}
            return {"contents": {"kind": "markdown", "value": (
                f"**node** `{node.name}` (id {node.node_id})\n\n"
                f"- position: `({node.x:g}, {node.y:g})`\n"
                f"- rotation: `{node.rad:g}` rad\n"
                f"- scale: `({node.sx:g}, {node.sy:g})`\n"
                f"- visible: `{'true' if node.visible else 'false'}`\n"
                f"- parent_id: `{node.parent_id}`\n"
                f"- asset: `{node.asset or '(none)'}`")},
                "range": self._hover_range(doc, line, node.name_col,
                                           node.name_end_col)}
        return None

    def _hover_input(self, doc: Document, line: int, col: int):
        analysis = doc.analysis(self.index)
        if not isinstance(analysis, InputAnalysis):
            return None
        lines = doc.lines
        for action in analysis.actions:
            if action.line != line:
                continue
            return {"contents": {"kind": "markdown", "value": (
                f"**input action** `{action.name}`\n\n"
                f"- primary: `{scancode_name(action.key_primary)}` "
                f"({action.key_primary})\n"
                f"- secondary: `{scancode_name(action.key_secondary)}` "
                f"({action.key_secondary})\n"
                f"- gamepad button: `{gamepad_button_name(action.gamepad_button)}`\n"
                f"- gamepad axis: `{gamepad_axis_name(action.gamepad_axis)}`\n"
                f"- deadzone: `{action.deadzone:.3f}`")},
                "range": self._hover_range(doc, line, action.col, action.end_col)}
        return None

    # -- symbols ---------------------------------------------------------
    def on_document_symbol(self, params: dict):
        doc, _line, _col = self._doc(params)
        if doc is None:
            return []
        analysis = doc.analysis(self.index)
        symbols = getattr(analysis, "symbols", []) if analysis is not None else []
        lines = doc.lines
        return [sym.to_lsp(lines) for sym in symbols]

    def on_workspace_symbol(self, params: dict):
        query = (params.get("query") or "").lower()
        out = []
        for doc in self.index.documents():
            analysis = doc.analysis(self.index)
            symbols = getattr(analysis, "symbols", []) if analysis is not None else []
            lines = doc.lines
            for sym in symbols:
                if query and query not in sym.name.lower():
                    continue
                entry = sym.to_lsp(lines)
                entry["location"] = {"uri": doc.uri, "range": entry["range"]}
                entry.pop("range", None)
                entry.pop("selectionRange", None)
                out.append(entry)
        return out

    def on_references(self, params: dict):
        doc, line, col = self._doc(params)
        if doc is None:
            return []
        lines = doc.lines
        line_text = lines[line] if line < len(lines) else ""
        name, _start, _end = word_at(line_text, col)
        if not name:
            return []
        locations = []
        analysis = doc.analysis(self.index)
        symbols = getattr(analysis, "symbols", []) if analysis is not None else []
        for sym in symbols:
            if sym.name == name:
                locations.append(self._location(doc.path, sym.line, sym.col,
                                                sym.end_col, lines))
        refs = getattr(analysis, "refs", []) if analysis is not None else []
        for (ref_name, rline, rcol, _rel, rend) in refs:
            if ref_name == name:
                locations.append(self._location(doc.path, rline, rcol, rend, lines))
        for other in self.index.documents():
            if other.path.suffix.lower() != RULES_SUFFIX:
                continue
            other_lines = other.lines
            for index, text in enumerate(other_lines):
                span = _rules_call_span(text)
                if span is None:
                    continue
                p0, p1, f0, f1 = span
                if text[f0:f1] == name:
                    locations.append(self._location(other.path, index, f0, f1,
                                                    other_lines))
        return locations

    # -- signature help --------------------------------------------------
    def on_signature_help(self, params: dict):
        doc, line, col = self._doc(params)
        if doc is None:
            return None
        analysis = doc.analysis(self.index)
        if not isinstance(analysis, ScriptAnalysis):
            return None
        tokens = analysis.tokens
        idx = -1
        for i, tok in enumerate(tokens):
            if tok.kind == "eof":
                break
            if (tok.line, tok.col) <= (line, col):
                idx = i
            else:
                break
        depth = 0
        open_idx = -1
        for i in range(idx, -1, -1):
            tok = tokens[i]
            if tok.kind != "op":
                continue
            if tok.text == ")":
                depth += 1
            elif tok.text == "(":
                if depth == 0:
                    open_idx = i
                    break
                depth -= 1
        if open_idx <= 0:
            return None
        name_tok = tokens[open_idx - 1]
        if name_tok.kind != "ident":
            return None
        name = name_tok.text
        if name in analysis.funcs:
            info = analysis.funcs[name]
            params_list = [(p[0], p[1]) for p in info.params]
            ret = info.ret
        elif name in HOST_BY_NAME:
            spec = HOST_BY_NAME[name]
            params_list = [(f"arg{i + 1}", t) for i, t in enumerate(spec[1])]
            ret = spec[2]
        else:
            return None
        active = 0
        depth = 0
        for i in range(open_idx + 1, idx + 1):
            tok = tokens[i]
            if tok.kind != "op":
                continue
            if tok.text in ("(", "[", "{"):
                depth += 1
            elif tok.text in (")", "]", "}"):
                depth -= 1
            elif tok.text == "," and depth == 0:
                active += 1
        signature = f"{name}({', '.join(f'{n}: {t}' for n, t in params_list)}) -> {ret}"
        return {
            "signatures": [{
                "label": signature,
                "parameters": [{"label": f"{n}: {t}"} for n, t in params_list],
            }],
            "activeSignature": 0,
            "activeParameter": min(active, max(0, len(params_list) - 1)),
        }


USAGE = """Mathot language server and static analyzer

Usage:
  python3 tools/mathot_lsp.py [--root <dir>]
  python3 tools/mathot_lsp.py --check <file_or_dir> [--root <dir>] [--json]
  python3 tools/mathot_lsp.py --print-editor-config <vscode|neovim|zed|helix>
  python3 tools/mathot_lsp.py --help

Modes:
  (default)          Stdio JSON-RPC language server (LSP 3.17).
  --check <path>     Analyze a file or directory tree and print diagnostics.
  --json             Emit --check diagnostics as JSON.
  --root <dir>       Workspace root used for cross-file resolution.
  --print-editor-config <editor>
                     Print a ready-to-use editor configuration snippet.
"""

EDITOR_CONFIGS = {
    "vscode": """{
  "mathot.languageServer": {
    "command": "python3",
    "args": ["tools/mathot_cli.py", "lsp"],
    "filetypes": [".mt2", ".mtscript", ".mtscene", ".input", ".rules"]
  }
}
""",
    "neovim": """-- ~/.config/nvim/init.lua
vim.filetype.add({
  extension = {
    mt2 = "mathot",
    mtscript = "mathot",
    mtscene = "mathotscene",
    input = "mathotinput",
    rules = "mathotrules",
  },
})
vim.api.nvim_create_autocmd("FileType", {
  pattern = { "mathot", "mathotscene", "mathotinput", "mathotrules" },
  callback = function(args)
    vim.lsp.start({
      name = "mathot",
      cmd = { "python3", "tools/mathot_cli.py", "lsp" },
      root_dir = vim.fs.dirname(vim.fs.find({ ".git" }, { upward = true })[1]),
    }, { bufnr = args.buf })
  end,
})
""",
    "zed": """{
  "lsp": {
    "mathot": {
      "command": {
        "path": "python3",
        "args": ["tools/mathot_cli.py", "lsp"]
      }
    }
  },
  "languages": {
    "Mathot": {
      "language_servers": ["mathot"],
      "grammar": "text.plain"
    }
  }
}
""",
    "helix": """# ~/.config/helix/languages.toml
[language-server.mathot]
command = "python3"
args = ["tools/mathot_cli.py", "lsp"]

[[language]]
name = "mathot"
scope = "source.mathot"
file-types = ["mt2", "mtscript", "mtscene", "input", "rules"]
language-servers = ["mathot"]
""",
}


def collect_paths(target: Path) -> list[Path]:
    if target.is_file():
        return [target]
    out: list[Path] = []
    for dirpath, dirnames, filenames in os.walk(target, followlinks=False):
        dirnames[:] = sorted(
            d for d in dirnames
            if d not in SKIP_DIR_NAMES and not d.startswith("build")
            and not (Path(dirpath) / d).is_symlink())
        for name in sorted(filenames):
            full = Path(dirpath) / name
            if full.is_symlink() or not full.is_file():
                continue
            if full.suffix.lower() in (
                    *SCRIPT_SUFFIXES, SCENE_SUFFIX, INPUT_SUFFIX,
                    RULES_SUFFIX, UI_SUFFIX):
                out.append(full)
    return out


def run_check(target: Path, root: Path | None, json_out: bool) -> int:
    index = WorkspaceIndex(root if root is not None else (
        target if target.is_dir() else None))
    index.scan()
    paths = collect_paths(target)
    records = []
    errors = 0
    warnings = 0
    for path in paths:
        doc = index.ensure(path)
        if doc is None:
            continue
        analysis = doc.analysis(index)
        diags = getattr(analysis, "diagnostics", []) if analysis is not None else []
        for diag in diags:
            if diag.severity == SEVERITY_ERROR:
                errors += 1
            elif diag.severity == SEVERITY_WARNING:
                warnings += 1
            records.append({
                "path": str(path),
                "line": diag.line + 1,
                "column": diag.col + 1,
                "severity": diag.severity,
                "message": diag.message,
            })
    if json_out:
        sys.stdout.write(json.dumps({
            "errors": errors,
            "warnings": warnings,
            "diagnostics": records,
        }, ensure_ascii=False, indent=2) + "\n")
    else:
        for record in records:
            label = "error" if record["severity"] == SEVERITY_ERROR else "warning"
            sys.stdout.write(
                f"{record['path']}:{record['line']}:{record['column']}: "
                f"{label}: {record['message']}\n")
        sys.stdout.write(
            f"{len(paths)} file(s) checked, {errors} error(s), "
            f"{warnings} warning(s)\n")
    return 1 if errors else 0


def main(argv: list[str] | None = None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    root: Path | None = None
    check: str | None = None
    json_out = False
    editor: str | None = None
    i = 0
    while i < len(args):
        arg = args[i]
        if arg in ("-h", "--help"):
            print(USAGE.strip())
            return 0
        if arg == "--root":
            if i + 1 >= len(args):
                sys.stderr.write("Hata: --root requires a directory.\n")
                return 2
            root = Path(args[i + 1])
            i += 2
            continue
        if arg == "--check":
            if i + 1 >= len(args):
                sys.stderr.write("Hata: --check requires a file or directory.\n")
                return 2
            check = args[i + 1]
            i += 2
            continue
        if arg == "--json":
            json_out = True
            i += 1
            continue
        if arg == "--print-editor-config":
            if i + 1 >= len(args):
                sys.stderr.write("Hata: --print-editor-config requires an editor name.\n")
                return 2
            editor = args[i + 1]
            i += 2
            continue
        sys.stderr.write(f"Hata: unknown option: {arg}\n")
        return 2
    if editor is not None:
        for stream in (sys.stdout, sys.stderr):
            if hasattr(stream, "reconfigure"):
                stream.reconfigure(encoding="utf-8", errors="replace")
        snippet = EDITOR_CONFIGS.get(editor)
        if snippet is None:
            sys.stderr.write(
                "Hata: unknown editor. Choose vscode, neovim, zed or helix.\n")
            return 2
        sys.stdout.write(snippet)
        return 0
    if check is not None:
        for stream in (sys.stdout, sys.stderr):
            if hasattr(stream, "reconfigure"):
                stream.reconfigure(encoding="utf-8", errors="replace")
        target = Path(check)
        if not target.exists():
            sys.stderr.write(f"Hata: path not found: {target}\n")
            return 2
        return run_check(target, root, json_out)
    index = WorkspaceIndex(root)
    index.scan()
    server = Server(index, sys.stdin.buffer, sys.stdout.buffer)
    return server.run()


if __name__ == "__main__":
    raise SystemExit(main())
