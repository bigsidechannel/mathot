#!/usr/bin/env python3
"""Shared Mathot rules bridge: mathot-rules-v1/v2/v3 <-> Mathot Script 2.0.

Usage:
  python3 tools/rules_bridge.py to-script <rules_file> [--scene <scene.mtscene>] [--out <out.mt2>]
  python3 tools/rules_bridge.py --help

The module mirrors src/editor/rules_bridge.c byte-for-byte in validation rules
and in the generated Script 2.0 source. Standard library only (Python 3.9+).
"""

from __future__ import annotations

from dataclasses import dataclass, field
import math
import os
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode = True

RULES_MAX = 64
RULE_SCRIPT_ARGS_MAX = 8
RULES_PAYLOAD_MAX = 256
RULES_SCRIPT_PATH_MAX = 128
RULES_COND_STR_MAX = 64
RULES_COND_TEXT_MAX = 192
VAR_NAME_MAX = 64
FIXED_SCALE = 1_000_000
INT64_MIN = -(1 << 63)
INT64_MAX = (1 << 63) - 1

RULE_LINE_MAX = 768
RULES_HEADER_LEN = 42
RULES_MAGIC = b"mathot-rules-v"
RULES_CHECKSUM_PREFIX = b"checksum="
RULES_HEX_LEN = 16

SYM_MAX = 64
SYM_NAME_MAX = 32
ENUM_MAX = 16

FNV_OFFSET = 14695981039346656037
FNV_PRIME = 1099511628211
FNV_MASK = 0xFFFFFFFFFFFFFFFF

CAP_WORLD_READ = "world_read"
CAP_WORLD_WRITE = "world_write"
CAP_AUDIO = "audio"

TRIG_INPUT = 0
TRIG_COLLIDE = 1
TRIG_TIMER = 2
TRIG_VAR_CHANGED = 3

ACT_MOVE = 0
ACT_PLAY_AUDIO = 1
ACT_SWITCH_SCENE = 2
ACT_ADD_SCORE = 3
ACT_COLLECT = 4
ACT_SET_VAR = 5
ACT_IF_VAR_SCENE = 6
ACT_FSM_TRIGGER = 7
ACT_CALL_SCRIPT = 8

COND_NONE = 0
COND_VAR = 1

CMP_EQ = 0
CMP_NE = 1
CMP_LT = 2
CMP_LE = 3
CMP_GT = 4
CMP_GE = 5

VAR_BOOL = 0
VAR_INT64 = 1
VAR_FLOAT = 2
VAR_STRING = 3

CMP_OP_TEXT = {
    CMP_EQ: "==",
    CMP_NE: "!=",
    CMP_LT: "<",
    CMP_LE: "<=",
    CMP_GT: ">",
    CMP_GE: ">=",
}

VAR_TYPE_TAG = {
    VAR_BOOL: "bool",
    VAR_INT64: "int",
    VAR_FLOAT: "float",
    VAR_STRING: "str",
}

ARG_INT = 0
ARG_BOOL = 1
ARG_FIXED = 2
ARG_SOURCE_ID = 3
ARG_TARGET_ID = 4
ARG_SCORE = 5
ARG_DX = 6
ARG_DY = 7
ARG_VAR = 8

ARG_KIND_NAMES = {
    ARG_INT: "int",
    ARG_BOOL: "bool",
    ARG_FIXED: "fixed",
    ARG_SOURCE_ID: "source_id",
    ARG_TARGET_ID: "target_id",
    ARG_SCORE: "score",
    ARG_DX: "dx",
    ARG_DY: "dy",
    ARG_VAR: "var",
}

HOST_SPECS: tuple[tuple[str, tuple[str, ...], str, str, str], ...] = (
    ("rule_add_score", ("int",), "int", CAP_WORLD_WRITE,
     "Add points to the running score."),
    ("rule_get_score", (), "int", CAP_WORLD_READ,
     "Read the running score."),
    ("rule_move", ("int", "fixed", "int", "int"), "int", CAP_WORLD_WRITE,
     "Move a node by speed along the input direction."),
    ("rule_collect", ("int",), "int", CAP_WORLD_WRITE,
     "Remove a node from the scene."),
    ("rule_set_visible", ("int", "bool"), "int", CAP_WORLD_WRITE,
     "Show or hide a node."),
    ("rule_node_x", ("int",), "fixed", CAP_WORLD_READ,
     "Read a node X position."),
    ("rule_node_y", ("int",), "fixed", CAP_WORLD_READ,
     "Read a node Y position."),
    ("rule_set_pos", ("int", "fixed", "fixed"), "int", CAP_WORLD_WRITE,
     "Teleport a node to an absolute position."),
    ("rule_var_get", ("int",), "int", CAP_WORLD_READ,
     "Read a rule variable slot."),
    ("rule_var_set", ("int", "int"), "int", CAP_WORLD_WRITE,
     "Write a rule variable slot."),
    ("rule_play_audio", ("int",), "int", CAP_AUDIO,
     "Play an audio cue."),
    ("rule_switch_scene", ("int",), "int", CAP_WORLD_WRITE,
     "Switch to another scene."),
    ("rule_fsm_trigger", ("int", "int"), "int", CAP_WORLD_WRITE,
     "Trigger an FSM event on a node."),
    ("rule_collide_enter", ("int", "int", "int"), "bool", CAP_WORLD_READ,
     "Report a source/target overlap edge for a rule."),
    ("rule_timer_tick", ("int", "int", "int"), "bool", CAP_WORLD_READ,
     "Report an interval timer tick for a rule."),
    ("rule_call_script", ("int",), "int", CAP_WORLD_WRITE,
     "Invoke the Script 2.0 call bound to a rule."),
)

HOST_NAMES: tuple[str, ...] = tuple(spec[0] for spec in HOST_SPECS)


def fnv1a_64(data: bytes) -> str:
    h = FNV_OFFSET
    for b in data:
        h ^= b
        h = (h * FNV_PRIME) & FNV_MASK
    return f"{h:016x}"


def fnv1a_32(data: bytes) -> int:
    h = 2166136261
    for b in data:
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def _as_bytes(text: str) -> bytes | None:
    try:
        return text.encode("utf-8")
    except UnicodeEncodeError:
        return None


def safe_rel_path(path: str, max_bytes: int = RULES_PAYLOAD_MAX) -> bool:
    if not path or max_bytes <= 0:
        return False
    data = _as_bytes(path)
    if data is None or not data or len(data) + 1 >= max_bytes:
        return False
    if data[0:1] in (b"/", b"\\"):
        return False
    for c in data:
        if c < 32 or c == 127 or c in (0x7C, 0x5C, 0x3A):
            return False
    for seg in data.split(b"/"):
        if not seg or seg == b"..":
            return False
    return True


def validate_script_path(path: str) -> bool:
    """Mirror mt_rules_validate_script_path exactly."""
    if not safe_rel_path(path, RULES_SCRIPT_PATH_MAX):
        return False
    data = _as_bytes(path)
    assert data is not None
    last = data.split(b"/")[-1]
    if last.endswith(b".mt2"):
        ext = 4
    elif last.endswith(b".mtscript"):
        ext = 9
    else:
        return False
    return len(last) > ext


def ident_ok(name: str) -> bool:
    if not name or len(name) > 31:
        return False
    c0 = name[0]
    if not (c0.isascii() and (c0.isalpha() or c0 == "_")):
        return False
    for c in name[1:]:
        if not (c.isascii() and (c.isalnum() or c == "_")):
            return False
    return True


def var_name_ok(name: str) -> bool:
    """Mirror mt_var_name_valid exactly."""
    if not name or len(name) >= VAR_NAME_MAX:
        return False
    c0 = name[0]
    if not (c0.isascii() and (c0.isalpha() or c0 == "_")):
        return False
    for c in name[1:]:
        if not (c.isascii() and (c.isalnum() or c == "_")):
            return False
    return True


