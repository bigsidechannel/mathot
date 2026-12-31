#!/usr/bin/env python3
"""Schema-validated atomic scene patches for `.mtscene` files (GH-17.02).

Usage:
  python3 tools/scene_apply.py <scene.mtscene> <patch.json> [--dry-run] [--backup]

Patch schema `mathot-scene-patch-v1`:
  {"schema": "mathot-scene-patch-v1", "ops": [ {"op": "add_node", ...}, ... ]}

All operations run in memory. The scene file is replaced atomically only when
every operation and the final graph validation succeed; otherwise nothing is
written. Floats are given as decimal numbers and stored as float32 hex.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import math
from pathlib import Path
import shutil
import struct
import sys

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parents[1]
SCHEMA = "mathot-scene-patch-v1"
MAX_OPS = 10000
NODE_KEYS = ("x", "y", "rotation", "scale_x", "scale_y")
OPS: dict[str, set[str]] = {
    "add_node": {"op", "ref", "id", "name", "parent", "x", "y", "rotation", "scale_x", "scale_y", "visible", "asset"},
    "remove_node": {"op", "id", "recursive"},
    "rename": {"op", "id", "name"},
    "set_transform": {"op", "id", "x", "y", "rotation", "scale_x", "scale_y"},
    "set_visible": {"op", "id", "visible"},
    "set_asset": {"op", "id", "asset"},
    "reparent": {"op", "id", "parent"},
    "validate": {"op"},
}


class PatchError(ValueError):
    """Raised for invalid patches or scenes; carries the failing op index."""


def _load_scene_module():
    path = ROOT / "scripts" / "sahne-birlestir.py"
    spec = importlib.util.spec_from_file_location("mt_scene_io", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


SCENE = _load_scene_module()


def to_hex(value: object, label: str) -> str:
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value):
        raise PatchError(f"{label} must be a finite number")
    try:
        return struct.pack(">f", float(value)).hex()
    except OverflowError as exc:
        raise PatchError(f"{label} is out of float32 range") from exc


def _resolve(ref: object, refs: dict[str, int], nodes: dict[int, dict], label: str) -> int:
    if isinstance(ref, str) and ref.startswith("@"):
        if ref[1:] not in refs:
            raise PatchError(f"{label}: unknown ref {ref}")
        return refs[ref[1:]]
    if isinstance(ref, bool) or not isinstance(ref, int) or ref < 1:
        raise PatchError(f"{label} must be a positive node id or @ref")
    if ref not in nodes:
        raise PatchError(f"{label}: node {ref} does not exist")
    return ref


def _descendants(nodes: dict[int, dict], root: int) -> list[int]:
    children: dict[int, list[int]] = {}
    for nid, n in nodes.items():
        children.setdefault(int(n["parent_id"]), []).append(nid)
    out, stack = [], [root]
    while stack:
        cur = stack.pop()
        out.append(cur)
        stack.extend(sorted(children.get(cur, [])))
    return out


def _apply_op(op: dict, nodes: dict[int, dict], refs: dict[str, int]) -> None:
    kind = op.get("op")
    if kind not in OPS:
        raise PatchError(f"unknown op {kind!r}")
    extra = set(op) - OPS[kind]
    if extra:
        raise PatchError(f"{kind}: unknown fields {sorted(extra)}")
    if kind == "validate":
        return
    if kind == "add_node":
        if "name" not in op:
            raise PatchError("add_node: name is required")
        nid = op.get("id")
        if nid is None:
            nid = max(nodes, default=0) + 1
        if isinstance(nid, bool) or not isinstance(nid, int) or nid < 1:
            raise PatchError("add_node: id must be a positive integer")
        if nid in nodes:
            raise PatchError(f"add_node: id {nid} already exists")
        parent = 0 if op.get("parent") is None else _resolve(op["parent"], refs, nodes, "parent")
        vis = op.get("visible", True)
        if not isinstance(vis, bool):
            raise PatchError("add_node: visible must be boolean")
        defaults = {"x": 0, "y": 0, "rotation": 0, "scale_x": 1, "scale_y": 1}
        nodes[nid] = {
            "id": nid,
            "parent_id": str(parent),
            "x": to_hex(op.get("x", defaults["x"]), "x"),
            "y": to_hex(op.get("y", defaults["y"]), "y"),
            "radians": to_hex(op.get("rotation", defaults["rotation"]), "rotation"),
            "sx": to_hex(op.get("scale_x", defaults["scale_x"]), "scale_x"),
            "sy": to_hex(op.get("scale_y", defaults["scale_y"]), "scale_y"),
            "visible": "1" if vis else "0",
            "name": op["name"],
            "asset": op.get("asset", ""),
        }
        if "ref" in op:
            ref = op["ref"]
            if not isinstance(ref, str) or not ref or ref in refs:
                raise PatchError("add_node: ref must be a unique non-empty string")
            refs[ref] = nid
        return
    nid = _resolve(op.get("id"), refs, nodes, "id")
    node = nodes[nid]
    if kind == "remove_node":
        subtree = _descendants(nodes, nid)
        if len(subtree) > 1 and op.get("recursive") is not True:
            raise PatchError(f"remove_node: node {nid} has children; set recursive=true")
        for victim in subtree:
            del nodes[victim]
    elif kind == "rename":
        node["name"] = op.get("name")
    elif kind == "set_transform":
        fields = {"x": "x", "y": "y", "rotation": "radians", "scale_x": "sx", "scale_y": "sy"}
        given = [k for k in fields if k in op]
        if not given:
            raise PatchError("set_transform: at least one transform field is required")
        for key in given:
            node[fields[key]] = to_hex(op[key], key)
    elif kind == "set_visible":
        if not isinstance(op.get("visible"), bool):
            raise PatchError("set_visible: visible must be boolean")
        node["visible"] = "1" if op["visible"] else "0"
    elif kind == "set_asset":
        node["asset"] = op.get("asset")
    elif kind == "reparent":
        parent = 0 if op.get("parent") is None else _resolve(op["parent"], refs, nodes, "parent")
        node["parent_id"] = str(parent)


def apply_patch(nodes: dict[int, dict], patch: object) -> tuple[dict[int, dict], dict[str, int]]:
    """Return a new node map with `patch` applied; `nodes` is never mutated."""
    if not isinstance(patch, dict) or patch.get("schema") != SCHEMA:
        raise PatchError(f"patch must be an object with schema {SCHEMA!r}")
    if set(patch) - {"schema", "ops"}:
        raise PatchError("patch has unknown top-level fields")
    ops = patch.get("ops")
    if not isinstance(ops, list) or len(ops) > MAX_OPS:
        raise PatchError(f"ops must be a list of at most {MAX_OPS} entries")
    work = {nid: dict(n) for nid, n in nodes.items()}
    refs: dict[str, int] = {}
    for index, op in enumerate(ops):
        if not isinstance(op, dict):
            raise PatchError(f"op[{index}]: must be an object")
        try:
            _apply_op(op, work, refs)
            if op.get("op") == "validate":
                SCENE.validate_scene_graph(work)
        except (PatchError, ValueError) as exc:
            raise PatchError(f"op[{index}] {op.get('op')!r}: {exc}") from exc
    try:
        SCENE.validate_scene_graph(work)
    except ValueError as exc:
        raise PatchError(f"final validation: {exc}") from exc
    return work, refs


def run(scene: Path, patch_path: Path, dry_run: bool, backup: bool) -> dict:
    try:
        nodes = SCENE.parse_scene(scene)
    except ValueError as exc:
        raise PatchError(f"scene: {exc}") from exc
    try:
        patch = json.loads(patch_path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        raise PatchError(f"patch: {exc}") from exc
    result, refs = apply_patch(nodes, patch)
    if not dry_run:
        if backup:
            shutil.copy2(scene, scene.with_name(scene.name + ".bak"))
        SCENE.write_scene_atomic(scene, result)
    return {
        "ok": True,
        "dry_run": dry_run,
        "ops": len(patch["ops"]),
        "nodes_before": len(nodes),
        "nodes_after": len(result),
        "refs": refs,
    }


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Apply a schema-validated patch to a .mtscene file.")
    ap.add_argument("scene", type=Path)
    ap.add_argument("patch", type=Path)
    ap.add_argument("--dry-run", action="store_true", help="validate without writing")
    ap.add_argument("--backup", action="store_true", help="keep <scene>.bak before writing")
    args = ap.parse_args(argv)
    try:
        report = run(args.scene, args.patch, args.dry_run, args.backup)
    except PatchError as exc:
        print(json.dumps({"ok": False, "error": str(exc)}))
        return 1
    print(json.dumps(report))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
