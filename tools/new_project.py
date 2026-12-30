#!/usr/bin/env python3
"""Starter project generator for Mathot 2.1 (15 genre templates).

Generates a checksum-verified Mathot Studio project (`project.mtproj`,
`scenes/main.mtscene`), starter PNG assets, single-header C23 gameplay SDK
(`include/mathot_sdk2d.h`), template gameplay module (`src/game_module.c`),
and pre-configured VS Code + clangd files.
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

TEMPLATES: dict[str, dict[str, object]] = {
    "blank": {
        "title": "Blank 2D",
        "category": "Core",
        "description": "Minimal empty 2D project with a single player sprite and C23 hook.",
        "features": [],
        "assets": ["player.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
        ],
        "side_scroll": False,
        "speed": 220.0,
    },
    "platformer": {
        "title": "2D Platformer",
        "category": "Core",
        "description": "Side-scrolling 2D platformer starter with player, ground, ledge, crate, and goal.",
        "features": ["physics"],
        "assets": ["player.png", "ground.png", "ledge.png", "box.png", "goal.png", "valley.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Backdrop", "assets/valley.png"),
            (2, 0, 0.0, -180.0, 0.0, 1.0, 1.0, True, "Ground", "assets/ground.png"),
            (3, 0, 140.0, -80.0, 0.0, 1.0, 1.0, True, "Ledge", "assets/ledge.png"),
            (4, 0, -160.0, -110.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (5, 0, 40.0, -120.0, 0.0, 1.0, 1.0, True, "Crate", "assets/box.png"),
            (6, 0, 220.0, -40.0, 0.0, 1.0, 1.0, True, "Goal", "assets/goal.png"),
        ],
        "side_scroll": True,
        "speed": 240.0,
    },
    "topdown": {
        "title": "Top-Down Arena",
        "category": "Core",
        "description": "Top-down 2D arena starter with 4-way movement, props, and target objective.",
        "features": ["physics"],
        "assets": ["player.png", "box.png", "pine.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (2, 0, -140.0, 90.0, 0.0, 1.0, 1.0, True, "PineNorth", "assets/pine.png"),
            (3, 0, 150.0, -90.0, 0.0, 1.0, 1.0, True, "CrateEast", "assets/box.png"),
            (4, 0, 200.0, 120.0, 0.0, 1.0, 1.0, True, "Goal", "assets/goal.png"),
        ],
        "side_scroll": False,
        "speed": 220.0,
    },
    "metroidvania": {
        "title": "Metroidvania",
        "category": "Action",
        "description": "Interconnected rooms, double-jump ledges, ability gate, and dash relic.",
        "features": ["physics", "tilemap"],
        "assets": ["player.png", "ground.png", "ledge.png", "box.png", "goal.png", "valley.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "CavernBackdrop", "assets/valley.png"),
            (2, 0, -60.0, -180.0, 0.0, 1.4, 1.0, True, "Floor", "assets/ground.png"),
            (3, 0, -140.0, -60.0, 0.0, 0.8, 0.8, True, "WestLedge", "assets/ledge.png"),
            (4, 0, 120.0, 20.0, 0.0, 0.9, 0.8, True, "UpperLedge", "assets/ledge.png"),
            (5, 0, 220.0, -120.0, 0.0, 0.8, 1.2, True, "AbilityGate", "assets/box.png"),
            (6, 0, -180.0, -110.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (7, 0, 160.0, 95.0, 0.0, 0.9, 0.9, True, "DashRelic", "assets/goal.png"),
        ],
        "side_scroll": True,
        "speed": 260.0,
    },
    "roguelike": {
        "title": "Roguelike Dungeon",
        "category": "RPG & Story",
        "description": "Grid dungeon room with pillars, loot chest, and descending stairs.",
        "features": ["tilemap", "combat"],
        "assets": ["player.png", "box.png", "pine.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (2, 0, -160.0, 100.0, 0.0, 0.9, 0.9, True, "PillarNW", "assets/box.png"),
            (3, 0, 160.0, 100.0, 0.0, 0.9, 0.9, True, "PillarNE", "assets/box.png"),
            (4, 0, -160.0, -100.0, 0.0, 0.9, 0.9, True, "PillarSW", "assets/box.png"),
            (5, 0, 150.0, -90.0, 0.0, 0.9, 0.9, True, "LootChest", "assets/pine.png"),
            (6, 0, 0.0, 150.0, 0.0, 1.0, 1.0, True, "StairsDown", "assets/goal.png"),
        ],
        "side_scroll": False,
        "speed": 192.0,
    },
    "fighter": {
        "title": "2D Rollback Fighter",
        "category": "Action",
        "description": "Versus stage with two fighters and deterministic frame stepping.",
        "features": ["physics", "combat", "multiplayer"],
        "assets": ["valley.png", "ground.png", "player.png", "box.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "StageBackdrop", "assets/valley.png"),
            (2, 0, 0.0, -180.0, 0.0, 1.5, 1.0, True, "StageFloor", "assets/ground.png"),
            (3, 0, -140.0, -100.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (4, 0, 140.0, -100.0, 0.0, 1.0, 1.0, True, "Opponent", "assets/box.png"),
            (5, 0, 0.0, 140.0, 0.0, 0.7, 0.7, True, "RoundMarker", "assets/goal.png"),
        ],
        "side_scroll": True,
        "speed": 280.0,
    },
    "bullet_hell": {
        "title": "Bullet-Hell Arena",
        "category": "Arcade",
        "description": "High-density dodging arena with boss core and dual emitters.",
        "features": ["combat", "audio_sync"],
        "assets": ["valley.png", "player.png", "goal.png", "box.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "SpaceField", "assets/valley.png"),
            (2, 0, 0.0, -140.0, 0.0, 0.8, 0.8, True, "Player", "assets/player.png"),
            (3, 0, 0.0, 130.0, 0.0, 1.2, 1.2, True, "BossCore", "assets/goal.png"),
            (4, 0, -140.0, 90.0, 0.0, 0.6, 0.6, True, "EmitterLeft", "assets/box.png"),
            (5, 0, 140.0, 90.0, 0.0, 0.6, 0.6, True, "EmitterRight", "assets/box.png"),
        ],
        "side_scroll": False,
        "speed": 310.0,
    },
    "tower_defense": {
        "title": "Tower Defense",
        "category": "Strategy",
        "description": "Lane defense layout with spawn gate, tower pads, and core base.",
        "features": ["tilemap", "combat"],
        "assets": ["ground.png", "box.png", "pine.png", "player.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, -150.0, 0.0, 1.6, 0.6, True, "EnemyLane", "assets/ground.png"),
            (2, 0, -120.0, -40.0, 0.0, 0.8, 0.8, True, "TowerPadA", "assets/box.png"),
            (3, 0, 40.0, 40.0, 0.0, 0.8, 0.8, True, "TowerPadB", "assets/box.png"),
            (4, 0, -240.0, -80.0, 0.0, 0.9, 0.9, True, "SpawnGate", "assets/pine.png"),
            (5, 0, 0.0, 120.0, 0.0, 0.9, 0.9, True, "Player", "assets/player.png"),
            (6, 0, 240.0, -80.0, 0.0, 1.1, 1.1, True, "CoreBase", "assets/goal.png"),
        ],
        "side_scroll": False,
        "speed": 240.0,
    },
    "physics_puzzle": {
        "title": "Physics Puzzle",
        "category": "Strategy",
        "description": "Ramps, crates, and trigger goal for rigid-body puzzle levels.",
        "features": ["physics"],
        "assets": ["valley.png", "ground.png", "ledge.png", "box.png", "player.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Backdrop", "assets/valley.png"),
            (2, 0, 0.0, -180.0, 0.0, 1.4, 1.0, True, "Floor", "assets/ground.png"),
            (3, 0, -80.0, -40.0, -0.22, 1.0, 0.7, True, "Ramp", "assets/ledge.png"),
            (4, 0, -140.0, 40.0, 0.0, 0.9, 0.9, True, "CrateA", "assets/box.png"),
            (5, 0, 60.0, -110.0, 0.0, 0.9, 0.9, True, "Player", "assets/player.png"),
            (6, 0, 200.0, -120.0, 0.0, 0.9, 0.9, True, "SwitchGoal", "assets/goal.png"),
        ],
        "side_scroll": True,
        "speed": 200.0,
    },
    "cozy_rpg": {
        "title": "Cozy Top-Down RPG",
        "category": "RPG & Story",
        "description": "Village clearing with NPC signposts, pine grove, and town portal.",
        "features": ["tilemap", "dialogue"],
        "assets": ["player.png", "pine.png", "box.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, -20.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (2, 0, -180.0, 110.0, 0.0, 1.1, 1.1, True, "PineWest", "assets/pine.png"),
            (3, 0, 180.0, 110.0, 0.0, 1.1, 1.1, True, "PineEast", "assets/pine.png"),
            (4, 0, -90.0, -110.0, 0.0, 0.8, 0.8, True, "GardenBox", "assets/box.png"),
            (5, 0, 120.0, 20.0, 0.0, 0.9, 0.9, True, "VillagerNPC", "assets/box.png"),
            (6, 0, 0.0, 150.0, 0.0, 1.0, 1.0, True, "TownPortal", "assets/goal.png"),
        ],
        "side_scroll": False,
        "speed": 180.0,
    },
    "rhythm": {
        "title": "Rhythm Action",
        "category": "Arcade",
        "description": "Beat-locked timing lanes with strike line and hit target.",
        "features": ["audio_sync"],
        "assets": ["valley.png", "ledge.png", "player.png", "box.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Stage", "assets/valley.png"),
            (2, 0, 0.0, -120.0, 0.0, 1.6, 0.4, True, "BeatLine", "assets/ledge.png"),
            (3, 0, -110.0, -120.0, 0.0, 0.9, 0.9, True, "Player", "assets/player.png"),
            (4, 0, 0.0, 80.0, 0.0, 0.7, 0.7, True, "NoteCue", "assets/box.png"),
            (5, 0, 110.0, -120.0, 0.0, 0.9, 0.9, True, "PerfectRing", "assets/goal.png"),
        ],
        "side_scroll": False,
        "speed": 260.0,
    },
    "visual_novel": {
        "title": "Visual Novel",
        "category": "RPG & Story",
        "description": "Dialogue framing, speaker slots, and branching choice panel.",
        "features": ["dialogue", "cards_ui"],
        "assets": ["valley.png", "player.png", "pine.png", "box.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "SceneBackdrop", "assets/valley.png"),
            (2, 0, -120.0, -20.0, 0.0, 1.2, 1.2, True, "Player", "assets/player.png"),
            (3, 0, 130.0, -20.0, 0.0, 1.1, 1.1, True, "SpeakerRight", "assets/pine.png"),
            (4, 0, 0.0, -145.0, 0.0, 2.2, 0.8, True, "DialogueBox", "assets/box.png"),
            (5, 0, 190.0, -145.0, 0.0, 0.6, 0.6, True, "NextArrow", "assets/goal.png"),
        ],
        "side_scroll": False,
        "speed": 0.0,
    },
    "twin_stick": {
        "title": "Twin-Stick Co-op",
        "category": "Action",
        "description": "Dual-player arena with cover crates and extraction zone.",
        "features": ["physics", "combat", "multiplayer"],
        "assets": ["player.png", "box.png", "pine.png", "goal.png"],
        "nodes": [
            (1, 0, -70.0, 0.0, 0.0, 0.9, 0.9, True, "Player", "assets/player.png"),
            (2, 0, 70.0, 0.0, 0.0, 0.9, 0.9, True, "CoopPartner", "assets/player.png"),
            (3, 0, -170.0, 90.0, 0.0, 0.8, 0.8, True, "CoverNW", "assets/box.png"),
            (4, 0, 170.0, -90.0, 0.0, 0.8, 0.8, True, "CoverSE", "assets/box.png"),
            (5, 0, 0.0, 140.0, 0.0, 0.9, 0.9, True, "WaveAnchor", "assets/pine.png"),
            (6, 0, 0.0, -140.0, 0.0, 1.0, 1.0, True, "Extraction", "assets/goal.png"),
        ],
        "side_scroll": False,
        "speed": 250.0,
    },
    "deckbuilder": {
        "title": "Deckbuilder",
        "category": "Strategy",
        "description": "Turn-based card hand slots, hero avatar, and enemy lane.",
        "features": ["cards_ui", "combat"],
        "assets": ["valley.png", "player.png", "pine.png", "box.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "Tabletop", "assets/valley.png"),
            (2, 0, -160.0, 60.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (3, 0, 160.0, 60.0, 0.0, 1.0, 1.0, True, "EnemyUnit", "assets/pine.png"),
            (4, 0, -90.0, -120.0, 0.0, 0.7, 1.0, True, "CardSlotA", "assets/box.png"),
            (5, 0, 0.0, -120.0, 0.0, 0.7, 1.0, True, "CardSlotB", "assets/box.png"),
            (6, 0, 90.0, -120.0, 0.0, 0.7, 1.0, True, "CardSlotC", "assets/goal.png"),
        ],
        "side_scroll": False,
        "speed": 0.0,
    },
    "endless_runner": {
        "title": "Endless Runner",
        "category": "Arcade",
        "description": "Auto-scrolling track with jump hurdles and score pickups.",
        "features": ["physics", "audio_sync"],
        "assets": ["valley.png", "ground.png", "player.png", "box.png", "goal.png"],
        "nodes": [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, True, "SkyParallax", "assets/valley.png"),
            (2, 0, 0.0, -180.0, 0.0, 1.6, 1.0, True, "Track", "assets/ground.png"),
            (3, 0, -160.0, -110.0, 0.0, 1.0, 1.0, True, "Player", "assets/player.png"),
            (4, 0, 120.0, -120.0, 0.0, 0.8, 0.8, True, "Hurdle", "assets/box.png"),
            (5, 0, 220.0, -50.0, 0.0, 0.8, 0.8, True, "Pickup", "assets/goal.png"),
        ],
        "side_scroll": True,
        "speed": 320.0,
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
    spec = TEMPLATES[template]
    speed = float(spec["speed"])  # type: ignore[arg-type]
    side_scroll = bool(spec["side_scroll"])
    if side_scroll:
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
    elif speed > 0.0:
        step_body = """  const MtSdkVec2 axis =
      g->sdk->input_axis2d(g->sdk, "move_left", "move_right", "move_down", "move_up");
  MtSdkVec2 pos = g->sdk->node_get_pos(g->sdk, g->player_id);
  pos.x += axis.x * g->speed * dt;
  pos.y += axis.y * g->speed * dt;
  g->sdk->node_set_pos(g->sdk, g->player_id, pos);"""
    else:
        step_body = """  (void)dt;
  if (g->sdk->input_pressed(g->sdk, "confirm")) {
    const MtSdkVec2 pos = g->sdk->node_get_pos(g->sdk, g->player_id);
    g->sdk->audio_cue(g->sdk, "ui_confirm", pos, false);
  }"""

    return f"""#include "mathot_sdk2d.h"