def _parse_i64(text: str) -> int:
    if not text:
        raise ValueError("empty integer literal")
    body = text
    neg = False
    if body[0] in "+-":
        neg = body[0] == "-"
        body = body[1:]
    if not body:
        raise ValueError("empty integer literal")
    limit = (INT64_MAX + 1) if neg else INT64_MAX
    mag = 0
    for c in body:
        if c < "0" or c > "9":
            raise ValueError("invalid integer literal")
        d = ord(c) - 48
        if mag > (limit - d) // 10:
            raise ValueError("integer literal overflow")
        mag = mag * 10 + d
    if neg:
        return INT64_MIN if mag == INT64_MAX + 1 else -mag
    return mag


def _parse_fixed(text: str) -> int:
    if not text:
        raise ValueError("empty fixed literal")
    body = text
    neg = False
    if body[0] in "+-":
        neg = body[0] == "-"
        body = body[1:]
    dot = body.find(".")
    if dot < 0:
        raise ValueError("fixed literal requires a decimal point")
    int_part = body[:dot]
    frac_part = body[dot + 1:]
    if not int_part or not frac_part:
        raise ValueError("invalid fixed literal")
    if len(frac_part) > 6:
        raise ValueError("fixed literal exceeds 6 decimals")
    for c in int_part + frac_part:
        if c < "0" or c > "9":
            raise ValueError("invalid fixed literal")
    limit = (INT64_MAX + 1) if neg else INT64_MAX
    mag = 0
    for c in int_part:
        d = ord(c) - 48
        if mag > (limit - d) // 10:
            raise ValueError("fixed literal overflow")
        mag = mag * 10 + d
    if mag > limit // FIXED_SCALE:
        raise ValueError("fixed literal overflow")
    mag *= FIXED_SCALE
    frac = 0
    for c in frac_part:
        frac = frac * 10 + (ord(c) - 48)
    for _ in range(len(frac_part), 6):
        frac *= 10
    if mag > limit - frac:
        raise ValueError("fixed literal overflow")
    mag += frac
    if neg:
        return INT64_MIN if mag == INT64_MAX + 1 else -mag
    return mag


def _parse_u64(text: str) -> int:
    if not text:
        raise ValueError("empty unsigned literal")
    value = 0
    for c in text:
        if c < "0" or c > "9":
            raise ValueError("invalid unsigned literal")
        d = ord(c) - 48
        if value > (0xFFFFFFFFFFFFFFFF - d) // 10:
            raise ValueError("unsigned literal overflow")
        value = value * 10 + d
    return value


def _parse_u32(text: str) -> int:
    value = _parse_u64(text)
    if value > 0xFFFFFFFF:
        raise ValueError("unsigned literal overflow")
    return value


def _parse_float32(text: str) -> float:
    if not text:
        raise ValueError("empty float literal")
    body = text
    neg = False
    if body[0] in "+-":
        neg = body[0] == "-"
        body = body[1:]
    i = 0
    n = len(body)
    start = i
    while i < n and "0" <= body[i] <= "9":
        i += 1
    if i == start:
        raise ValueError("invalid float literal")
    value = 0.0
    for k in range(start, i):
        value = value * 10.0 + float(ord(body[k]) - 48)
    if i < n and body[i] == ".":
        i += 1
        frac_start = i
        while i < n and "0" <= body[i] <= "9":
            i += 1
        if i == frac_start:
            raise ValueError("invalid float literal")
        w = 0.1
        for k in range(frac_start, i):
            value += w * float(ord(body[k]) - 48)
            w *= 0.1
    if i != n:
        raise ValueError("invalid float literal")
    try:
        packed = struct.pack(">f", -(value) if neg else value)
    except (OverflowError, struct.error) as exc:
        raise ValueError("float literal overflow") from exc
    result = struct.unpack(">f", packed)[0]
    if result != result or result in (float("inf"), float("-inf")):
        raise ValueError("float literal overflow")
    return 0.0 if result == 0.0 else result


def _to_float32(value: float) -> float:
    if value != value or value in (float("inf"), float("-inf")):
        raise ValueError("non-finite float")
    try:
        packed = struct.pack(">f", float(value))
    except (OverflowError, struct.error) as exc:
        raise ValueError("float overflow") from exc
    res = struct.unpack(">f", packed)[0]
    if res != res or res in (float("inf"), float("-inf")):
        raise ValueError("non-finite float")
    return 0.0 if res == 0.0 else res


def _float_to_micro(value: float) -> int:
    f32 = _to_float32(value)
    limit = 9.0e18 / FIXED_SCALE
    d = float(f32)
    if d > limit:
        d = limit
    if d < -limit:
        d = -limit
    sd = d * FIXED_SCALE
    sd = sd + 0.5 if sd >= 0.0 else sd - 0.5
    return int(sd)


@dataclass
class RuleCondition:
    kind: int = COND_NONE
    op: int = CMP_EQ
    value_type: int = VAR_INT64
    var_id: int = 0
    int_value: int = 0
    float_value: float = 0.0
    var_name: str = ""
    string_value: str = ""


@dataclass
class ScriptArg:
    kind: int
    value: int = 0
    var_name: str = ""


@dataclass
class ScriptCall:
    script_path: str
    func_name: str
    args: list[ScriptArg] = field(default_factory=list)


@dataclass
class RuleEntry:
    trigger: int
    effect: int
    source_id: int
    target_id: int
    speed: float
    interval_ms: int
    payload: str = ""
    condition: RuleCondition = field(default_factory=RuleCondition)


def condition_valid(cond: RuleCondition) -> bool:
    """Mirror mt_rules_condition_valid exactly."""
    if cond.kind == COND_NONE:
        return True
    if cond.kind != COND_VAR:
        return False
    if not var_name_ok(cond.var_name):
        return False
    if cond.var_id < 0 or cond.var_id > 0xFFFFFFFFFFFFFFFF:
        return False
    if cond.op not in CMP_OP_TEXT or cond.value_type not in VAR_TYPE_TAG:
        return False
    if cond.value_type == VAR_BOOL:
        if cond.op not in (CMP_EQ, CMP_NE):
            return False
        return cond.int_value in (0, 1)
    if cond.value_type == VAR_INT64:
        return INT64_MIN <= cond.int_value <= INT64_MAX
    if cond.value_type == VAR_FLOAT:
        try:
            _to_float32(cond.float_value)
        except ValueError:
            return False
        return True
    if cond.value_type == VAR_STRING:
        if cond.op not in (CMP_EQ, CMP_NE):
            return False
        raw = _as_bytes(cond.string_value)
        if raw is None or len(raw) >= RULES_COND_STR_MAX:
            return False
        for b in raw:
            if b < 32 or b == 127 or b == 0x7C:
                return False
        return True
    return False


def parse_condition(text: str) -> RuleCondition:
    """Mirror mt_rules_parse_condition exactly; raise ValueError on error."""
    raw = _as_bytes(text)
    if raw is None or not raw or len(raw) >= RULES_COND_TEXT_MAX:
        raise ValueError("invalid condition length")
    if text == "always":
        return RuleCondition()
    if not text.startswith("var:"):
        raise ValueError("condition must be 'always' or start with 'var:'")
    sep = text.find(":", 4)
    if sep <= 4 or sep + 1 >= len(text):
        raise ValueError("condition missing ':type<op><literal>'")
    left = text[4:sep]
    hash_at = left.find("#")
    var_id = 0
    if hash_at >= 0:
        var_name = left[:hash_at]
        id_str = left[hash_at + 1:]
        var_id = _parse_u64(id_str)
        if var_id == 0:
            raise ValueError("condition variable id must be >= 1")
    else:
        var_name = left
    if not var_name_ok(var_name):
        raise ValueError(f"invalid condition variable name: {var_name}")
    rhs = text[sep + 1:]
    if rhs.startswith("bool"):
        vtype = VAR_BOOL
        rhs = rhs[4:]
    elif rhs.startswith("int"):
        vtype = VAR_INT64
        rhs = rhs[3:]
    elif rhs.startswith("float"):
        vtype = VAR_FLOAT
        rhs = rhs[5:]
    elif rhs.startswith("str"):
        vtype = VAR_STRING
        rhs = rhs[3:]
    else:
        raise ValueError("unknown condition variable type")
    if rhs.startswith("=="):
        op, lit = CMP_EQ, rhs[2:]
    elif rhs.startswith("!="):
        op, lit = CMP_NE, rhs[2:]
    elif rhs.startswith("<="):
        op, lit = CMP_LE, rhs[2:]
    elif rhs.startswith(">="):
        op, lit = CMP_GE, rhs[2:]
    elif rhs.startswith("<"):
        op, lit = CMP_LT, rhs[1:]
    elif rhs.startswith(">"):
        op, lit = CMP_GT, rhs[1:]
    else:
        raise ValueError("unknown condition comparison operator")
    cond = RuleCondition(kind=COND_VAR, op=op, value_type=vtype,
                         var_id=var_id, var_name=var_name)
    if vtype == VAR_BOOL:
        if op not in (CMP_EQ, CMP_NE):
            raise ValueError("bool condition supports only == and !=")
        if lit == "true":
            cond.int_value = 1
        elif lit == "false":
            cond.int_value = 0
        else:
            raise ValueError("bool condition literal must be true or false")
    elif vtype == VAR_INT64:
        cond.int_value = _parse_i64(lit)
    elif vtype == VAR_FLOAT:
        cond.float_value = _parse_float32(lit)
    else:
        if op not in (CMP_EQ, CMP_NE):
            raise ValueError("str condition supports only == and !=")
        lit_bytes = _as_bytes(lit)
        if lit_bytes is None or len(lit_bytes) >= RULES_COND_STR_MAX:
            raise ValueError("str condition literal too long")
        for b in lit_bytes:
            if b < 32 or b == 127 or b == 0x7C:
                raise ValueError("str condition literal contains invalid char")
        cond.string_value = lit
    if not condition_valid(cond):
        raise ValueError("invalid condition")
    return cond


