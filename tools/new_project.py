#!/usr/bin/env python3
"""Starter project generator for Mathot 2.0 (blank, platformer, topdown).

Generates a checksum-verified Mathot Studio project (`project.mtproj`,
`scenes/main.mtscene`), starter PNG assets, single-header C23 gameplay SDK
(`include/mathot_sdk2d.h`), template gameplay module (`src/game_module.c`),
and pre-configured VS Code + clangd files.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
ASSETS_DIR = ROOT / "assets" / "editor"

TEMPLATES: dict[str, dict[str, object]] = {
    "blank": {
        "description": "Minimal empty 2D project with a single player sprite and C23 hook.",
        "assets": ["player.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
        ],
    },
    "platformer": {
        "description": "Side-scrolling 2D platformer starter with player, ground, ledge, crate, and goal.",
        "assets": ["player.png", "ground.png", "ledge.png", "box.png", "goal.png", "valley.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Backdrop", "assets/valley.png"),
            (2, 0, 0.0, -180.0, 0.0, 1.0, 1.0, True, "Ground", "assets/ground.png"),
            (3, 0, 140.0, -80.0, 0.0, 1.0, 1.0, True, "Ledge", "assets/ledge.png"),
            (4, 0, -160.0, -110.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (5, 0, 40.0, -120.0, 0.0, 1.0, 1.0, True, "Crate", "assets/box.png"),
            (6, 0, 220.0, -40.0, 0.0, 1.0, 1.0, True, "Goal", "assets/goal.png"),
        ],
    },
    "topdown": {
        "description": "Top-down 2D arena starter with 4-way movement, props, and target objective.",
        "assets": ["player.png", "box.png", "pine.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (2, 0, -140.0, 90.0, 0.0, 1.0, 1.0, True, "PineNorth", "assets/pine.png"),
            (3, 0, 150.0, -90.0, 0.0, 1.0, 1.0, True, "CrateEast", "assets/box.png"),
            (4, 0, 200.0, 120.0, 0.0, 1.0, 1.0, True, "Goal", "assets/goal.png"),
        ],
    },
}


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
    if template == "platformer":
        step_body = """  const MtSdkVec2 axis =
      g->sdk->input_axis2d(g->sdk, "move_left", "move_right", "move_down", "move_up");
  MtSdkVec2 pos = g->sdk->node_get_pos(g->sdk, g->player_id);
  pos.x += axis.x * g->speed * dt;
  if (g->sdk->input_pressed(g->sdk, "jump") && g->vy == 0.0F) {
    g->vy = 360.0F;
    g->sdk->audio_cue(g->sdk, "jump", pos, false);
  }
  g->vy -= 920.0F * dt;
  pos.y += g->vy * dt;
  if (pos.y < -110.0F) {
    pos.y = -110.0F;
    g->vy = 0.0F;
  }
  g->sdk->node_set_pos(g->sdk, g->player_id, pos);"""
    else:
        step_body = """  const MtSdkVec2 axis =
      g->sdk->input_axis2d(g->sdk, "move_left", "move_right", "move_down", "move_up");
  MtSdkVec2 pos = g->sdk->node_get_pos(g->sdk, g->player_id);
  pos.x += axis.x * g->speed * dt;
  pos.y += axis.y * g->speed * dt;
  g->sdk->node_set_pos(g->sdk, g->player_id, pos);"""

    return f"""#include "mathot_sdk2d.h"
#include <stdint.h>
#include <string.h>

typedef struct {{
  MtSdk2D *sdk;
  uint64_t player_id;
  float speed;
  float vy;
}} GameState;

static bool game_on_init(void *user_ctx) {{
  GameState *g = (GameState *)user_ctx;
  if (!g || !g->sdk) {{
    return false;
  }}
  g->player_id = g->sdk->node_find(g->sdk, "Player");
  g->speed = 220.0F;
  g->vy = 0.0F;
  g->sdk->log_info(g->sdk, "Mathot {template} module initialized.");
  return g->player_id != 0U;
}}

static void game_on_step(void *user_ctx, float dt) {{
  GameState *g = (GameState *)user_ctx;
  if (!g || !g->sdk || g->player_id == 0U) {{
    return;
  }}
{step_body}
}}