#include <stdint.h>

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
  g->speed = {speed:.1f}F;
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
  union {{
    float vals[2];
    uint8_t bytes[sizeof(float) * 2U];
  }} pack = {{.vals = {{g ? g->speed : {speed:.1f}F, g ? g->vy : 0.0F}}}};
  if (!buf || cap < sizeof(pack.bytes)) {{
    return 0U;
  }}
  uint8_t *dst = (uint8_t *)buf;
  for (size_t i = 0U; i < sizeof(pack.bytes); ++i) {{
    dst[i] = pack.bytes[i];
  }}
  return sizeof(pack.bytes);
}}

static bool game_on_restore_state(void *user_ctx, const void *buf, size_t len) {{
  GameState *g = (GameState *)user_ctx;
  union {{
    float vals[2];
    uint8_t bytes[sizeof(float) * 2U];
  }} pack = {{0}};
  if (!g || !buf || len != sizeof(pack.bytes)) {{
    return false;
  }}
  const uint8_t *src = (const uint8_t *)buf;
  for (size_t i = 0U; i < sizeof(pack.bytes); ++i) {{
    pack.bytes[i] = src[i];
  }}
  g->speed = pack.vals[0];
  g->vy = pack.vals[1];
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
        raise ValueError("Project name must be 1..60 single-line characters.")
    name = raw_name.strip()
    if not name or len(name) > 60:
        raise ValueError("Project name must be 1..60 single-line characters.")

    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    spec = TEMPLATES[template]

    for sub in ("assets", "scenes", "include", "src", "build", ".vscode"):
        (target / sub).mkdir(parents=True, exist_ok=True)

    for asset_name in spec["assets"]:  # type: ignore[union-attr]
        src_asset = ASSETS_DIR / str(asset_name)
        if not src_asset.is_file():
            raise FileNotFoundError(f"Missing starter asset: {src_asset}")
        shutil.copy2(src_asset, target / "assets" / str(asset_name))
    shutil.copy2(ASSETS_DIR / "mathot_sdk2d.h", target / "include" / "mathot_sdk2d.h")

    (target / "project.mtproj").write_text(build_project_text(name, version), encoding="utf-8")
    (target / "scenes" / "main.mtscene").write_text(
        build_scene_text(spec["nodes"]),  # type: ignore[arg-type]
        encoding="utf-8",
    )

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
    parser = argparse.ArgumentParser(description="Create a starter Mathot 2D project from 15 genre templates.")
    parser.add_argument("--list", action="store_true", help="List available starter templates.")
    parser.add_argument("--category", help="Filter listed templates by category.")
    parser.add_argument("--json", action="store_true", help="Print template list as JSON.")
    parser.add_argument("template", nargs="?", help="Template ID (e.g. blank, platformer, metroidvania).")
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
                    "features": list(meta["features"]),  # type: ignore[arg-type]
                    "node_count": len(meta["nodes"]),  # type: ignore[arg-type]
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