def format_condition(cond: RuleCondition) -> str:
    """Mirror mt_rules_format_condition exactly."""
    if not condition_valid(cond):
        raise ValueError("invalid condition")
    if cond.kind == COND_NONE:
        return "always"
    tag = VAR_TYPE_TAG[cond.value_type]
    op = CMP_OP_TEXT[cond.op]
    id_part = f"#{cond.var_id}" if cond.var_id != 0 else ""
    if cond.value_type == VAR_BOOL:
        lit = "true" if cond.int_value != 0 else "false"
    elif cond.value_type == VAR_INT64:
        lit = str(cond.int_value)
    elif cond.value_type == VAR_FLOAT:
        lit = _fixed_trim(_to_float32(cond.float_value))
    else:
        lit = cond.string_value
    rendered = f"var:{cond.var_name}{id_part}:{tag}{op}{lit}"
    if len(rendered.encode("utf-8")) >= RULES_COND_TEXT_MAX:
        raise ValueError("formatted condition exceeds limit")
    return rendered


def _parse_arg(token: str) -> ScriptArg:
    if not token:
        raise ValueError("empty script call argument")
    if token == "true":
        return ScriptArg(ARG_BOOL, 1)
    if token == "false":
        return ScriptArg(ARG_BOOL, 0)
    if token == "$source_id":
        return ScriptArg(ARG_SOURCE_ID)
    if token == "$target_id":
        return ScriptArg(ARG_TARGET_ID)
    if token == "$score":
        return ScriptArg(ARG_SCORE)
    if token == "$dx":
        return ScriptArg(ARG_DX)
    if token == "$dy":
        return ScriptArg(ARG_DY)
    if len(token) > 5 and token.startswith("$var:"):
        name = token[5:]
        if not ident_ok(name):
            raise ValueError("invalid rule variable name")
        return ScriptArg(ARG_VAR, 0, name)
    if "." in token:
        return ScriptArg(ARG_FIXED, _parse_fixed(token))
    return ScriptArg(ARG_INT, _parse_i64(token))


def parse_script_call(payload: str) -> ScriptCall:
    """Mirror mt_rules_parse_script_call exactly; raise ValueError on violation."""
    if not payload:
        raise ValueError("empty script call payload")
    if len(payload) > 512:
        raise ValueError("script call payload exceeds 512 bytes")
    for c in payload:
        o = ord(c)
        if o < 32 or o == 127 or c == "|":
            raise ValueError("script call payload contains a control character or '|'")
    hash_at = payload.find("#")
    if hash_at <= 0 or hash_at >= RULES_SCRIPT_PATH_MAX:
        raise ValueError("script call payload requires '<path>#<fn>(...)'")
    path = payload[:hash_at]
    if not validate_script_path(path):
        raise ValueError(f"invalid script path: {path}")
    lparen = payload.find("(", hash_at + 1)
    if lparen < 0 or lparen < hash_at + 2:
        raise ValueError("script call payload requires a function name before '('")
    if payload[-1] != ")" or lparen + 1 > len(payload) - 1:
        raise ValueError("script call payload must end with ')'")
    func_name = payload[hash_at + 1:lparen]
    if not ident_ok(func_name):
        raise ValueError(f"invalid function name: {func_name}")
    call = ScriptCall(path, func_name, [])
    inner = payload[lparen + 1:len(payload) - 1]
    inner = inner.strip(" \t")
    if not inner:
        return call
    for segment in inner.split(","):
        token = segment.strip(" \t")
        if not token:
            raise ValueError("empty script call argument")
        if len(call.args) >= RULE_SCRIPT_ARGS_MAX:
            raise ValueError("too many script call arguments")
        call.args.append(_parse_arg(token))
    return call


def _format_micro(micro: int) -> str:
    neg = micro < 0
    mag = (-(micro + 1)) + 1 if neg else micro
    whole, frac = divmod(mag, FIXED_SCALE)
    digits = f"{frac:06d}"
    digits = digits.rstrip("0")
    if not digits:
        digits = "0"
    return f"{'-' if neg else ''}{whole}.{digits}"


def _format_arg(arg: ScriptArg) -> str:
    if arg.kind == ARG_INT:
        return str(arg.value)
    if arg.kind == ARG_BOOL:
        return "true" if arg.value else "false"
    if arg.kind == ARG_FIXED:
        return _format_micro(arg.value)
    if arg.kind == ARG_SOURCE_ID:
        return "$source_id"
    if arg.kind == ARG_TARGET_ID:
        return "$target_id"
    if arg.kind == ARG_SCORE:
        return "$score"
    if arg.kind == ARG_DX:
        return "$dx"
    if arg.kind == ARG_DY:
        return "$dy"
    if arg.kind == ARG_VAR:
        if not ident_ok(arg.var_name):
            raise ValueError("invalid rule variable name")
        return f"$var:{arg.var_name}"
    raise ValueError("unknown script call argument kind")


def format_script_call(call: ScriptCall) -> str:
    """Mirror mt_rules_format_script_call exactly."""
    if not validate_script_path(call.script_path):
        raise ValueError(f"invalid script path: {call.script_path}")
    if len(call.args) > RULE_SCRIPT_ARGS_MAX:
        raise ValueError("too many script call arguments")
    if not ident_ok(call.func_name):
        raise ValueError(f"invalid function name: {call.func_name}")
    rendered = ", ".join(_format_arg(a) for a in call.args)
    return f"{call.script_path}#{call.func_name}({rendered})"


@dataclass
class _VarAssign:
    name: str
    op: int
    rhs: int


@dataclass
class _VarScene:
    name: str
    op: str
    cmp_op: int
    rhs: int
    scene: str


def _parse_var_assign(payload: str) -> _VarAssign | None:
    eq = payload.find("=")
    if eq < 0:
        return None
    op = 0
    nlen = eq
    if eq > 0 and payload[eq - 1] == "+":
        op = 1
        nlen = eq - 1
    elif eq > 0 and payload[eq - 1] == "-":
        op = 2
        nlen = eq - 1
    if nlen == 0 or nlen >= 32:
        return None
    name = payload[:nlen]
    if not ident_ok(name):
        return None
    try:
        rhs = _parse_i64(payload[eq + 1:])
    except ValueError:
        return None
    return _VarAssign(name, op, rhs)


