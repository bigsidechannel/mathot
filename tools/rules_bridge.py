#!/usr/bin/env python3
"""Shared Mathot rules bridge: mathot-rules-v1/v2 <-> Mathot Script 2.0.

Usage:
  python3 tools/rules_bridge.py to-script <rules_file> [--scene <scene.mtscene>] [--out <out.mt2>]
  python3 tools/rules_bridge.py --help

The module mirrors src/editor/rules_bridge.c byte-for-byte in validation rules
and in the generated Script 2.0 source. Standard library only (Python 3.9+).
"""

from __future__ import annotations

from dataclasses import dataclass, field
import os
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode = True

RULES_MAX = 64
RULE_SCRIPT_ARGS_MAX = 8
RULES_PAYLOAD_MAX = 256
RULES_SCRIPT_PATH_MAX = 128
FIXED_SCALE = 1_000_000
INT64_MIN = -(1 << 63)
INT64_MAX = (1 << 63) - 1

RULE_LINE_MAX = 512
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

ACT_MOVE = 0
ACT_PLAY_AUDIO = 1
ACT_SWITCH_SCENE = 2
ACT_ADD_SCORE = 3
ACT_COLLECT = 4
ACT_SET_VAR = 5
ACT_IF_VAR_SCENE = 6
ACT_FSM_TRIGGER = 7
ACT_CALL_SCRIPT = 8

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


def _as_bytes(text: str) -> bytes | None:
    try:
        return text.encode("utf-8")
    except UnicodeEncodeError:
        return None


def validate_script_path(path: str) -> bool:
    """Mirror mt_rules_validate_script_path exactly."""
    if not path:
        return False
    data = _as_bytes(path)
    if data is None or not data:
        return False
    if len(data) + 1 >= RULES_SCRIPT_PATH_MAX:
        return False
    if data[0:1] in (b"/", b"\\"):
        return False
    for c in data:
        if c < 32 or c == 127 or c in (0x7C, 0x5C, 0x3A):
            return False
    segments = data.split(b"/")
    for seg in segments:
        if not seg:
            return False
        if seg == b"..":
            return False
    last = segments[-1]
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
    return result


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
    if len(payload) > RULE_LINE_MAX:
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


def _parse_rule_line(line: bytes, version: int) -> RuleEntry:
    if not line or len(line) >= RULE_LINE_MAX:
        raise ValueError("invalid rule line length")
    fields = line.split(b"|")
    if len(fields) not in (7, 8):
        raise ValueError("rule line requires 7 or 8 pipe fields")
    if fields[0] != b"rule":
        raise ValueError("rule line must start with 'rule|'")
    try:
        trigger = _parse_i64(fields[1].decode("ascii"))
        effect = _parse_i64(fields[2].decode("ascii"))
    except (UnicodeDecodeError, ValueError) as exc:
        raise ValueError("invalid rule trigger or effect") from exc
    if trigger < 0 or trigger > 2:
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
    payload_bytes = fields[7] if len(fields) == 8 else b""
    if len(payload_bytes) >= RULES_PAYLOAD_MAX:
        raise ValueError("rule payload exceeds 255 bytes")
    try:
        payload = payload_bytes.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise ValueError("rule payload is not valid UTF-8") from exc
    entry = RuleEntry(int(trigger), int(effect), source, target, speed,
                      int(interval), payload)
    if entry.effect == ACT_CALL_SCRIPT:
        parse_script_call(entry.payload)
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


def format_rules_bytes(rules: list[RuleEntry], force_v2: bool = False) -> tuple[int, bytes]:
    """Mirror mt_rules_format_text; return (version, document bytes)."""
    if len(rules) > RULES_MAX:
        raise ValueError("rules document exceeds 64 entries")
    version = 1
    for rule in rules:
        if rule.effect == ACT_CALL_SCRIPT:
            version = 2
    if force_v2:
        version = 2
    lines = []
    for rule in rules:
        payload = rule.payload
        if "\n" in payload or "\r" in payload or "\x00" in payload:
            raise ValueError("rule payload contains a line break or NUL byte")
        if len(payload.encode("utf-8")) >= RULES_PAYLOAD_MAX:
            raise ValueError("rule payload exceeds 255 bytes")
        lines.append(
            f"rule|{rule.trigger}|{rule.effect}|{rule.source_id}|{rule.target_id}"
            f"|{_format_fixed(rule.speed, 4)}|{rule.interval_ms}|{payload}\n"
        )
    body = "".join(lines).encode("utf-8")
    tag = b"mathot-rules-v2\n" if version >= 2 else b"mathot-rules-v1\n"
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


@dataclass
class _VarAssign:
    name: str
    op: int
    rhs: int


@dataclass
class _VarScene:
    name: str
    op: str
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
    for i in range(colon):
        if i + 1 < colon and payload[i:i + 2] in (">=", "<=", "=="):
            op_pos = i
            op_len = 2
            break
        if payload[i] in (">", "<"):
            op_pos = i
            op_len = 1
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
    return _VarScene(name, op, rhs, payload[colon + 1:])


