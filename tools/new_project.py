#!/usr/bin/env python3
"""Starter project generator for Mathot 2.1 (Empty 2D, Showcase & genre templates).

Generates a checksum-verified Mathot Studio project (`project.mtproj`,
`scenes/main.mtscene`), starter PNG assets, single-header C23 gameplay SDK
(`include/mathot_sdk2d.h`), template gameplay module (`src/game_module.c`),
and pre-configured VS Code + clangd files when the template includes a module.
"""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
ASSETS_DIR = ROOT / "assets" / "editor"
BLOCKED_POSIX_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))

STARTERS = Path(__file__).resolve().parent / "starters"


def read_catalog(catalog_path: Path | None = None) -> dict[str, dict]:
    """Use the same world-space scene data and draw order as the Project Hub."""
    source = STARTERS / "catalog.json" if catalog_path is None else catalog_path
    catalog = {}
    for item in json.loads(source.read_text(encoding="utf-8")):
        key = item.pop("id")
        if key in catalog:
            raise ValueError(f"Duplicate starter ID: {key}")
        item["include_module"] = bool(item.get("include_module", True))
        item["assets"] = list(dict.fromkeys(node[1] for node in item["nodes"]))
        item["nodes"] = [
            (i, 0, x, y, angle, w, h, visible, name, f"assets/{asset}")
            for i, (name, asset, x, y, w, h, angle, visible) in enumerate(item["nodes"], 1)
        ]
        catalog[key] = item
    return catalog


TEMPLATES = read_catalog()


def fnv1a_64(data: bytes) -> int:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def float_hex32(val: float) -> str:
    return f"{struct.unpack('>I', struct.pack('>f', float(val)))[0]:08x}"


def build_project_text(name: str, engine_version: str, main_scene: str = "scenes/main.mtscene") -> str:
    body = f"name={name}\nengine={engine_version}\nmain_scene={main_scene}\n"
    checksum = f"{fnv1a_64(body.encode('utf-8')):016x}"
    return f"mathot-project-v1\nchecksum={checksum}\n{body}"


def build_scene_text(nodes: list[tuple[int, int, float, float, float, float, float, bool, str, str]]) -> str:
    lines: list[str] = []
    for node_id, parent_id, tx, ty, rot, sx, sy, visible, name, asset in nodes:
        vis = "1" if visible else "0"
        lines.append(
            f"{node_id}|{parent_id}|{float_hex32(tx)}|{float_hex32(ty)}|"
            f"{float_hex32(rot)}|{float_hex32(sx)}|{float_hex32(sy)}|{vis}|{name}|{asset}\n"
        )
    body = "".join(lines)
    checksum = f"{fnv1a_64(body.encode('utf-8')):016x}"
    return f"mathot-scene-v1\nchecksum={checksum}\n{body}"


def build_game_module_c(template: str) -> str:
    spec = TEMPLATES[template]
    config = (f"#define MOVE_SPEED {spec['speed']}.0f\n"
              f"#define PICKUP_NAME \"{spec['pickup']}\"\n"
              f"#define PLATFORM_GAME {int(spec['side_scroll'])}\n")
    return config + (STARTERS / "game_module.c.in").read_text(encoding="utf-8")


def _validate_target_path(target_dir: Path) -> Path:
    raw = os.fspath(target_dir)
    if not raw or not raw.strip() or any(ch in raw for ch in ("\x00", "\n", "\r")):
        raise ValueError("Target directory path is empty or invalid.")
    if target_dir.is_symlink():
        raise ValueError(f"Target directory cannot be a symlink: {target_dir}")
    resolved = target_dir.resolve()
    if os.name != "nt":
        if raw in ("/", "/dev", "/proc", "/sys") or raw.startswith(("/dev/", "/proc/", "/sys/")):
            raise ValueError(f"System or device path cannot be a target directory: {target_dir}")
        if resolved == Path("/") or any(resolved == root or resolved.is_relative_to(root) for root in BLOCKED_POSIX_ROOTS):
            raise ValueError(f"System or device path cannot be a target directory: {target_dir}")
    if resolved.exists() and not resolved.is_dir():
        raise ValueError(f"Target path is not a directory: {resolved}")
    return resolved