def _parse_var_scene(payload: str) -> _VarScene | None:
    colon = payload.find(":")
    if colon < 0 or colon + 1 >= len(payload):
        return None
    op_pos = 0
    op_len = 0
    cmp_op = CMP_EQ
    for i in range(colon):
        if i + 1 < colon and payload[i:i + 2] == ">=":
            op_pos, op_len, cmp_op = i, 2, CMP_GE
            break
        if i + 1 < colon and payload[i:i + 2] == "<=":
            op_pos, op_len, cmp_op = i, 2, CMP_LE
            break
        if i + 1 < colon and payload[i:i + 2] == "==":
            op_pos, op_len, cmp_op = i, 2, CMP_EQ
            break
        if payload[i] == ">":
            op_pos, op_len, cmp_op = i, 1, CMP_GT
            break
        if payload[i] == "<":
            op_pos, op_len, cmp_op = i, 1, CMP_LT
            break
    if op_len == 0 or op_pos == 0 or op_pos >= 32:
        return None
    name = payload[:op_pos]
    if not ident_ok(name):
        return None
    op = payload[op_pos:op_pos + op_len]
    try:
        rhs = _parse_i64(payload[op_pos + op_len:colon])
    except ValueError:
        return None
    scene = payload[colon + 1:]
    if not safe_rel_path(scene, RULES_SCRIPT_PATH_MAX):
        return None
    return _VarScene(name, op, cmp_op, rhs, scene)


def validate_rule_entry(rule: RuleEntry, version: int = 3) -> None:
    """Mirror rb_rule_valid_for_version / mt_rules_validate_entry exactly."""
    trig_max = TRIG_VAR_CHANGED if version >= 3 else TRIG_TIMER
    eff_max = ACT_CALL_SCRIPT if version >= 2 else ACT_FSM_TRIGGER
    if rule.trigger < TRIG_INPUT or rule.trigger > trig_max:
        raise ValueError("rule trigger out of range")
    if rule.effect < ACT_MOVE or rule.effect > eff_max:
        raise ValueError("rule effect out of range")
    _to_float32(rule.speed)
    if not condition_valid(rule.condition):
        raise ValueError("invalid rule condition")
    if version < 3 and rule.condition.kind != COND_NONE:
        raise ValueError("rule condition requires mathot-rules-v3")
    if rule.trigger == TRIG_VAR_CHANGED and rule.condition.kind != COND_VAR:
        raise ValueError("VAR_CHANGED trigger requires a variable condition")
    if rule.effect == ACT_IF_VAR_SCENE and rule.condition.kind != COND_NONE:
        raise ValueError("IF_VAR_SCENE cannot combine with a v3 condition")
    payload_bytes = _as_bytes(rule.payload)
    if payload_bytes is None or len(payload_bytes) >= RULES_PAYLOAD_MAX:
        raise ValueError("rule payload invalid or exceeds 255 bytes")
    for b in payload_bytes:
        if b < 32 or b == 127 or b == 0x7C:
            raise ValueError("rule payload contains control char or '|'")
    if rule.effect == ACT_CALL_SCRIPT:
        parse_script_call(rule.payload)
    elif rule.effect in (ACT_PLAY_AUDIO, ACT_SWITCH_SCENE) and rule.payload:
        if not safe_rel_path(rule.payload, RULES_PAYLOAD_MAX):
            raise ValueError(f"unsafe rule path payload: {rule.payload}")
    elif rule.effect == ACT_SET_VAR:
        if _parse_var_assign(rule.payload) is None:
            raise ValueError(f"invalid SET_VAR payload: {rule.payload}")
    elif rule.effect == ACT_IF_VAR_SCENE:
        if _parse_var_scene(rule.payload) is None:
            raise ValueError(f"invalid IF_VAR_SCENE payload: {rule.payload}")


def upgrade_rules_v3(rules: list[RuleEntry]) -> list[RuleEntry]:
    """Mirror mt_rules_upgrade_v3 exactly (in-memory conversion)."""
    if len(rules) > RULES_MAX:
        raise ValueError("rules document exceeds 64 entries")
    upgraded: list[RuleEntry] = []
    for r in rules:
        validate_rule_entry(r, 3)
        cond = RuleCondition(
            kind=r.condition.kind,
            op=r.condition.op,
            value_type=r.condition.value_type,
            var_id=r.condition.var_id,
            int_value=r.condition.int_value,
            float_value=r.condition.float_value,
            var_name=r.condition.var_name,
            string_value=r.condition.string_value,
        )
        entry = RuleEntry(
            trigger=r.trigger,
            effect=r.effect,
            source_id=r.source_id,
            target_id=r.target_id,
            speed=r.speed,
            interval_ms=r.interval_ms,
            payload=r.payload,
            condition=cond,
        )
        if entry.effect == ACT_IF_VAR_SCENE:
            vs = _parse_var_scene(entry.payload)
            if vs is None:
                raise ValueError(f"invalid IF_VAR_SCENE payload: {entry.payload}")
            entry.effect = ACT_SWITCH_SCENE
            entry.condition = RuleCondition(
                kind=COND_VAR,
                op=vs.cmp_op,
                value_type=VAR_INT64,
                int_value=vs.rhs,
                var_name=vs.name,
            )
            entry.payload = vs.scene
        validate_rule_entry(entry, 3)
        upgraded.append(entry)
    return upgraded


def _parse_rule_line(line: bytes, version: int) -> RuleEntry:
    if not line or len(line) >= RULE_LINE_MAX:
        raise ValueError("invalid rule line length")
    fields = line.split(b"|")
    if version >= 3:
        if len(fields) != 9:
            raise ValueError("v3 rule line requires 9 pipe fields")
    else:
        if len(fields) not in (7, 8):
            raise ValueError("rule line requires 7 or 8 pipe fields")
    if fields[0] != b"rule":
        raise ValueError("rule line must start with 'rule|'")
    try:
        trigger = _parse_i64(fields[1].decode("ascii"))
        effect = _parse_i64(fields[2].decode("ascii"))
    except (UnicodeDecodeError, ValueError) as exc:
        raise ValueError("invalid rule trigger or effect") from exc
    trig_max = 3 if version >= 3 else 2
    if trigger < 0 or trigger > trig_max:
        raise ValueError("rule trigger out of range")
    effect_max = 8 if version >= 2 else 7
    if effect < 0 or effect > effect_max:
        raise ValueError("rule effect out of range")
    try:
        source = _parse_u64(fields[3].decode("ascii"))
        target = _parse_u64(fields[4].decode("ascii"))
        speed = _parse_float32(fields[5].decode("ascii"))
        interval = _parse_u32(fields[6].decode("ascii"))
    except (UnicodeDecodeError, ValueError) as exc:
        raise ValueError("invalid rule numeric field") from exc

    cond = RuleCondition()
    if version >= 3:
        try:
            cond_text = fields[7].decode("utf-8")
        except UnicodeDecodeError as exc:
            raise ValueError("rule condition is not valid UTF-8") from exc
        cond = parse_condition(cond_text)
        payload_bytes = fields[8]
    else:
        payload_bytes = fields[7] if len(fields) == 8 else b""

    if len(payload_bytes) >= RULES_PAYLOAD_MAX:
        raise ValueError("rule payload exceeds 255 bytes")
    try:
        payload = payload_bytes.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise ValueError("rule payload is not valid UTF-8") from exc
    entry = RuleEntry(int(trigger), int(effect), source, target, speed,
                      int(interval), payload, cond)
    validate_rule_entry(entry, version)
    return entry


