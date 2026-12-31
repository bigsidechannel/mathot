#!/usr/bin/env python3
"""Export agent-friendly SDK context: `llms.txt` and `sdk-manifest.json` (GH-17.07).

Usage:
  python3 tools/llms_export.py [--out DIR] [--check]

Both files are deterministic (no timestamps) and derived from the public C23
headers in `include/mathot/`, the CLI usage text and the Script 2.0 grammar.
`--check` fails when the files in DIR (default: docs/) are stale.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parents[1]
HEADERS = ROOT / "include" / "mathot"
SCHEMA = "mathot-sdk-manifest-v1"

FN_RE = re.compile(
    r"(?P<doc>/\*\*.*?\*/\s*)?^(?P<ret>[A-Za-z_][\w \t\*]*?)[ \t\*]\b(?P<name>mt_\w+)\s*\((?P<args>[^;{}]*?)\)\s*;",
    re.S | re.M,
)
TYPE_RE = re.compile(r"^\}\s*(?P<name>Mt\w+)\s*;", re.M)
OPAQUE_RE = re.compile(r"^typedef\s+struct\s+\w+\s*\*?\s*(?P<name>Mt\w+)\s*;", re.M)
BRIEF_RE = re.compile(r"@brief\s+(.*?)(?=\n\s*\*\s*@|\*/)", re.S)

SCRIPT_GRAMMAR = {
    "language": "Mathot Script 2.0",
    "keywords": [
        "let", "fn", "if", "else", "while", "return", "struct", "enum",
        "yield", "wait_frames", "wait_seconds", "await_event",
    ],
    "types": ["int", "fixed", "bool", "array<T, N>"],
    "notes": [
        "Statically typed; int and fixed math is overflow-checked.",
        "Coroutine primitives are rollback compatible and use no heap.",
    ],
}

SCENE_PATCH = {
    "schema": "mathot-scene-patch-v1",
    "command": "python3 tools/mathot_cli.py scene apply <scene.mtscene> <patch.json> [--dry-run] [--backup]",
    "ops": [
        "add_node", "remove_node", "rename", "set_transform",
        "set_visible", "set_asset", "reparent", "validate",
    ],
}


def _version() -> str:
    return (ROOT / "VERSION").read_text(encoding="utf-8").strip()


def _clean(text: str) -> str:
    return re.sub(r"\s+", " ", text).strip()


def _brief(doc: str | None) -> str:
    if not doc:
        return ""
    match = BRIEF_RE.search(doc)
    if not match:
        return ""
    return _clean(re.sub(r"^\s*\*\s?", "", match.group(1), flags=re.M))


def parse_header(path: Path) -> dict:
    text = path.read_text(encoding="utf-8")
    functions = []
    for m in FN_RE.finditer(text):
        ret = _clean(m.group("ret"))
        if ret.startswith(("typedef", "#", "return")):
            continue
        functions.append(
            {
                "name": m.group("name"),
                "returns": ret,
                "params": _clean(m.group("args")),
                "brief": _brief(m.group("doc")),
            }
        )
    types = sorted({m.group("name") for m in TYPE_RE.finditer(text)} | {m.group("name") for m in OPAQUE_RE.finditer(text)})
    return {"header": f"mathot/{path.name}", "types": types, "functions": functions}


def build_manifest() -> dict:
    modules = [parse_header(p) for p in sorted(HEADERS.glob("*.h"))]
    modules = [m for m in modules if m["functions"] or m["types"]]
    return {
        "schema": SCHEMA,
        "version": _version(),
        "language": "C23 (ISO), pure 2D",
        "include": "#include <mathot/mathot.h>",
        "modules": modules,
        "script": SCRIPT_GRAMMAR,
        "scene_patch": SCENE_PATCH,
        "cli": cli_commands(),
    }


def cli_commands() -> list[str]:
    text = (ROOT / "tools" / "mathot_cli.py").read_text(encoding="utf-8")
    block = text.split('"""', 2)[1]
    return [ln.strip() for ln in block.splitlines() if ln.strip().startswith("python3 tools/mathot_cli.py")]


def render_manifest(manifest: dict) -> str:
    return json.dumps(manifest, indent=2, ensure_ascii=False, sort_keys=False) + "\n"


def render_llms(manifest: dict) -> str:
    out = [
        "# Mathot",
        "",
        f"> Pure 2D ISO C23 game SDK and Studio, version {manifest['version']}. "
        "Read this file once; full detail is in sdk-manifest.json.",
        "",
        f"Include: `{manifest['include']}`. Build with `-std=c23 -Wall -Wextra -Wpedantic -Werror`.",
        "",
        "## CLI",
        "",
    ]
    out += [f"- `{c}`" for c in manifest["cli"]]
    out += ["", "## Scene patches", ""]
    sp = manifest["scene_patch"]
    out += [f"- Command: `{sp['command']}`", f"- Schema `{sp['schema']}`, ops: {', '.join(sp['ops'])}"]
    sc = manifest["script"]
    out += ["", f"## {sc['language']}", "", f"- Keywords: {', '.join(sc['keywords'])}", f"- Types: {', '.join(sc['types'])}"]
    out += [f"- {n}" for n in sc["notes"]]
    out += ["", "## C API", ""]
    for mod in manifest["modules"]:
        out.append(f"### {mod['header']}")
        if mod["types"]:
            out.append("Types: " + ", ".join(mod["types"]))
        for fn in mod["functions"]:
            line = f"- `{fn['returns']} {fn['name']}({fn['params']})`"
            if fn["brief"]:
                line += f" - {fn['brief']}"
            out.append(line)
        out.append("")
    return "\n".join(out).rstrip() + "\n"


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", type=Path, default=ROOT / "docs")
    ap.add_argument("--check", action="store_true", help="fail if outputs are stale")
    args = ap.parse_args(argv)
    manifest = build_manifest()
    if not manifest["modules"]:
        sys.stderr.write("No public headers found.\n")
        return 1
    files = {"sdk-manifest.json": render_manifest(manifest), "llms.txt": render_llms(manifest)}
    if args.check:
        stale = [n for n, t in files.items() if not (args.out / n).is_file() or (args.out / n).read_text(encoding="utf-8") != t]
        if stale:
            sys.stderr.write(f"Stale agent context: {', '.join(stale)}. Run tools/llms_export.py\n")
            return 1
        print(f"LLMS_EXPORT_OK files={len(files)} functions={sum(len(m['functions']) for m in manifest['modules'])}")
        return 0
    args.out.mkdir(parents=True, exist_ok=True)
    for name, text in files.items():
        tmp = args.out / f".{name}.tmp"
        tmp.write_text(text, encoding="utf-8", newline="\n")
        tmp.replace(args.out / name)
    print(f"LLMS_EXPORT_OK files={len(files)} functions={sum(len(m['functions']) for m in manifest['modules'])}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