def create_project(template: str, target_dir: Path, project_name: str | None = None) -> Path:
    if template not in TEMPLATES:
        raise ValueError(f"Unknown template: {template}. Available: {', '.join(sorted(TEMPLATES))}")
    target = _validate_target_path(target_dir)
    if target.exists() and any(target.iterdir()):
        raise FileExistsError(f"Target directory is not empty: {target}")

    raw_name = target.name if project_name is None else project_name
    if any(ch in raw_name for ch in ("\x00", "\n", "\r")):
        raise ValueError("Project name must be a single line of 1..60 characters and at most 127 UTF-8 bytes.")
    name = raw_name.strip()
    if not name or len(name) > 60 or len(name.encode("utf-8")) >= 128:
        raise ValueError("Project name must be a single line of 1..60 characters and at most 127 UTF-8 bytes.")

    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    spec = TEMPLATES[template]
    include_module = bool(spec.get("include_module", True))

    required_assets = list(spec["assets"])
    if include_module:
        required_assets.append("mathot_sdk2d.h")
    for asset in required_assets:
        if not (ASSETS_DIR / asset).is_file():
            raise FileNotFoundError(f"Missing starter asset: {asset}")

    subdirs = ("assets", "scenes", "include", "src", "scripts", "build", ".vscode") if include_module else ("assets", "scenes")
    for sub in subdirs:
        (target / sub).mkdir(parents=True, exist_ok=True)

    for asset_name in spec["assets"]:
        shutil.copy2(ASSETS_DIR / asset_name, target / "assets" / asset_name)

    # Hash the exact bytes written, including LF on Windows.
    (target / "project.mtproj").write_bytes(build_project_text(name, version).encode("utf-8"))
    (target / "scenes" / "main.mtscene").write_bytes(build_scene_text(spec["nodes"]).encode("utf-8"))

    if not include_module:
        (target / "README.md").write_text(
            f"# {name}\n\n"
            f"Created with Mathot {version} (`{template}` template).\n\n"
            "## Open in Mathot Studio\n\n"
            "```bash\n"
            "mathot-editor project.mtproj\n"
            "```\n\n"
            "## Run in Mathot Player\n\n"
            "```bash\n"
            "mathot-player --project .\n"
            "```\n\n"
            "This project starts completely empty with zero nodes, rules, HUD widgets, scripts, or demo assets.\n",
            encoding="utf-8",
        )
        return target

    module = build_game_module_c(template)
    shutil.copy2(ASSETS_DIR / "mathot_sdk2d.h", target / "include" / "mathot_sdk2d.h")
    (target / "src" / "game_module.c").write_bytes(module.encode("utf-8"))
    (target / "scripts" / ".gitignore").write_text("game_module.so\ngame_module.dll\n*.hot.*\n", encoding="utf-8")
    (target / "compile_flags.txt").write_text("-std=c2x\n-Iinclude\n-Wall\n-Wextra\n", encoding="utf-8")
    (target / ".vscode" / "settings.json").write_text(
        json.dumps(
            {
                "clangd.arguments": ["--background-index"],
                "C_Cpp.default.cStandard": "c23",
                "C_Cpp.default.includePath": ["${workspaceFolder}/include"],
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    (target / ".vscode" / "tasks.json").write_text(
        json.dumps(
            {
                "version": "2.0.0",
                "tasks": [
                    {
                        "label": "Build Mathot C23 Module",
                        "type": "shell",
                        "command": "cc -std=c2x -O2 -Wall -Wextra -Werror -shared -fPIC -Iinclude src/game_module.c -o scripts/game_module.so",
                        "windows": {
                            "command": "cl /std:clatest /O2 /W4 /LD /Iinclude src\\game_module.c /Fe:scripts\\game_module.dll"
                        },
                        "osx": {
                            "command": "clang -std=c2x -O2 -Wall -Wextra -Werror -dynamiclib -Iinclude src/game_module.c -o scripts/game_module.so"
                        },
                        "group": {"kind": "build", "isDefault": True},
                        "problemMatcher": ["$gcc"],
                    }
                ],
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    controls = "Use WASD or the arrow keys to move."
    if spec["side_scroll"]:
        controls = "Use A/D or the arrow keys to move and Space to jump."
    elif not spec["speed"]:
        controls = "Press E or Enter to add a point."
    if spec["pickup"]:
        controls += f" Reach `{spec['pickup']}` to collect ten points."
    (target / "README.md").write_text(
        f"# {name}\n\n"
        f"Created with Mathot {version} (`{template}` template).\n\n"
        "## Open in Mathot Studio\n\n"
        "```bash\n"
        "mathot-editor project.mtproj\n"
        "```\n\n"
        "## Run in Mathot Player\n\n"
        "```bash\n"
        "mathot-player --project .\n"
        "```\n\n"
        "## Build C23 Gameplay Module\n\n"
        "The scene is visible without a compiler. To try the starter controls, "
        "build the module and relaunch Player, or use Systems > C23 > Build & Reload in Studio.\n\n"
        f"{controls}\n\n"
        "Press `Ctrl+Shift+B` in VS Code or run this command on Linux.\n\n"
        "```bash\n"
        "cc -std=c2x -O2 -Wall -Wextra -Werror -shared -fPIC -Iinclude src/game_module.c -o scripts/game_module.so\n"
        "```\n",
        encoding="utf-8",
    )
    return target


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Create a starter Mathot 2D project from built-in templates.")
    parser.add_argument("--list", action="store_true", help="List available starter templates.")
    parser.add_argument("--category", help="Filter listed templates by category.")
    parser.add_argument("--json", action="store_true", help="Print template list as JSON.")
    parser.add_argument("template", nargs="?", help="Template ID (e.g. empty_2d, minimal_showcase, platformer).")
    parser.add_argument("target", nargs="?", help="Destination project directory.")
    parser.add_argument("--name", help="Display name stored in project.mtproj.")
    args = parser.parse_args(argv)

    if args.list:
        items = []
        for key in sorted(TEMPLATES):
            meta = TEMPLATES[key]
            cat = str(meta["category"])
            if args.category and cat.lower() != args.category.lower():
                continue
            items.append(
                {
                    "id": key,
                    "title": str(meta["title"]),
                    "category": cat,
                    "description": str(meta["description"]),
                    "features": list(meta["features"]),
                    "include_module": bool(meta.get("include_module", True)),
                    "node_count": len(meta["nodes"]),
                }
            )
        if args.json:
            print(json.dumps(items, indent=2))
        else:
            for item in items:
                print(f"{item['id']:16s} [{item['category']:11s}] {item['description']}")
        return 0
    if not args.template or not args.target:
        parser.print_help()
        return 2

    try:
        out = create_project(args.template, Path(args.target), args.name)
    except (ValueError, FileExistsError, FileNotFoundError, OSError) as exc:
        sys.stderr.write(f"Error: {exc}\n")
        return 1
    print(f"Created Mathot '{args.template}' project at {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