def parse_rules_bytes(raw: bytes) -> tuple[int, list[RuleEntry]]:
    """Mirror mt_rules_parse_text; return (version, rules)."""
    if not raw:
        raise ValueError("empty rules document")
    if b"\x00" in raw:
        raise ValueError("rules document contains a NUL byte")
    if len(raw) < RULES_HEADER_LEN:
        raise ValueError("rules document is shorter than the header")
    if not raw.startswith(RULES_MAGIC):
        raise ValueError("invalid rules header")
    version_byte = raw[len(RULES_MAGIC):len(RULES_MAGIC) + 1]
    if version_byte == b"1":
        version = 1
    elif version_byte == b"2":
        version = 2
    elif version_byte == b"3":
        version = 3
    else:
        raise ValueError("unsupported rules version")
    if raw[len(RULES_MAGIC) + 1:len(RULES_MAGIC) + 2] != b"\n":
        raise ValueError("invalid rules header terminator")
    sum_at = len(RULES_MAGIC) + 2
    if raw[sum_at:sum_at + len(RULES_CHECKSUM_PREFIX)] != RULES_CHECKSUM_PREFIX:
        raise ValueError("missing rules checksum line")
    hex_at = sum_at + len(RULES_CHECKSUM_PREFIX)
    hex_bytes = raw[hex_at:hex_at + RULES_HEX_LEN]
    if len(hex_bytes) != RULES_HEX_LEN:
        raise ValueError("truncated rules checksum")
    try:
        expected = int(hex_bytes.decode("ascii"), 16)
    except (UnicodeDecodeError, ValueError) as exc:
        raise ValueError("invalid rules checksum format") from exc
    if raw[hex_at + RULES_HEX_LEN:hex_at + RULES_HEX_LEN + 1] != b"\n":
        raise ValueError("invalid rules checksum terminator")
    body = raw[RULES_HEADER_LEN:]
    if fnv1a_64(body) != f"{expected:016x}":
        raise ValueError("rules checksum mismatch")
    if body and not body.endswith(b"\n"):
        raise ValueError("rules body is missing a trailing newline")
    rules: list[RuleEntry] = []
    pos = 0
    while pos < len(body):
        end = body.find(b"\n", pos)
        if end < 0:
            raise ValueError("rules body line is not newline terminated")
        if len(rules) >= RULES_MAX:
            raise ValueError("rules document exceeds 64 entries")
        rules.append(_parse_rule_line(body[pos:end], version))
        pos = end + 1
    return version, rules


def _rules_need_v3(rules: list[RuleEntry]) -> bool:
    return any(
        r.condition.kind != COND_NONE or r.trigger >= TRIG_VAR_CHANGED
        for r in rules
    )


def format_rules_bytes(rules: list[RuleEntry], force_v2: bool = False,
                       force_v3: bool = False) -> tuple[int, bytes]:
    """Mirror mt_rules_format_text; return (version, document bytes)."""
    if len(rules) > RULES_MAX:
        raise ValueError("rules document exceeds 64 entries")
    version = 1
    for rule in rules:
        if rule.effect == ACT_CALL_SCRIPT and version < 2:
            version = 2
    if force_v2 and version < 2:
        version = 2
    if force_v3 or _rules_need_v3(rules):
        version = 3
    for rule in rules:
        validate_rule_entry(rule, version)
    lines = []
    for rule in rules:
        speed = _format_fixed(_to_float32(rule.speed), 4)
        if version >= 3:
            cond_text = format_condition(rule.condition)
            lines.append(
                f"rule|{rule.trigger}|{rule.effect}|{rule.source_id}|"
                f"{rule.target_id}|{speed}|{rule.interval_ms}|{cond_text}|"
                f"{rule.payload}\n"
            )
        else:
            lines.append(
                f"rule|{rule.trigger}|{rule.effect}|{rule.source_id}|"
                f"{rule.target_id}|{speed}|{rule.interval_ms}|{rule.payload}\n"
            )
    body = "".join(lines).encode("utf-8")
    tag = (b"mathot-rules-v3\n" if version >= 3
           else b"mathot-rules-v2\n" if version >= 2
           else b"mathot-rules-v1\n")
    return version, tag + b"checksum=" + fnv1a_64(body).encode("ascii") + b"\n" + body


def _format_fixed(value: float, digits: int) -> str:
    scale = 10 ** digits
    limit = 9.0e18 / scale
    d = float(value)
    if d > limit:
        d = limit
    if d < -limit:
        d = -limit
    scaled = d * scale
    scaled = scaled + 0.5 if scaled >= 0.0 else scaled - 0.5
    total = int(scaled)
    neg = total < 0
    mag = (-(total + 1)) + 1 if neg else total
    whole, frac = divmod(mag, scale)
    return f"{'-' if neg else ''}{whole}.{frac:0{digits}d}"


def _sanitize_upper(src: str) -> str:
    out: list[str] = []
    for c in src:
        if "a" <= c <= "z":
            out.append(c.upper())
        elif ("A" <= c <= "Z") or ("0" <= c <= "9") or c == "_":
            out.append(c)
        else:
            out.append("_")
        if len(out) >= SYM_NAME_MAX - 1:
            break
    if not out:
        return "X"
    name = "".join(out)
    if "0" <= name[0] <= "9":
        if len(name) + 2 > SYM_NAME_MAX:
            name = name[:-1]
        name = "_" + name
    return name


class _SymTab:
    def __init__(self, tag: str) -> None:
        self.tag = tag
        self.items: list[str] = []

    def intern(self, raw: str) -> int:
        if not raw:
            return SYM_MAX
        base = _sanitize_upper(self.tag + raw)
        for i, name in enumerate(self.items):
            if name == base:
                return i
        if len(self.items) >= SYM_MAX:
            return SYM_MAX
        candidate = base
        attempt = 2
        while candidate in self.items:
            suffix = f"_{attempt}"
            keep = len(base)
            if keep + len(suffix) + 1 > SYM_NAME_MAX:
                keep = SYM_NAME_MAX - len(suffix) - 1
            candidate = base[:keep] + suffix
            attempt += 1
            if attempt > 9999:
                return SYM_MAX
        self.items.append(candidate)
        return len(self.items) - 1


def _emit_enum(tab: _SymTab, enum_name: str) -> str:
    if not tab.items or len(tab.items) > ENUM_MAX:
        return ""
    members = ", ".join(f"{name} = {i}" for i, name in enumerate(tab.items))
    return f"enum {enum_name} {{ {members} }};\n"


def _emit_sym_ref(tab: _SymTab, idx: int, enum_name: str) -> str:
    if idx >= len(tab.items):
        return "0"
    if len(tab.items) <= ENUM_MAX:
        return f"{enum_name}.{tab.items[idx]}"
    return str(idx)


def _fixed_trim(value: float) -> str:
    text = _format_fixed(value, 6)
    n = len(text)
    while n > 2 and text[n - 1] == "0" and text[n - 2] != ".":
        n -= 1
    return text[:n]


def _emit_i64_rhs(v: int) -> str:
    return f"({v})" if v < 0 else str(v)


def _emit_cond_expr(cond: RuleCondition, vars_tab: _SymTab, var_idx: int) -> str:
    ref = _emit_sym_ref(vars_tab, var_idx, "RuleVar")
    op = CMP_OP_TEXT[cond.op]
    if cond.value_type == VAR_BOOL:
        rhs = "1" if cond.int_value != 0 else "0"
    elif cond.value_type == VAR_INT64:
        rhs = _emit_i64_rhs(cond.int_value)
    elif cond.value_type == VAR_FLOAT:
        rhs = _emit_i64_rhs(_float_to_micro(cond.float_value))
    else:
        rhs = str(fnv1a_32(cond.string_value.encode("utf-8")))
    return f"rule_var_get({ref}) {op} {rhs}"