def _emit_action(rule: RuleEntry, idx: int, vars_tab: _SymTab, audios: _SymTab,
                 scenes: _SymTab, fsms: _SymTab, syms: dict) -> str:
    effect = rule.effect
    if effect == ACT_PLAY_AUDIO:
        ref = _emit_sym_ref(audios, syms["audio"][idx], "RuleAudio")
        return f"    rule_play_audio({ref});\n    fired = fired + 1;\n"
    if effect == ACT_SWITCH_SCENE:
        ref = _emit_sym_ref(scenes, syms["scene"][idx], "RuleScene")
        return f"    rule_switch_scene({ref});\n    return fired + 1;\n"
    if effect == ACT_ADD_SCORE:
        return "    rule_add_score(10);\n    fired = fired + 1;\n"
    if effect == ACT_COLLECT:
        return f"    rule_collect({rule.target_id});\n    fired = fired + 1;\n"
    if effect == ACT_SET_VAR:
        va = _parse_var_assign(rule.payload)
        if va is None:
            return "    // invalid SET_VAR payload\n"
        ref = _emit_sym_ref(vars_tab, syms["var"][idx], "RuleVar")
        if va.op == 0:
            value = str(va.rhs)
        else:
            sign = " + " if va.op == 1 else " - "
            rhs = f"({va.rhs})" if va.rhs < 0 else str(va.rhs)
            value = f"rule_var_get({ref}){sign}{rhs}"
        return f"    rule_var_set({ref}, {value});\n    fired = fired + 1;\n"
    if effect == ACT_IF_VAR_SCENE:
        vs = _parse_var_scene(rule.payload)
        if vs is None:
            return "    // invalid IF_VAR_SCENE payload\n"
        var_ref = _emit_sym_ref(vars_tab, syms["var"][idx], "RuleVar")
        scene_ref = _emit_sym_ref(scenes, syms["scene"][idx], "RuleScene")
        rhs = f"({vs.rhs})" if vs.rhs < 0 else str(vs.rhs)
        return (
            f"    if (rule_var_get({var_ref}) {vs.op} {rhs}) {{\n"
            f"      rule_switch_scene({scene_ref});\n"
            f"      return fired + 1;\n"
            f"    }}\n"
        )
    if effect == ACT_FSM_TRIGGER:
        ref = _emit_sym_ref(fsms, syms["fsm"][idx], "RuleFsm")
        return (
            f"    rule_fsm_trigger({rule.source_id}, {ref});\n"
            f"    fired = fired + 1;\n"
        )
    if effect == ACT_CALL_SCRIPT:
        return f"    rule_call_script({idx});\n    fired = fired + 1;\n"
    return ""


def _emit_rule(rule: RuleEntry, idx: int, vars_tab: _SymTab, audios: _SymTab,
               scenes: _SymTab, fsms: _SymTab, syms: dict) -> str:
    if rule.trigger == TRIG_INPUT:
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
    if rule.trigger == TRIG_COLLIDE:
        head = (
            f"  if (rule_collide_enter({idx}, {rule.source_id}, "
            f"{rule.target_id})) {{\n"
        )
        return head + _emit_action(rule, idx, vars_tab, audios, scenes, fsms,
                                   syms) + "  }\n"
    if rule.trigger == TRIG_TIMER:
        if rule.interval_ms == 0:
            return "  // skipped (interval_ms == 0)\n"
        head = (
            f"  if (rule_timer_tick({idx}, {rule.interval_ms}, dt_ms)) {{\n"
        )
        return head + _emit_action(rule, idx, vars_tab, audios, scenes, fsms,
                                   syms) + "  }\n"
    return ""


def export_rules_to_script2(rules: list[RuleEntry],
                            scene_nodes: dict[int, str] | None = None) -> str:
    """Mirror mt_rules_export_script2 exactly."""
    if len(rules) > RULES_MAX:
        raise ValueError("rules document exceeds 64 entries")
    for rule in rules:
        if rule.trigger < 0 or rule.trigger > 2:
            raise ValueError("rule trigger out of range")
        if rule.effect < 0 or rule.effect > ACT_CALL_SCRIPT:
            raise ValueError("rule effect out of range")
        if rule.speed != rule.speed or rule.speed in (float("inf"), float("-inf")):
            raise ValueError("rule speed is not finite")
        if "\n" in rule.payload or "\r" in rule.payload:
            raise ValueError("rule payload contains a line break")
        if len(rule.payload.encode("utf-8")) >= RULES_PAYLOAD_MAX:
            raise ValueError("rule payload exceeds 255 bytes")
        if rule.effect == ACT_CALL_SCRIPT:
            parse_script_call(rule.payload)

    vars_tab = _SymTab("VAR_")
    audios = _SymTab("AUDIO_")
    scenes = _SymTab("SCENE_")
    fsms = _SymTab("FSM_")
    syms = {
        "var": [SYM_MAX] * len(rules),
        "scene": [SYM_MAX] * len(rules),
        "audio": [SYM_MAX] * len(rules),
        "fsm": [SYM_MAX] * len(rules),
    }
    for i, rule in enumerate(rules):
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
            for k, arg in enumerate(call.args):
                if arg.kind == ARG_VAR:
                    syms["var"][i] = vars_tab.intern(arg.var_name)

    out: list[str] = []
    out.append("// Generated from Mathot visual rules (mathot-rules-v2)\n")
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


USAGE = """Mathot rules bridge (mathot-rules-v1/v2 <-> Mathot Script 2.0)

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
        version, rules = parse_rules_bytes(source.read_bytes())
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