static size_t game_on_save_state(void *user_ctx, void *buf, size_t cap) {{
  const GameState *g = (const GameState *)user_ctx;
  const float saved[2] = {{g ? g->speed : 220.0F, g ? g->vy : 0.0F}};
  if (!buf || cap < sizeof(saved)) {{
    return 0U;
  }}
  memcpy(buf, saved, sizeof(saved));
  return sizeof(saved);
}}

static bool game_on_restore_state(void *user_ctx, const void *buf, size_t len) {{
  GameState *g = (GameState *)user_ctx;
  float saved[2] = {{0.0F, 0.0F}};
  if (!g || !buf || len != sizeof(saved)) {{
    return false;
  }}
  memcpy(saved, buf, sizeof(saved));
  g->speed = saved[0];
  g->vy = saved[1];
  return true;
}}

MtHotModuleApi mathot_game_api(void) {{
  return (MtHotModuleApi){{
      .abi_version = MT_SDK2D_ABI_V1,
      .on_init = game_on_init,
      .on_step = game_on_step,
      .on_save_state = game_on_save_state,
      .on_restore_state = game_on_restore_state,
  }};
}}
"""


def create_project(template: str, target_dir: Path, project_name: str | None = None) -> Path:
    if template not in TEMPLATES:
        raise ValueError(f"Unknown template: {template}. Available: {', '.join(sorted(TEMPLATES))}")
    target = target_dir.resolve()
    if target.exists() and any(target.iterdir()):
        raise FileExistsError(f"Target directory is not empty: {target}")

    name = (project_name or target.name).strip()
    if not name or "\n" in name or "\r" in name or len(name) > 60:
        raise ValueError("Project name must be 1..60 single-line characters.")

    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    spec = TEMPLATES[template]

    for sub in ("assets", "scenes", "include", "src", "build", ".vscode"):
        (target / sub).mkdir(parents=True, exist_ok=True)

    # Copy starter assets and canonical C23 SDK header
    for asset_name in spec["assets"]:  # type: ignore[union-attr]
        src_asset = ASSETS_DIR / str(asset_name)
        if not src_asset.is_file():
            raise FileNotFoundError(f"Missing starter asset: {src_asset}")
        shutil.copy2(src_asset, target / "assets" / str(asset_name))
    shutil.copy2(ASSETS_DIR / "mathot_sdk2d.h", target / "include" / "mathot_sdk2d.h")

    # Write checksum-verified project and main scene
    (target / "project.mtproj").write_text(build_project_text(name, version), encoding="utf-8")
    (target / "scenes" / "main.mtscene").write_text(
        build_scene_text(spec["nodes"]),  # type: ignore[arg-type]
        encoding="utf-8",
    )

    # Write C23 gameplay module & clangd/VS Code setup
    (target / "src" / "game_module.c").write_text(build_game_module_c(template), encoding="utf-8")
    (target / "compile_flags.txt").write_text("-std=c23\n-Iinclude\n-Wall\n-Wextra\n", encoding="utf-8")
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
                        "command": "cc -std=c23 -O2 -Wall -Wextra -Werror -shared -fPIC -Iinclude src/game_module.c -o build/game_module.so",
                        "windows": {
                            "command": "cl /std:clatest /O2 /W4 /LD /Iinclude src\\game_module.c /Fe:build\\game_module.dll"
                        },
                        "osx": {
                            "command": "clang -std=c23 -O2 -Wall -Wextra -Werror -dynamiclib -Iinclude src/game_module.c -o build/game_module.dylib"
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
        "Press `Ctrl+Shift+B` in VS Code or run:\n\n"
        "```bash\n"
        "cc -std=c23 -O2 -Wall -Wextra -Werror -shared -fPIC -Iinclude src/game_module.c -o build/game_module.so\n"
        "```\n",
        encoding="utf-8",
    )
    return target


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Create a starter Mathot 2D project.")
    parser.add_argument("--list", action="store_true", help="List available starter templates.")
    parser.add_argument("template", nargs="?", help="Template name (blank, platformer, topdown).")
    parser.add_argument("target", nargs="?", help="Destination project directory.")
    parser.add_argument("--name", help="Display name stored in project.mtproj.")
    args = parser.parse_args(argv)

    if args.list:
        for key in sorted(TEMPLATES):
            print(f"{key:12s}  {TEMPLATES[key]['description']}")
        return 0
    if not args.template or not args.target:
        parser.print_help()
        return 2

    out = create_project(args.template, Path(args.target), args.name)
    print(f"Created Mathot '{args.template}' project at {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