def _emit_action(rule: RuleEntry, idx: int, vars_tab: _SymTab, audios: _SymTab,
                 scenes: _SymTab, fsms: _SymTab, syms: dict, pad: str) -> str:
    effect = rule.effect
    if effect == ACT_MOVE:
        speed = rule.speed if rule.speed > 0.0 else 3.0
        return (
            f"{pad}rule_move({rule.source_id}, {_fixed_trim(speed)}, dx, dy);\n"
            f"{pad}fired = fired + 1;\n"
        )
    if effect == ACT_PLAY_AUDIO:
        ref = _emit_sym_ref(audios, syms["audio"][idx], "RuleAudio")
        return f"{pad}rule_play_audio({ref});\n{pad}fired = fired + 1;\n"
    if effect == ACT_SWITCH_SCENE:
        ref = _emit_sym_ref(scenes, syms["scene"][idx], "RuleScene")
        return f"{pad}rule_switch_scene({ref});\n{pad}return fired + 1;\n"
    if effect == ACT_ADD_SCORE:
        return f"{pad}rule_add_score(10);\n{pad}fired = fired + 1;\n"
    if effect == ACT_COLLECT:
        return f"{pad}rule_collect({rule.target_id});\n{pad}fired = fired + 1;\n"
    if effect == ACT_SET_VAR:
        va = _parse_var_assign(rule.payload)
        if va is None:
            return f"{pad}// invalid SET_VAR payload\n"
        ref = _emit_sym_ref(vars_tab, syms["var"][idx], "RuleVar")
        if va.op == 0:
            value = str(va.rhs)
        else:
            sign = " + " if va.op == 1 else " - "
            value = f"rule_var_get({ref}){sign}{_emit_i64_rhs(va.rhs)}"
        return f"{pad}rule_var_set({ref}, {value});\n{pad}fired = fired + 1;\n"
    if effect == ACT_IF_VAR_SCENE:
        vs = _parse_var_scene(rule.payload)
        if vs is None:
            return f"{pad}// invalid IF_VAR_SCENE payload\n"
        var_ref = _emit_sym_ref(vars_tab, syms["var"][idx], "RuleVar")
        scene_ref = _emit_sym_ref(scenes, syms["scene"][idx], "RuleScene")
        rhs = _emit_i64_rhs(vs.rhs)
        return (
            f"{pad}if (rule_var_get({var_ref}) {vs.op} {rhs}) {{\n"
            f"{pad}  rule_switch_scene({scene_ref});\n"
            f"{pad}  return fired + 1;\n"
            f"{pad}}}\n"
        )
    if effect == ACT_FSM_TRIGGER:
        ref = _emit_sym_ref(fsms, syms["fsm"][idx], "RuleFsm")
        return (
            f"{pad}rule_fsm_trigger({rule.source_id}, {ref});\n"
            f"{pad}fired = fired + 1;\n"
        )
    if effect == ACT_CALL_SCRIPT:
        return f"{pad}rule_call_script({idx});\n{pad}fired = fired + 1;\n"
    return ""


def _emit_guarded_action(rule: RuleEntry, idx: int, vars_tab: _SymTab,
                         audios: _SymTab, scenes: _SymTab, fsms: _SymTab,
                         syms: dict) -> str:
    if rule.condition.kind == COND_VAR:
        expr = _emit_cond_expr(rule.condition, vars_tab, syms["cond_var"][idx])
        body = _emit_action(rule, idx, vars_tab, audios, scenes, fsms, syms,
                            "      ")
        return f"    if ({expr}) {{\n{body}    }}\n"
    return _emit_action(rule, idx, vars_tab, audios, scenes, fsms, syms, "    ")


def _emit_rule(rule: RuleEntry, idx: int, vars_tab: _SymTab, audios: _SymTab,
               scenes: _SymTab, fsms: _SymTab, syms: dict) -> str:
    if rule.trigger == TRIG_INPUT:
        if rule.condition.kind == COND_NONE:
            if rule.effect == ACT_MOVE:
                speed = rule.speed if rule.speed > 0.0 else 3.0
                return (
                    f"  if (dx != 0 || dy != 0) {{ rule_move({rule.source_id}, "
                    f"{_fixed_trim(speed)}, dx, dy); fired = fired + 1; }}\n"
                )
            if rule.effect == ACT_CALL_SCRIPT:
                return (
                    f"  // {rule.payload}\n"
                    f"  if (dx != 0 || dy != 0) {{ rule_call_script({idx}); "
                    f"fired = fired + 1; }}\n"
                )
            return "  // input trigger has no effect for this action\n"
        prefix = f"  // {rule.payload}\n" if rule.effect == ACT_CALL_SCRIPT else ""
        inner = _emit_guarded_action(rule, idx, vars_tab, audios, scenes, fsms,
                                     syms)
        return f"{prefix}  if (dx != 0 || dy != 0) {{\n{inner}  }}\n"
    if rule.trigger == TRIG_COLLIDE:
        head = (
            f"  if (rule_collide_enter({idx}, {rule.source_id}, "
            f"{rule.target_id})) {{\n"
        )
        return head + _emit_guarded_action(rule, idx, vars_tab, audios, scenes,
                                           fsms, syms) + "  }\n"
    if rule.trigger == TRIG_TIMER:
        if rule.interval_ms == 0:
            return "  // skipped (interval_ms == 0)\n"
        head = (
            f"  if (rule_timer_tick({idx}, {rule.interval_ms}, dt_ms)) {{\n"
        )
        return head + _emit_guarded_action(rule, idx, vars_tab, audios, scenes,
                                           fsms, syms) + "  }\n"
    if rule.trigger == TRIG_VAR_CHANGED:
        expr = _emit_cond_expr(rule.condition, vars_tab, syms["cond_var"][idx])
        body = _emit_action(rule, idx, vars_tab, audios, scenes, fsms, syms,
                            "    ")
        return f"  if ({expr}) {{\n{body}  }}\n"
    return ""


def export_rules_to_script2(rules: list[RuleEntry],
                            scene_nodes: dict[int, str] | None = None) -> str:
    """Mirror mt_rules_export_script2 exactly."""
    if len(rules) > RULES_MAX:
        raise ValueError("rules document exceeds 64 entries")
    has_v3 = _rules_need_v3(rules)
    valid_ver = 3 if has_v3 else 2
    for rule in rules:
        validate_rule_entry(rule, valid_ver)

    vars_tab = _SymTab("VAR_")
    audios = _SymTab("AUDIO_")
    scenes = _SymTab("SCENE_")
    fsms = _SymTab("FSM_")
    syms = {
        "cond_var": [SYM_MAX] * len(rules),
        "var": [SYM_MAX] * len(rules),
        "scene": [SYM_MAX] * len(rules),
        "audio": [SYM_MAX] * len(rules),
        "fsm": [SYM_MAX] * len(rules),
    }
    for i, rule in enumerate(rules):
        if rule.condition.kind == COND_VAR:
            syms["cond_var"][i] = vars_tab.intern(rule.condition.var_name)
        if rule.effect == ACT_PLAY_AUDIO:
            syms["audio"][i] = audios.intern(rule.payload)
        elif rule.effect == ACT_SWITCH_SCENE:
            syms["scene"][i] = scenes.intern(rule.payload)
        elif rule.effect == ACT_SET_VAR:
            va = _parse_var_assign(rule.payload)
            if va is not None:
                syms["var"][i] = vars_tab.intern(va.name)
        elif rule.effect == ACT_IF_VAR_SCENE:
            vs = _parse_var_scene(rule.payload)
            if vs is not None:
                syms["var"][i] = vars_tab.intern(vs.name)
                syms["scene"][i] = scenes.intern(vs.scene)
        elif rule.effect == ACT_FSM_TRIGGER:
            syms["fsm"][i] = fsms.intern(rule.payload)
        elif rule.effect == ACT_CALL_SCRIPT:
            call = parse_script_call(rule.payload)
            for arg in call.args:
                if arg.kind == ARG_VAR:
                    syms["var"][i] = vars_tab.intern(arg.var_name)

    out: list[str] = []
    out.append(
        "// Generated from Mathot visual rules (mathot-rules-v3)\n"
        if has_v3
        else "// Generated from Mathot visual rules (mathot-rules-v2)\n"
    )
    out.append(_emit_enum(vars_tab, "RuleVar"))
    out.append(_emit_enum(audios, "RuleAudio"))
    out.append(_emit_enum(scenes, "RuleScene"))
    out.append(_emit_enum(fsms, "RuleFsm"))
    out.append("\nfn rules_step(dx: int, dy: int, dt_ms: int) -> int {\n")
    if not rules:
        out.append("  return 0;\n")
    else:
        out.append("  let fired: int = 0;\n")
        for i, rule in enumerate(rules):
            out.append(f"  // Rule {i + 1}")
            if scene_nodes:
                name = scene_nodes.get(rule.source_id)
                if name:
                    out.append(f" - {name}")
            out.append("\n")
            out.append(_emit_rule(rule, i, vars_tab, audios, scenes, fsms, syms))
        out.append("  return fired;\n")
    out.append("}\n")
    return "".join(out)


def parse_scene_node_names(raw: bytes) -> dict[int, str]:
    """Extract node id -> name from a mathot-scene-v1 document."""
    if b"\x00" in raw:
        raise ValueError("scene document contains a NUL byte")
    header = b"mathot-scene-v1\nchecksum="
    if not raw.startswith(header) or len(raw) < len(header) + 17:
        raise ValueError("invalid scene header")
    hex_bytes = raw[len(header):len(header) + 16]
    if raw[len(header) + 16:len(header) + 17] != b"\n":
        raise ValueError("invalid scene checksum line")
    try:
        expected = int(hex_bytes.decode("ascii"), 16)
    except (UnicodeDecodeError, ValueError) as exc:
        raise ValueError("invalid scene checksum format") from exc
    body = raw[len(header) + 17:]
    if fnv1a_64(body) != f"{expected:016x}":
        raise ValueError("scene checksum mismatch")
    names: dict[int, str] = {}
    for line in body.split(b"\n"):
        if not line:
            continue
        fields = line.split(b"|")
        if len(fields) != 10:
            raise ValueError("invalid scene node line")
        try:
            node_id = _parse_u64(fields[0].decode("ascii"))
        except (UnicodeDecodeError, ValueError) as exc:
            raise ValueError("invalid scene node id") from exc
        try:
            names[node_id] = fields[8].decode("utf-8")
        except UnicodeDecodeError as exc:
            raise ValueError("scene node name is not valid UTF-8") from exc
    return names


UNSAFE_PREFIXES = ("dev", "proc", "sys")


def _reject_unsafe_target(target: Path) -> None:
    if target.is_symlink():
        raise ValueError(f"refusing to write through a symlink: {target}")
    parent = target.parent
    if parent.is_symlink():
        raise ValueError(f"refusing to write into a symlinked directory: {parent}")
    resolved = parent.resolve()
    parts = resolved.parts
    if len(parts) >= 2 and parts[0] == "/" and parts[1] in UNSAFE_PREFIXES:
        raise ValueError(f"refusing to write into /{parts[1]}: {target}")
    if target.exists() and not target.is_file():
        raise ValueError(f"refusing to replace a non-regular file: {target}")


def write_atomic(path: str | Path, data: bytes) -> None:
    """Write bytes to a sibling temp file, fsync, then atomically replace."""
    target = Path(path)
    _reject_unsafe_target(target)
    parent = target.parent
    if not parent.is_dir():
        raise ValueError(f"output directory does not exist: {parent}")
    tmp = parent / f".{target.name}.tmp{os.getpid()}"
    fd = -1
    try:
        fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o644)
        with os.fdopen(fd, "wb") as fp:
            fd = -1
            fp.write(data)
            fp.flush()
            os.fsync(fp.fileno())
        os.replace(tmp, target)
    except BaseException:
        if fd >= 0:
            os.close(fd)
        try:
            tmp.unlink()
        except OSError:
            pass
        raise


UI_KIND_COUNT = 5
UI_ANCHOR_COUNT = 5
UI_KIND_PROGRESS = 3
UI_KIND_IMAGE = 4
HUD_BIND_MAX = 64
HUD_TEXT_MAX = 128
HUD_STR_ARG_MAX = 64


@dataclass
class UiWidget:
    widget_id: int
    parent_id: int
    kind: int
    anchor: int
    x: float
    y: float
    w: float
    h: float
    value: float
    max_value: float
    bg_hex: int
    fg_hex: int
    visible: bool
    focusable: bool
    name: str
    action: str
    text: str


@dataclass
class HudBinding:
    widget_id: int
    kind: str
    var_id: int
    var_name: str
    owner_node_id: int
    detail: str


def _hud_text_safe(text: str, max_bytes: int) -> bool:
    data = _as_bytes(text)
    if data is None or len(data) >= max_bytes:
        return False
    return all(32 <= b < 127 and b != 0x7C for b in data)


def parse_hud_binding_line(line: str) -> HudBinding:
    """Mirror mt_hud_parse_binding (src/editor/hud_bind.c)."""
    if not line.startswith("bind="):
        raise ValueError("binding line must start with 'bind='")
    parts = line[5:].split("|")
    if len(parts) < 6:
        raise ValueError("truncated HUD binding line")
    wid = _parse_u32(parts[0])
    if wid == 0:
        raise ValueError("HUD binding widget_id must be > 0")
    kind = parts[1]
    if kind not in ("text", "bar", "visible"):
        raise ValueError(f"invalid HUD binding kind: {kind}")
    var_id = _parse_u64(parts[2])
    var_name = parts[3]
    if var_id == 0:
        if not var_name_ok(var_name):
            raise ValueError(f"invalid HUD binding variable name: {var_name}")
    elif var_name and not var_name_ok(var_name):
        raise ValueError(f"invalid HUD binding variable name: {var_name}")
    owner_id = _parse_u64(parts[4])
    if kind == "text":
        if len(parts) != 6 or not _hud_text_safe(parts[5], HUD_TEXT_MAX):
            raise ValueError("invalid HUD text binding")
        return HudBinding(wid, kind, var_id, var_name, owner_id, parts[5])
    if kind == "bar":
        if len(parts) != 7:
            raise ValueError("invalid HUD bar binding field count")
        lo = _parse_float32(parts[5])
        hi = _parse_float32(parts[6])
        if not (math.isfinite(lo) and math.isfinite(hi) and hi - lo > 0.0):
            raise ValueError("invalid HUD bar range")
        return HudBinding(wid, kind, var_id, var_name, owner_id,
                          f"{parts[5]}|{parts[6]}")
    mode = parts[5]
    if mode == "bool":
        if len(parts) != 7 or parts[6] not in ("0", "1"):
            raise ValueError("invalid HUD bool visibility binding")
        return HudBinding(wid, kind, var_id, var_name, owner_id,
                          f"bool|{parts[6]}")
    if mode == "cmp":
        if len(parts) != 9:
            raise ValueError("invalid HUD compare visibility binding")
        vtype, op, lit = parts[6], parts[7], parts[8]
        if vtype not in ("bool", "int64", "float", "string"):
            raise ValueError("invalid HUD compare variable type")
        if op not in ("==", "!=", "<", "<=", ">", ">="):
            raise ValueError("invalid HUD compare operator")
        if vtype == "bool":
            if op not in ("==", "!=") or lit not in ("true", "false"):
                raise ValueError("invalid HUD bool compare literal")
        elif vtype == "int64":
            _parse_i64(lit)
        elif vtype == "float":
            _parse_float32(lit)
        else:
            if op not in ("==", "!=") or not _hud_text_safe(lit, HUD_STR_ARG_MAX):
                raise ValueError("invalid HUD string compare literal")
        return HudBinding(wid, kind, var_id, var_name, owner_id,
                          f"cmp|{vtype}|{op}|{lit}")
    raise ValueError(f"invalid HUD visibility mode: {mode}")


def parse_ui_bytes(raw: bytes) -> tuple[int, list[UiWidget], list[HudBinding]]:
    """Mirror studio_game_ui_load + in-memory v1->v2 binding upgrade."""
    if not raw or len(raw) > 1024 * 1024:
        raise ValueError("empty or oversized UI document")
    if b"\x00" in raw:
        raise ValueError("UI document contains a NUL byte")
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise ValueError("UI document is not valid UTF-8") from exc
    raw_lines = text.split("\n")
    if raw_lines and raw_lines[-1] == "":
        raw_lines = raw_lines[:-1]
    if not raw_lines:
        raise ValueError("empty UI document")
    if len(raw_lines[0].encode("utf-8")) >= 511:
        raise ValueError("UI header line exceeds 510 bytes")
    hdr = raw_lines[0].strip(" \t\r")
    if hdr == "mathot-ui-v1":
        file_ver = 1
    elif hdr == "mathot-ui-v2":
        file_ver = 2
    else:
        raise ValueError(f"unsupported UI header: {hdr}")

    widgets: list[UiWidget] = []
    widget_ids: set[int] = set()
    bindings: dict[tuple[int, str], HudBinding] = {}
    has_count = False
    declared_count = 0

    for line in raw_lines[1:]:
        if len(line.encode("utf-8")) >= 511:
            raise ValueError("UI line exceeds 510 bytes")
        clean = line.rstrip("\r")
        if not clean or clean.startswith("#"):
            continue
        if clean.startswith("count="):
            if has_count:
                raise ValueError("duplicate count= line in UI document")
            cnt = _parse_i64(clean[6:].strip(" \t"))
            if cnt < 0 or cnt > 4096:
                raise ValueError("UI count out of range")
            has_count = True
            declared_count = cnt
            continue
        if clean.startswith("locale="):
            loc = clean[7:]
            if not loc or "|" in loc or len(loc.encode("utf-8")) >= 16:
                raise ValueError("invalid UI locale")
            continue
        if clean.startswith("text_scale="):
            ts = _parse_float32(clean[11:].strip(" \t"))
            if ts < 0.75 or ts > 2.0:
                raise ValueError("UI text_scale out of range")
            continue
        if clean.startswith("loc="):
            parts = clean[4:].split("|")
            if len(parts) != 3 or not parts[0] or not parts[1]:
                raise ValueError("invalid UI loc= entry")
            continue
        if clean.startswith("widget="):
            parts = clean[7:].split("|")
            if len(parts) != 17:
                raise ValueError("UI widget line requires 17 fields")
            wid = _parse_u32(parts[0].strip(" \t"))
            if wid == 0 or wid in widget_ids:
                raise ValueError(f"invalid or duplicate UI widget id: {wid}")
            parent_id = _parse_u32(parts[1].strip(" \t"))
            kind = _parse_i64(parts[2].strip(" \t"))
            anchor = _parse_i64(parts[3].strip(" \t"))
            wx = _parse_float32(parts[4].strip(" \t"))
            wy = _parse_float32(parts[5].strip(" \t"))
            ww = _parse_float32(parts[6].strip(" \t"))
            wh = _parse_float32(parts[7].strip(" \t"))
            val = _parse_float32(parts[8].strip(" \t"))
            max_v = _parse_float32(parts[9].strip(" \t"))
            bg_s, fg_s = parts[10].strip(" \t"), parts[11].strip(" \t")
            if not bg_s or not fg_s:
                raise ValueError("invalid UI color hex")
            bg = int(bg_s, 16)
            fg = int(fg_s, 16)
            vis = _parse_i64(parts[12].strip(" \t"))
            foc = _parse_i64(parts[13].strip(" \t"))
            if (kind < 0 or kind >= UI_KIND_COUNT or
                    anchor < 0 or anchor >= UI_ANCHOR_COUNT or
                    ww <= 0.0 or wh <= 0.0 or max_v <= 0.0 or
                    bg < 0 or bg > 0xFFFFFF or fg < 0 or fg > 0xFFFFFF or
                    vis not in (0, 1) or foc not in (0, 1)):
                raise ValueError("UI widget field out of range")
            widget_ids.add(wid)
            widgets.append(UiWidget(
                wid, parent_id, int(kind), int(anchor), wx, wy, ww, wh,
                val, max_v, bg, fg, vis != 0, foc != 0,
                parts[14], parts[15], parts[16],
            ))
            continue
        if file_ver >= 2 and clean.startswith("bind="):
            bind = parse_hud_binding_line(clean)
            key = (bind.widget_id, bind.kind)
            if key not in bindings and len(bindings) >= HUD_BIND_MAX:
                raise ValueError("HUD binding capacity exceeded")
            bindings[key] = bind
            continue
        raise ValueError(f"unexpected line in UI document: {clean}")

    if has_count and len(widgets) != declared_count:
        raise ValueError("UI widget count does not match count=")
    if file_ver >= 2:
        for bind in bindings.values():
            if bind.widget_id not in widget_ids:
                raise ValueError(
                    f"HUD binding references missing widget {bind.widget_id}")

    # Mirror in-memory UI v1 bind:<var> upgrade without writing disk.
    for w in widgets:
        if not w.action.startswith("bind:"):
            continue
        vname = w.action[5:]
        if not var_name_ok(vname):
            raise ValueError(f"invalid legacy HUD bind variable: {w.action}")
        need_keys: list[tuple[int, str]] = []
        if (w.widget_id, "text") not in bindings:
            need_keys.append((w.widget_id, "text"))
        if w.kind == UI_KIND_PROGRESS and (w.widget_id, "bar") not in bindings:
            need_keys.append((w.widget_id, "bar"))
        if len(bindings) + len(need_keys) > HUD_BIND_MAX:
            raise ValueError("HUD binding capacity exceeded during v1 upgrade")
        if w.kind == UI_KIND_PROGRESS and (w.widget_id, "bar") not in bindings:
            bindings[(w.widget_id, "bar")] = HudBinding(
                w.widget_id, "bar", 0, vname, 0, f"0|{w.max_value}")
        if (w.widget_id, "text") not in bindings:
            fmt = ("@menu.score {value}" if vname == "score"
                   else (f"{w.text} {{value}}" if w.text else "{value}"))
            bindings[(w.widget_id, "text")] = HudBinding(
                w.widget_id, "text", 0, vname, 0, fmt)

    return file_ver, widgets, list(bindings.values())


USAGE = """Mathot rules bridge (mathot-rules-v1/v2/v3 <-> Mathot Script 2.0)

Usage:
  python3 tools/rules_bridge.py to-script <rules_file> [--scene <scene.mtscene>] [--out <out.mt2>]
  python3 tools/rules_bridge.py --help

Options:
  --scene <path>  Scene document used for node names in generated comments.
  --out <path>    Write the Script 2.0 source atomically instead of stdout.
"""


def _cmd_to_script(args: list[str]) -> int:
    rules_path = ""
    scene_path = ""
    out_path = ""
    i = 0
    while i < len(args):
        arg = args[i]
        if arg in ("-h", "--help"):
            print(USAGE.strip())
            return 0
        if arg in ("--scene", "--out"):
            if i + 1 >= len(args):
                sys.stderr.write(f"Hata: {arg} requires a path argument.\n")
                return 2
            if arg == "--scene":
                scene_path = args[i + 1]
            else:
                out_path = args[i + 1]
            i += 2
            continue
        if arg.startswith("--scene="):
            scene_path = arg[len("--scene="):]
            i += 1
            continue
        if arg.startswith("--out="):
            out_path = arg[len("--out="):]
            i += 1
            continue
        if arg.startswith("-"):
            sys.stderr.write(f"Hata: unknown option: {arg}\n")
            return 2
        if rules_path:
            sys.stderr.write(f"Hata: unexpected argument: {arg}\n")
            return 2
        rules_path = arg
        i += 1
    if not rules_path:
        sys.stderr.write("Hata: to-script requires a rules file.\n")
        return 2
    source = Path(rules_path)
    if not source.is_file():
        sys.stderr.write(f"Hata: rules file not found: {source}\n")
        return 1
    try:
        _version, rules = parse_rules_bytes(source.read_bytes())
    except (OSError, ValueError) as exc:
        sys.stderr.write(f"Hata: invalid rules document ({source}): {exc}\n")
        return 1
    scene_nodes: dict[int, str] | None = None
    if scene_path:
        scene_file = Path(scene_path)
        if not scene_file.is_file():
            sys.stderr.write(f"Hata: scene file not found: {scene_file}\n")
            return 1
        try:
            scene_nodes = parse_scene_node_names(scene_file.read_bytes())
        except (OSError, ValueError) as exc:
            sys.stderr.write(f"Hata: invalid scene document ({scene_file}): {exc}\n")
            return 1
    try:
        script = export_rules_to_script2(rules, scene_nodes)
    except ValueError as exc:
        sys.stderr.write(f"Hata: cannot export rules to Script 2.0: {exc}\n")
        return 1
    if out_path:
        try:
            write_atomic(out_path, script.encode("utf-8"))
        except (OSError, ValueError) as exc:
            sys.stderr.write(f"Hata: cannot write {out_path}: {exc}\n")
            return 1
    else:
        sys.stdout.write(script)
    return 0


def main(argv: list[str] | None = None) -> int:
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")
    args = list(sys.argv[1:] if argv is None else argv)
    if not args or args[0] in ("-h", "--help"):
        print(USAGE.strip())
        return 0
    if args[0] != "to-script":
        sys.stderr.write(
            f"Hata: unknown rules command: {args[0]}. Run --help for usage.\n"
        )
        return 2
    return _cmd_to_script(args[1:])


if __name__ == "__main__":
    raise SystemExit(main())
