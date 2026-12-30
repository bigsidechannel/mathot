#ifndef _WIN32
// NOLINTNEXTLINE(bugprone-reserved-identifier)
#define _POSIX_C_SOURCE 200809L
#endif
#include <math.h>
#include <mathot/editor_project.h>
#include <mathot/editor_scene.h>
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

enum {
  MT_HUB_MAX_FILE_BYTES = 256 * 1024,
  MT_HUB_MAX_ASSET_BYTES = 16 * 1024 * 1024,
  MT_HUB_MAX_NODES_PER_TEMPLATE = 8,
  MT_HUB_MAX_ASSETS_PER_TEMPLATE = 8,
};

typedef struct {
  const char *src;
  const char *dst;
} HubPathPair;

typedef struct {
  const char *path;
  const char *text;
  size_t len;
} HubWriteSpec;

typedef struct {
  char *dst;
  size_t cap;
  const char *src;
} HubStrCopy;

typedef struct {
  char *dst;
  size_t cap;
  const char *src;
  size_t src_len;
} HubStrCopyN;

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} HubStrBuf;

typedef struct {
  uint64_t id;
  uint64_t parent_id;
  float tx;
  float ty;
  float rot;
  float sx;
  float sy;
  bool visible;
  const char *name;
  const char *asset;
} HubNodeDef;

typedef struct {
  MtHubTemplateInfo info;
  const char *assets[MT_HUB_MAX_ASSETS_PER_TEMPLATE];
  size_t asset_count;
  HubNodeDef nodes[MT_HUB_MAX_NODES_PER_TEMPLATE];
  float default_speed;
  float default_gravity;
  bool side_scroll;
} HubTemplateDef;

static const HubTemplateDef kTemplates[] = {
    {
        .info =
            {
                .id = "blank",
                .title = "Blank 2D",
                .category = "Core",
                .summary =
                    "Minimal empty 2D project with a single player sprite.",
                .features = MT_TPL_FEAT_NONE,
                .accent_rgb = 0x2D7FF9U,
                .node_count = 1,
            },
        .assets = {"player.png"},
        .asset_count = 1,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
            },
        .default_speed = 220.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "platformer",
                .title = "2D Platformer",
                .category = "Core",
                .summary = "Side-scrolling jump starter with ground, ledge, "
                           "crate, and goal.",
                .features = MT_TPL_FEAT_PHYSICS,
                .accent_rgb = 0x2EA043U,
                .node_count = 6,
            },
        .assets = {"player.png", "ground.png", "ledge.png", "box.png",
                   "goal.png", "valley.png"},
        .asset_count = 6,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "Backdrop",
                 "assets/valley.png"},
                {2, 0, 0.0f, -180.0f, 0.0f, 1.0f, 1.0f, true, "Ground",
                 "assets/ground.png"},
                {3, 0, 140.0f, -80.0f, 0.0f, 1.0f, 1.0f, true, "Ledge",
                 "assets/ledge.png"},
                {4, 0, -160.0f, -110.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
                {5, 0, 40.0f, -120.0f, 0.0f, 1.0f, 1.0f, true, "Crate",
                 "assets/box.png"},
                {6, 0, 220.0f, -40.0f, 0.0f, 1.0f, 1.0f, true, "Goal",
                 "assets/goal.png"},
            },
        .default_speed = 240.0f,
        .default_gravity = 920.0f,
        .side_scroll = true,
    },
    {
        .info =
            {
                .id = "topdown",
                .title = "Top-Down Arena",
                .category = "Core",
                .summary =
                    "4-way top-down movement starter with props and goal.",
                .features = MT_TPL_FEAT_PHYSICS,
                .accent_rgb = 0x4C8BF5U,
                .node_count = 4,
            },
        .assets = {"player.png", "box.png", "pine.png", "goal.png"},
        .asset_count = 4,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
                {2, 0, -140.0f, 90.0f, 0.0f, 1.0f, 1.0f, true, "PineNorth",
                 "assets/pine.png"},
                {3, 0, 150.0f, -90.0f, 0.0f, 1.0f, 1.0f, true, "CrateEast",
                 "assets/box.png"},
                {4, 0, 200.0f, 120.0f, 0.0f, 1.0f, 1.0f, true, "Goal",
                 "assets/goal.png"},
            },
        .default_speed = 220.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "metroidvania",
                .title = "Metroidvania",
                .category = "Action",
                .summary =
                    "Interconnected rooms, double-jump ledges, and gate relic.",
                .features = MT_TPL_FEAT_PHYSICS | MT_TPL_FEAT_TILEMAP,
                .accent_rgb = 0x8B5CF6U,
                .node_count = 7,
            },
        .assets = {"player.png", "ground.png", "ledge.png", "box.png",
                   "goal.png", "valley.png"},
        .asset_count = 6,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "CavernBackdrop",
                 "assets/valley.png"},
                {2, 0, -60.0f, -180.0f, 0.0f, 1.4f, 1.0f, true, "Floor",
                 "assets/ground.png"},
                {3, 0, -140.0f, -60.0f, 0.0f, 0.8f, 0.8f, true, "WestLedge",
                 "assets/ledge.png"},
                {4, 0, 120.0f, 20.0f, 0.0f, 0.9f, 0.8f, true, "UpperLedge",
                 "assets/ledge.png"},
                {5, 0, 220.0f, -120.0f, 0.0f, 0.8f, 1.2f, true, "AbilityGate",
                 "assets/box.png"},
                {6, 0, -180.0f, -110.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
                {7, 0, 160.0f, 95.0f, 0.0f, 0.9f, 0.9f, true, "DashRelic",
                 "assets/goal.png"},
            },
        .default_speed = 260.0f,
        .default_gravity = 940.0f,
        .side_scroll = true,
    },
    {
        .info =
            {
                .id = "roguelike",
                .title = "Roguelike Dungeon",
                .category = "RPG & Story",
                .summary =
                    "Grid dungeon room with pillars, loot chest, and stairs.",
                .features = MT_TPL_FEAT_TILEMAP | MT_TPL_FEAT_COMBAT,
                .accent_rgb = 0xD97706U,
                .node_count = 6,
            },
        .assets = {"player.png", "box.png", "pine.png", "goal.png"},
        .asset_count = 4,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
                {2, 0, -160.0f, 100.0f, 0.0f, 0.9f, 0.9f, true, "PillarNW",
                 "assets/box.png"},
                {3, 0, 160.0f, 100.0f, 0.0f, 0.9f, 0.9f, true, "PillarNE",
                 "assets/box.png"},
                {4, 0, -160.0f, -100.0f, 0.0f, 0.9f, 0.9f, true, "PillarSW",
                 "assets/box.png"},
                {5, 0, 150.0f, -90.0f, 0.0f, 0.9f, 0.9f, true, "LootChest",
                 "assets/pine.png"},
                {6, 0, 0.0f, 150.0f, 0.0f, 1.0f, 1.0f, true, "StairsDown",
                 "assets/goal.png"},
            },
        .default_speed = 192.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "fighter",
                .title = "2D Rollback Fighter",
                .category = "Action",
                .summary =
                    "Versus stage with two fighters and deterministic frames.",
                .features = MT_TPL_FEAT_PHYSICS | MT_TPL_FEAT_COMBAT |
                            MT_TPL_FEAT_MULTIPLAYER,
                .accent_rgb = 0xE05252U,
                .node_count = 5,
            },
        .assets = {"valley.png", "ground.png", "player.png", "box.png",
                   "goal.png"},
        .asset_count = 5,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "StageBackdrop",
                 "assets/valley.png"},
                {2, 0, 0.0f, -180.0f, 0.0f, 1.5f, 1.0f, true, "StageFloor",
                 "assets/ground.png"},
                {3, 0, -140.0f, -100.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
                {4, 0, 140.0f, -100.0f, 0.0f, 1.0f, 1.0f, true, "Opponent",
                 "assets/box.png"},
                {5, 0, 0.0f, 140.0f, 0.0f, 0.7f, 0.7f, true, "RoundMarker",
                 "assets/goal.png"},
            },
        .default_speed = 280.0f,
        .default_gravity = 1100.0f,
        .side_scroll = true,
    },
    {
        .info =
            {
                .id = "bullet_hell",
                .title = "Bullet-Hell Arena",
                .category = "Arcade",
                .summary =
                    "High-density dodging arena with boss emitter and graze.",
                .features = MT_TPL_FEAT_COMBAT | MT_TPL_FEAT_AUDIO_SYNC,
                .accent_rgb = 0xEC4899U,
                .node_count = 5,
            },
        .assets = {"valley.png", "player.png", "goal.png", "box.png"},
        .asset_count = 4,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "SpaceField",
                 "assets/valley.png"},
                {2, 0, 0.0f, -140.0f, 0.0f, 0.8f, 0.8f, true, "Player",
                 "assets/player.png"},
                {3, 0, 0.0f, 130.0f, 0.0f, 1.2f, 1.2f, true, "BossCore",
                 "assets/goal.png"},
                {4, 0, -140.0f, 90.0f, 0.0f, 0.6f, 0.6f, true, "EmitterLeft",
                 "assets/box.png"},
                {5, 0, 140.0f, 90.0f, 0.0f, 0.6f, 0.6f, true, "EmitterRight",
                 "assets/box.png"},
            },
        .default_speed = 310.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "tower_defense",
                .title = "Tower Defense",
                .category = "Strategy",
                .summary =
                    "Lane defense layout with spawn gate, pads, and base.",
                .features = MT_TPL_FEAT_TILEMAP | MT_TPL_FEAT_COMBAT,
                .accent_rgb = 0x10B981U,
                .node_count = 6,
            },
        .assets = {"ground.png", "box.png", "pine.png", "player.png",
                   "goal.png"},
        .asset_count = 5,
        .nodes =
            {
                {1, 0, 0.0f, -150.0f, 0.0f, 1.6f, 0.6f, true, "EnemyLane",
                 "assets/ground.png"},
                {2, 0, -120.0f, -40.0f, 0.0f, 0.8f, 0.8f, true, "TowerPadA",
                 "assets/box.png"},
                {3, 0, 40.0f, 40.0f, 0.0f, 0.8f, 0.8f, true, "TowerPadB",
                 "assets/box.png"},
                {4, 0, -240.0f, -80.0f, 0.0f, 0.9f, 0.9f, true, "SpawnGate",
                 "assets/pine.png"},
                {5, 0, 0.0f, 120.0f, 0.0f, 0.9f, 0.9f, true, "Player",
                 "assets/player.png"},
                {6, 0, 240.0f, -80.0f, 0.0f, 1.1f, 1.1f, true, "CoreBase",
                 "assets/goal.png"},
            },
        .default_speed = 240.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "physics_puzzle",
                .title = "Physics Puzzle",
                .category = "Strategy",
                .summary =
                    "Ramps, crates, and trigger goal for rigid-body puzzles.",
                .features = MT_TPL_FEAT_PHYSICS,
                .accent_rgb = 0x14B8A6U,
                .node_count = 6,
            },
        .assets = {"valley.png", "ground.png", "ledge.png", "box.png",
                   "player.png", "goal.png"},
        .asset_count = 6,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "Backdrop",
                 "assets/valley.png"},
                {2, 0, 0.0f, -180.0f, 0.0f, 1.4f, 1.0f, true, "Floor",
                 "assets/ground.png"},
                {3, 0, -80.0f, -40.0f, -0.22f, 1.0f, 0.7f, true, "Ramp",
                 "assets/ledge.png"},
                {4, 0, -140.0f, 40.0f, 0.0f, 0.9f, 0.9f, true, "CrateA",
                 "assets/box.png"},
                {5, 0, 60.0f, -110.0f, 0.0f, 0.9f, 0.9f, true, "Player",
                 "assets/player.png"},
                {6, 0, 200.0f, -120.0f, 0.0f, 0.9f, 0.9f, true, "SwitchGoal",
                 "assets/goal.png"},
            },
        .default_speed = 200.0f,
        .default_gravity = 900.0f,
        .side_scroll = true,
    },
    {
        .info =
            {
                .id = "cozy_rpg",
                .title = "Cozy Top-Down RPG",
                .category = "RPG & Story",
                .summary =
                    "Village clearing with NPC signposts, pine grove, and inn.",
                .features = MT_TPL_FEAT_TILEMAP | MT_TPL_FEAT_DIALOGUE,
                .accent_rgb = 0x84CC16U,
                .node_count = 6,
            },
        .assets = {"player.png", "pine.png", "box.png", "goal.png"},
        .asset_count = 4,
        .nodes =
            {
                {1, 0, 0.0f, -20.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
                {2, 0, -180.0f, 110.0f, 0.0f, 1.1f, 1.1f, true, "PineWest",
                 "assets/pine.png"},
                {3, 0, 180.0f, 110.0f, 0.0f, 1.1f, 1.1f, true, "PineEast",
                 "assets/pine.png"},
                {4, 0, -90.0f, -110.0f, 0.0f, 0.8f, 0.8f, true, "GardenBox",
                 "assets/box.png"},
                {5, 0, 120.0f, 20.0f, 0.0f, 0.9f, 0.9f, true, "VillagerNPC",
                 "assets/box.png"},
                {6, 0, 0.0f, 150.0f, 0.0f, 1.0f, 1.0f, true, "TownPortal",
                 "assets/goal.png"},
            },
        .default_speed = 180.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "rhythm",
                .title = "Rhythm Action",
                .category = "Arcade",
                .summary =
                    "Beat-locked timing lanes with strike line and target.",
                .features = MT_TPL_FEAT_AUDIO_SYNC,
                .accent_rgb = 0xF59E0BU,
                .node_count = 5,
            },
        .assets = {"valley.png", "ledge.png", "player.png", "box.png",
                   "goal.png"},
        .asset_count = 5,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "Stage",
                 "assets/valley.png"},
                {2, 0, 0.0f, -120.0f, 0.0f, 1.6f, 0.4f, true, "BeatLine",
                 "assets/ledge.png"},
                {3, 0, -110.0f, -120.0f, 0.0f, 0.9f, 0.9f, true, "Player",
                 "assets/player.png"},
                {4, 0, 0.0f, 80.0f, 0.0f, 0.7f, 0.7f, true, "NoteCue",
                 "assets/box.png"},
                {5, 0, 110.0f, -120.0f, 0.0f, 0.9f, 0.9f, true, "PerfectRing",
                 "assets/goal.png"},
            },
        .default_speed = 260.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "visual_novel",
                .title = "Visual Novel",
                .category = "RPG & Story",
                .summary = "Dialogue framing, speaker slots, and choice panel.",
                .features = MT_TPL_FEAT_DIALOGUE | MT_TPL_FEAT_CARDS_UI,
                .accent_rgb = 0xA78BFAU,
                .node_count = 5,
            },
        .assets = {"valley.png", "player.png", "pine.png", "box.png",
                   "goal.png"},
        .asset_count = 5,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "SceneBackdrop",
                 "assets/valley.png"},
                {2, 0, -120.0f, -20.0f, 0.0f, 1.2f, 1.2f, true, "Player",
                 "assets/player.png"},
                {3, 0, 130.0f, -20.0f, 0.0f, 1.1f, 1.1f, true, "SpeakerRight",
                 "assets/pine.png"},
                {4, 0, 0.0f, -145.0f, 0.0f, 2.2f, 0.8f, true, "DialogueBox",
                 "assets/box.png"},
                {5, 0, 190.0f, -145.0f, 0.0f, 0.6f, 0.6f, true, "NextArrow",
                 "assets/goal.png"},
            },
        .default_speed = 0.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "twin_stick",
                .title = "Twin-Stick Co-op",
                .category = "Action",
                .summary =
                    "Dual-player arena with cover crates and extraction zone.",
                .features = MT_TPL_FEAT_PHYSICS | MT_TPL_FEAT_COMBAT |
                            MT_TPL_FEAT_MULTIPLAYER,
                .accent_rgb = 0x06B6D4U,
                .node_count = 6,
            },
        .assets = {"player.png", "box.png", "pine.png", "goal.png"},
        .asset_count = 4,
        .nodes =
            {
                {1, 0, -70.0f, 0.0f, 0.0f, 0.9f, 0.9f, true, "Player",
                 "assets/player.png"},
                {2, 0, 70.0f, 0.0f, 0.0f, 0.9f, 0.9f, true, "CoopPartner",
                 "assets/player.png"},
                {3, 0, -170.0f, 90.0f, 0.0f, 0.8f, 0.8f, true, "CoverNW",
                 "assets/box.png"},
                {4, 0, 170.0f, -90.0f, 0.0f, 0.8f, 0.8f, true, "CoverSE",
                 "assets/box.png"},
                {5, 0, 0.0f, 140.0f, 0.0f, 0.9f, 0.9f, true, "WaveAnchor",
                 "assets/pine.png"},
                {6, 0, 0.0f, -140.0f, 0.0f, 1.0f, 1.0f, true, "Extraction",
                 "assets/goal.png"},
            },
        .default_speed = 250.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "deckbuilder",
                .title = "Deckbuilder",
                .category = "Strategy",
                .summary =
                    "Turn-based card hand slots, hero avatar, and foe lane.",
                .features = MT_TPL_FEAT_CARDS_UI | MT_TPL_FEAT_COMBAT,
                .accent_rgb = 0x6366F1U,
                .node_count = 6,
            },
        .assets = {"valley.png", "player.png", "pine.png", "box.png",
                   "goal.png"},
        .asset_count = 5,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "Tabletop",
                 "assets/valley.png"},
                {2, 0, -160.0f, 60.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
                {3, 0, 160.0f, 60.0f, 0.0f, 1.0f, 1.0f, true, "EnemyUnit",
                 "assets/pine.png"},
                {4, 0, -90.0f, -120.0f, 0.0f, 0.7f, 1.0f, true, "CardSlotA",
                 "assets/box.png"},
                {5, 0, 0.0f, -120.0f, 0.0f, 0.7f, 1.0f, true, "CardSlotB",
                 "assets/box.png"},
                {6, 0, 90.0f, -120.0f, 0.0f, 0.7f, 1.0f, true, "CardSlotC",
                 "assets/goal.png"},
            },
        .default_speed = 0.0f,
        .default_gravity = 0.0f,
        .side_scroll = false,
    },
    {
        .info =
            {
                .id = "endless_runner",
                .title = "Endless Runner",
                .category = "Arcade",
                .summary =
                    "Auto-scrolling track with jump obstacles and pickups.",
                .features = MT_TPL_FEAT_PHYSICS | MT_TPL_FEAT_AUDIO_SYNC,
                .accent_rgb = 0xF97316U,
                .node_count = 5,
            },
        .assets = {"valley.png", "ground.png", "player.png", "box.png",
                   "goal.png"},
        .asset_count = 5,
        .nodes =
            {
                {1, 0, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, "SkyParallax",
                 "assets/valley.png"},
                {2, 0, 0.0f, -180.0f, 0.0f, 1.6f, 1.0f, true, "Track",
                 "assets/ground.png"},
                {3, 0, -160.0f, -110.0f, 0.0f, 1.0f, 1.0f, true, "Player",
                 "assets/player.png"},
                {4, 0, 120.0f, -120.0f, 0.0f, 0.8f, 0.8f, true, "Hurdle",
                 "assets/box.png"},
                {5, 0, 220.0f, -50.0f, 0.0f, 0.8f, 0.8f, true, "Pickup",
                 "assets/goal.png"},
            },
        .default_speed = 320.0f,
        .default_gravity = 980.0f,
        .side_scroll = true,
    },
};

enum {
  MT_HUB_TEMPLATE_COUNT = sizeof(kTemplates) / sizeof(kTemplates[0]),
};

static bool copy_str(HubStrCopy spec) {
  if (spec.dst == NULL || spec.cap == 0 || spec.src == NULL)
    return false;
  size_t i = 0;
  while (spec.src[i] != '\0') {
    if (i + 1 >= spec.cap) {
      spec.dst[0] = '\0';
      return false;
    }
    spec.dst[i] = spec.src[i];
    ++i;
  }
  spec.dst[i] = '\0';
  return true;
}

static bool copy_bounded(HubStrCopyN spec) {
  if (spec.dst == NULL || spec.cap == 0 || spec.src == NULL ||
      spec.src_len >= spec.cap)
    return false;
  for (size_t i = 0; i < spec.src_len; ++i)
    spec.dst[i] = spec.src[i];
  spec.dst[spec.src_len] = '\0';
  return true;
}

static MtResult buf_append_char(HubStrBuf *buf, char ch) {
  if (buf->len + 2 > buf->cap) {
    const size_t next_cap = buf->cap == 0 ? 256 : buf->cap * 2;
    if (next_cap < buf->cap)
      return MT_ERROR_OUT_OF_MEMORY;
    char *grown = realloc(buf->data, next_cap);
    if (grown == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
    buf->data = grown;
    buf->cap = next_cap;
  }
  buf->data[buf->len++] = ch;
  buf->data[buf->len] = '\0';
  return MT_SUCCESS;
}

static MtResult buf_append_str(HubStrBuf *buf, const char *text) {
  for (const char *p = text; *p != '\0'; ++p) {
    const MtResult res = buf_append_char(buf, *p);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static MtResult buf_append_hex64(HubStrBuf *buf, uint64_t value) {
  static const char digits[] = "0123456789abcdef";
  for (int shift = 60; shift >= 0; shift -= 4) {
    const unsigned nibble = (unsigned)((value >> (unsigned)shift) & 0xfU);
    const MtResult res = buf_append_char(buf, digits[nibble]);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static MtResult buf_append_u64(HubStrBuf *buf, uint64_t value) {
  char digits[32] = {0};
  size_t n = 0;
  if (value == 0)
    return buf_append_char(buf, '0');
  while (value > 0 && n < sizeof(digits)) {
    digits[n++] = (char)('0' + (value % 10ULL));
    value /= 10ULL;
  }
  while (n > 0) {
    const MtResult res = buf_append_char(buf, digits[--n]);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static uint64_t fnv1a_64(const char *data, size_t len) {
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < len; ++i) {
    hash ^= (uint64_t)(unsigned char)data[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

static bool parse_hex64(const char *src, size_t len, uint64_t *out) {
  if (len != 16 || src == NULL || out == NULL)
    return false;
  uint64_t acc = 0;
  for (size_t i = 0; i < 16; ++i) {
    const unsigned char c = (unsigned char)src[i];
    uint64_t nibble = 0;
    if (c >= '0' && c <= '9')
      nibble = (uint64_t)(c - '0');
    else if (c >= 'a' && c <= 'f')
      nibble = (uint64_t)(c - 'a') + 10ULL;
    else if (c >= 'A' && c <= 'F')
      nibble = (uint64_t)(c - 'A') + 10ULL;
    else
      return false;
    acc = (acc << 4U) | nibble;
  }
  *out = acc;
  return true;
}

static bool parse_u64(const char *src, size_t len, uint64_t *out) {
  if (len == 0 || src == NULL || out == NULL)
    return false;
  uint64_t acc = 0;
  for (size_t i = 0; i < len; ++i) {
    const unsigned char c = (unsigned char)src[i];
    if (c < '0' || c > '9')
      return false;
    const uint64_t d = (uint64_t)(c - '0');
    if (acc > (UINT64_MAX - d) / 10ULL)
      return false;
    acc = acc * 10ULL + d;
  }
  *out = acc;
  return true;
}

static bool path_str_valid(const char *path) {
  if (path == NULL || path[0] == '\0')
    return false;
  size_t len = 0;
  for (const char *p = path; *p != '\0'; ++p) {
    if (*p == '\n' || *p == '\r' || *p == '|')
      return false;
    if (++len >= MT_HUB_PATH_MAX)
      return false;
  }
  return true;
}

static bool rel_asset_safe(const char *rel) {
  if (rel == NULL || rel[0] == '\0')
    return true;
  if (rel[0] == '/' || rel[0] == '\\')
    return false;
  size_t i = 0;
  while (rel[i] != '\0') {
    if (rel[i] == ':' || rel[i] == '\n' || rel[i] == '\r')
      return false;
    if (rel[i] == '.' && rel[i + 1] == '.' &&
        (i == 0 || rel[i - 1] == '/' || rel[i - 1] == '\\') &&
        (rel[i + 2] == '\0' || rel[i + 2] == '/' || rel[i + 2] == '\\'))
      return false;
    ++i;
  }
  return true;
}

static char *join_path(HubPathPair pair) {
  if (pair.src == NULL || pair.dst == NULL)
    return NULL;
  const size_t dlen = strlen(pair.src);
  const size_t clen = strlen(pair.dst);
  const bool need_sep =
      dlen > 0 && pair.src[dlen - 1] != '/' && pair.src[dlen - 1] != '\\';
  const size_t total = dlen + (need_sep ? 1 : 0) + clen + 1;
  char *out = calloc(total, 1);
  if (out == NULL)
    return NULL;
  size_t pos = 0;
  for (size_t i = 0; i < dlen; ++i)
    out[pos++] = pair.src[i];
  if (need_sep)
    out[pos++] = '/';
  for (size_t i = 0; i < clen; ++i)
    out[pos++] = pair.dst[i];
  out[pos] = '\0';
  return out;
}

static const char *path_basename(const char *path) {
  const char *base = path;
  for (const char *p = path; *p != '\0'; ++p) {
    if ((*p == '/' || *p == '\\') && p[1] != '\0')
      base = p + 1;
  }
  return base[0] != '\0' ? base : "Project";
}

#ifdef _WIN32
static wchar_t *utf8_to_wide(const char *utf8) {
  const int size =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
  if (size <= 0)
    return NULL;
  wchar_t *wide = calloc((size_t)size, sizeof(wchar_t));
  if (wide == NULL)
    return NULL;
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, wide,
                          size) == 0) {
    free(wide);
    return NULL;
  }
  return wide;
}

static char *wide_to_utf8(const wchar_t *wide) {
  const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1,
                                       NULL, 0, NULL, NULL);
  if (size <= 0)
    return NULL;
  char *utf8 = calloc((size_t)size, 1);
  if (utf8 == NULL)
    return NULL;
  if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, utf8, size,
                          NULL, NULL) == 0) {
    free(utf8);
    return NULL;
  }
  return utf8;
}

static FILE *open_utf8_file(const char *path, const wchar_t *mode) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return NULL;
  FILE *fp = _wfopen(wide, mode);
  free(wide);
  return fp;
}

static bool path_is_symlink(const char *path) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return false;
  const DWORD attrs = GetFileAttributesW(wide);
  free(wide);
  return attrs != INVALID_FILE_ATTRIBUTES &&
         (attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

static bool path_exists_any(const char *path) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return false;
  const DWORD attrs = GetFileAttributesW(wide);
  free(wide);
  return attrs != INVALID_FILE_ATTRIBUTES;
}

static bool path_exists_file(const char *path) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return false;
  const DWORD attrs = GetFileAttributesW(wide);
  free(wide);
  return attrs != INVALID_FILE_ATTRIBUTES &&
         (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ==
             0;
}

static bool path_exists_dir(const char *path) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return false;
  const DWORD attrs = GetFileAttributesW(wide);
  free(wide);
  return attrs != INVALID_FILE_ATTRIBUTES &&
         (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
         (attrs & FILE_ATTRIBUTE_REPARSE_POINT) == 0;
}

static MtResult ensure_subdir(const char *path) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  const BOOL ok = CreateDirectoryW(wide, NULL);
  const DWORD err = GetLastError();
  free(wide);
  return (ok || err == ERROR_ALREADY_EXISTS) ? MT_SUCCESS : MT_ERROR_IO;
}

static void remove_file_utf8(const char *path) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide != NULL) {
    (void)DeleteFileW(wide);
    free(wide);
  }
}

static MtResult rename_atomic_utf8(HubPathPair pair) {
  wchar_t *wsrc = utf8_to_wide(pair.src);
  wchar_t *wdst = utf8_to_wide(pair.dst);
  if (wsrc == NULL || wdst == NULL) {
    free(wsrc);
    free(wdst);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const BOOL ok = MoveFileExW(wsrc, wdst, MOVEFILE_REPLACE_EXISTING);
  free(wsrc);
  free(wdst);
  return ok ? MT_SUCCESS : MT_ERROR_IO;
}
#else
static FILE *open_utf8_file(const char *path, const char *mode) {
  return fopen(path, mode);
}

static bool path_is_symlink(const char *path) {
  struct stat st = {0};
  return lstat(path, &st) == 0 && S_ISLNK(st.st_mode);
}

static bool path_exists_any(const char *path) {
  struct stat st = {0};
  return lstat(path, &st) == 0;
}

static bool path_exists_file(const char *path) {
  struct stat st = {0};
  return lstat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static bool path_exists_dir(const char *path) {
  struct stat st = {0};
  return lstat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static MtResult ensure_subdir(const char *path) {
  if (mkdir(path, 0755) == 0 || errno == EEXIST)
    return MT_SUCCESS;
  return MT_ERROR_IO;
}

static void remove_file_utf8(const char *path) { (void)unlink(path); }

static MtResult rename_atomic_utf8(HubPathPair pair) {
  return rename(pair.src, pair.dst) == 0 ? MT_SUCCESS : MT_ERROR_IO;
}
#endif

static MtResult write_text_new(HubWriteSpec spec) {
  if (spec.path == NULL || spec.text == NULL || path_exists_any(spec.path))
    return MT_ERROR_IO;
#ifdef _WIN32
  FILE *fp = open_utf8_file(spec.path, L"wb");
#else
  FILE *fp = open_utf8_file(spec.path, "wbx");
#endif
  if (fp == NULL)
    return MT_ERROR_IO;
  const bool wrote =
      (spec.len == 0 || fwrite(spec.text, 1, spec.len, fp) == spec.len);
  const bool closed = (fclose(fp) == 0);
  if (!wrote || !closed) {
    remove_file_utf8(spec.path);
    return MT_ERROR_IO;
  }
  return MT_SUCCESS;
}

static MtResult write_text_atomic(HubWriteSpec spec) {
  if (spec.path == NULL || spec.text == NULL || path_is_symlink(spec.path))
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t plen = strlen(spec.path);
  char *tmp = calloc(plen + 5U, 1);
  if (tmp == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  for (size_t i = 0; i < plen; ++i)
    tmp[i] = spec.path[i];
  tmp[plen] = '.';
  tmp[plen + 1] = 't';
  tmp[plen + 2] = 'm';
  tmp[plen + 3] = 'p';
  tmp[plen + 4] = '\0';
  if (path_exists_any(tmp)) {
    free(tmp);
    return MT_ERROR_IO;
  }
  const MtResult wres = write_text_new(
      (HubWriteSpec){.path = tmp, .text = spec.text, .len = spec.len});
  if (wres != MT_SUCCESS) {
    free(tmp);
    return wres;
  }
  const MtResult rres = rename_atomic_utf8((HubPathPair){
      .src = tmp,
      .dst = spec.path,
  });
  if (rres != MT_SUCCESS)
    remove_file_utf8(tmp);
  free(tmp);
  return rres;
}

static MtResult read_text_file(const char *path, char **out_buf,
                               size_t *out_len) {
  if (path == NULL || out_buf == NULL || out_len == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  if (path_is_symlink(path))
    return MT_ERROR_INVALID_ARGUMENT;
#ifdef _WIN32
  FILE *fp = open_utf8_file(path, L"rb");
#else
  FILE *fp = open_utf8_file(path, "rb");
#endif
  if (fp == NULL)
    return MT_ERROR_IO;
  if (fseek(fp, 0, SEEK_END) != 0) {
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  const long sz = ftell(fp);
  if (sz < 0 || sz > MT_HUB_MAX_FILE_BYTES) {
    (void)fclose(fp);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (fseek(fp, 0, SEEK_SET) != 0) {
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  const size_t len = (size_t)sz;
  char *buf = calloc(len + 1U, 1);
  if (buf == NULL) {
    (void)fclose(fp);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (len > 0 && fread(buf, 1, len, fp) != len) {
    free(buf);
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  if (fclose(fp) != 0) {
    free(buf);
    return MT_ERROR_IO;
  }
  *out_buf = buf;
  *out_len = len;
  return MT_SUCCESS;
}

static MtResult copy_file_safe(HubPathPair pair) {
  if (pair.src == NULL || pair.dst == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!path_exists_file(pair.src) || path_exists_any(pair.dst))
    return MT_ERROR_IO;
#ifdef _WIN32
  FILE *in = open_utf8_file(pair.src, L"rb");
#else
  FILE *in = open_utf8_file(pair.src, "rb");
#endif
  if (in == NULL)
    return MT_ERROR_IO;
#ifdef _WIN32
  FILE *out = open_utf8_file(pair.dst, L"wb");
#else
  FILE *out = open_utf8_file(pair.dst, "wbx");
#endif
  if (out == NULL) {
    (void)fclose(in);
    return MT_ERROR_IO;
  }
  uint8_t buf[4096] = {0};
  size_t total = 0;
  MtResult res = MT_SUCCESS;
  for (;;) {
    const size_t n = fread(buf, 1, sizeof(buf), in);
    if (n > 0) {
      total += n;
      if (total > MT_HUB_MAX_ASSET_BYTES || fwrite(buf, 1, n, out) != n) {
        res = MT_ERROR_IO;
        break;
      }
    }
    if (n < sizeof(buf)) {
      if (ferror(in) != 0)
        res = MT_ERROR_IO;
      break;
    }
  }
  (void)fclose(in);
  if (fclose(out) != 0)
    res = MT_ERROR_IO;
  if (res != MT_SUCCESS)
    remove_file_utf8(pair.dst);
  return res;
}

static MtResult write_game_module(const char *path, const HubTemplateDef *tpl) {
  HubStrBuf sb = {0};
  MtResult res = buf_append_str(
      &sb, "#include \"mathot_sdk2d.h\"\n#include <stdint.h>\n\n"
           "typedef struct {\n"
           "  MtSdk2D *sdk;\n"
           "  uint64_t player_id;\n"
           "  float speed;\n"
           "  float vy;\n"
           "} GameState;\n\n"
           "static bool game_on_init(void *user_ctx) {\n"
           "  GameState *g = (GameState *)user_ctx;\n"
           "  if (!g || !g->sdk)\n"
           "    return false;\n"
           "  g->player_id = g->sdk->node_find(g->sdk, \"Player\");\n"
           "  g->speed = 220.0F;\n"
           "  g->vy = 0.0F;\n"
           "  g->sdk->log_info(g->sdk, \"Mathot ");
  if (res == MT_SUCCESS)
    res = buf_append_str(&sb, tpl->info.id);
  if (res == MT_SUCCESS)
    res = buf_append_str(
        &sb, " module initialized.\");\n"
             "  return g->player_id != 0U;\n"
             "}\n\n"
             "static void game_on_step(void *user_ctx, float dt) {\n"
             "  GameState *g = (GameState *)user_ctx;\n"
             "  if (!g || !g->sdk || g->player_id == 0U)\n"
             "    return;\n"
             "  const MtSdkVec2 axis = g->sdk->input_axis2d(\n"
             "      g->sdk, \"move_left\", \"move_right\", \"move_down\", "
             "\"move_up\");\n"
             "  MtSdkVec2 pos = g->sdk->node_get_pos(g->sdk, g->player_id);\n"
             "  pos.x += axis.x * g->speed * dt;\n");
  if (res == MT_SUCCESS) {
    const char *step_src = NULL;
    if (tpl->side_scroll) {
      step_src =
          "  if (g->sdk->input_pressed(g->sdk, \"jump\") && g->vy == 0.0F) "
          "{\n"
          "    g->vy = 360.0F;\n"
          "    g->sdk->audio_cue(g->sdk, \"jump\", pos, false);\n"
          "  }\n"
          "  g->vy -= 920.0F * dt;\n"
          "  pos.y += g->vy * dt;\n"
          "  if (pos.y < -110.0F) {\n"
          "    pos.y = -110.0F;\n"
          "    g->vy = 0.0F;\n"
          "  }\n";
    } else if (tpl->default_speed > 0.0f) {
      step_src = "  pos.y += axis.y * g->speed * dt;\n";
    }
    if (step_src != NULL)
      res = buf_append_str(&sb, step_src);
  }
  if (res == MT_SUCCESS) {
    res = buf_append_str(
        &sb,
        "  g->sdk->node_set_pos(g->sdk, g->player_id, pos);\n"
        "}\n\n"
        "static size_t game_on_save_state(void *user_ctx, void *buf, "
        "size_t cap) {\n"
        "  const GameState *g = (const GameState *)user_ctx;\n"
        "  union {\n"
        "    float vals[2];\n"
        "    uint8_t bytes[sizeof(float) * 2U];\n"
        "  } pack = {.vals = {g ? g->speed : 220.0F, g ? g->vy : 0.0F}};\n"
        "  if (!buf || cap < sizeof(pack.bytes))\n"
        "    return 0U;\n"
        "  uint8_t *dst = (uint8_t *)buf;\n"
        "  for (size_t i = 0U; i < sizeof(pack.bytes); ++i)\n"
        "    dst[i] = pack.bytes[i];\n"
        "  return sizeof(pack.bytes);\n"
        "}\n\n"
        "static bool game_on_restore_state(void *user_ctx, const void *buf, "
        "size_t len) {\n"
        "  GameState *g = (GameState *)user_ctx;\n"
        "  union {\n"
        "    float vals[2];\n"
        "    uint8_t bytes[sizeof(float) * 2U];\n"
        "  } pack = {0};\n"
        "  if (!g || !buf || len != sizeof(pack.bytes))\n"
        "    return false;\n"
        "  const uint8_t *src = (const uint8_t *)buf;\n"
        "  for (size_t i = 0U; i < sizeof(pack.bytes); ++i)\n"
        "    pack.bytes[i] = src[i];\n"
        "  g->speed = pack.vals[0];\n"
        "  g->vy = pack.vals[1];\n"
        "  return true;\n"
        "}\n\n"
        "MtHotModuleApi mathot_game_api(void) {\n"
        "  return (MtHotModuleApi){\n"
        "      .abi_version = MT_SDK2D_ABI_V1,\n"
        "      .on_init = game_on_init,\n"
        "      .on_step = game_on_step,\n"
        "      .on_save_state = game_on_save_state,\n"
        "      .on_restore_state = game_on_restore_state,\n"
        "  };\n"
        "}\n");
  }
  if (res == MT_SUCCESS)
    res = write_text_new(
        (HubWriteSpec){.path = path, .text = sb.data, .len = sb.len});
  free(sb.data);
  return res;
}

static uint32_t preview_color_for_node(const char *name) {
  if (name == NULL)
    return 0x4C8BF5U;
  if (strstr(name, "Player") != NULL)
    return 0x2D7FF9U;
  if (strstr(name, "Goal") != NULL || strstr(name, "Relic") != NULL ||
      strstr(name, "Stairs") != NULL || strstr(name, "Portal") != NULL ||
      strstr(name, "Base") != NULL || strstr(name, "Pickup") != NULL)
    return 0x2EA043U;
  if (strstr(name, "Enemy") != NULL || strstr(name, "Boss") != NULL ||
      strstr(name, "Opponent") != NULL || strstr(name, "Hurdle") != NULL)
    return 0xD94A4AU;
  if (strstr(name, "Floor") != NULL || strstr(name, "Ground") != NULL ||
      strstr(name, "Ledge") != NULL || strstr(name, "Track") != NULL ||
      strstr(name, "Ramp") != NULL)
    return 0x64748BU;
  if (strstr(name, "Backdrop") != NULL || strstr(name, "Field") != NULL ||
      strstr(name, "Sky") != NULL || strstr(name, "Tabletop") != NULL ||
      strstr(name, "Stage") != NULL)
    return 0x232934U;
  return 0xD29922U;
}

static void build_scene_preview(const MtEditorScene *scene,
                                MtHubRecentEntry *entry) {
  entry->scene_node_count = scene->count;
  entry->preview_count = 0;
  if (scene->count == 0)
    return;
  float min_x = 0.0f;
  float max_x = 0.0f;
  float min_y = 0.0f;
  float max_y = 0.0f;
  bool any = false;
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible)
      continue;
    const float hx = fabsf(n->transform.scale.x) * 16.0f + 8.0f;
    const float hy = fabsf(n->transform.scale.y) * 16.0f + 8.0f;
    const float x0 = n->transform.translation.x - hx;
    const float x1 = n->transform.translation.x + hx;
    const float y0 = n->transform.translation.y - hy;
    const float y1 = n->transform.translation.y + hy;
    if (!any) {
      min_x = x0;
      max_x = x1;
      min_y = y0;
      max_y = y1;
      any = true;
    } else {
      if (x0 < min_x)
        min_x = x0;
      if (x1 > max_x)
        max_x = x1;
      if (y0 < min_y)
        min_y = y0;
      if (y1 > max_y)
        max_y = y1;
    }
  }
  if (!any)
    return;
  const float span_x = fmaxf(64.0f, max_x - min_x);
  const float span_y = fmaxf(64.0f, max_y - min_y);
  for (size_t i = 0;
       i < scene->count && entry->preview_count < MT_HUB_PREVIEW_NODES_MAX;
       ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible)
      continue;
    const float hx = fabsf(n->transform.scale.x) * 16.0f + 8.0f;
    const float hy = fabsf(n->transform.scale.y) * 16.0f + 8.0f;
    const float nx = (n->transform.translation.x - hx - min_x) / span_x;
    const float ny = (n->transform.translation.y - hy - min_y) / span_y;
    const float nw = fmaxf(0.06f, (hx * 2.0f) / span_x);
    const float nh = fmaxf(0.08f, (hy * 2.0f) / span_y);
    const float cx = nx < 0.0f ? 0.0f : (nx > 0.94f ? 0.94f : nx);
    const float cy = ny < 0.0f ? 0.0f : (ny > 0.92f ? 0.92f : ny);
    entry->preview[entry->preview_count++] = (MtHubPreviewBox){
        .x = cx,
        .y = cy,
        .w = cx + nw > 1.0f ? 1.0f - cx : nw,
        .h = cy + nh > 1.0f ? 1.0f - cy : nh,
        .color_rgb = preview_color_for_node(n->name),
    };
  }
}

static bool has_showcase_extension(const char *name) {
  if (name == NULL || name[0] == '\0' || name[0] == '.')
    return false;
  if (strstr(name, "..") != NULL || strchr(name, '/') != NULL ||
      strchr(name, '\\') != NULL)
    return false;
  if (strcmp(name, "CMakeLists.txt") == 0 || strcmp(name, "README.md") == 0)
    return true;
  const size_t n = strlen(name);
  if (n > 2 && name[n - 2] == '.' && (name[n - 1] == 'c' || name[n - 1] == 'h'))
    return true;
  return false;
}

static MtResult copy_showcase_sources(HubPathPair dirs, size_t *out_copied) {
  size_t copied = 0;
#ifdef _WIN32
  char *pattern = join_path((HubPathPair){.src = dirs.src, .dst = "*"});
  if (pattern == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  wchar_t *wpat = utf8_to_wide(pattern);
  free(pattern);
  if (wpat == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW(wpat, &fd);
  free(wpat);
  if (h == INVALID_HANDLE_VALUE)
    return MT_ERROR_IO;
  MtResult res = MT_SUCCESS;
  do {
    if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
      continue;
    if ((fd.dwFileAttributes &
         (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0)
      continue;
    char *name = wide_to_utf8(fd.cFileName);
    if (name == NULL) {
      res = MT_ERROR_INVALID_ARGUMENT;
      break;
    }
    if (!has_showcase_extension(name)) {
      free(name);
      continue;
    }
    char *sp = join_path((HubPathPair){.src = dirs.src, .dst = name});
    char *dp = join_path((HubPathPair){.src = dirs.dst, .dst = name});
    free(name);
    if (sp == NULL || dp == NULL) {
      free(sp);
      free(dp);
      res = MT_ERROR_OUT_OF_MEMORY;
      break;
    }
    res = copy_file_safe((HubPathPair){.src = sp, .dst = dp});
    free(sp);
    free(dp);
    if (res != MT_SUCCESS)
      break;
    ++copied;
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  if (res != MT_SUCCESS)
    return res;
#else
  DIR *dir = opendir(dirs.src);
  if (dir == NULL)
    return MT_ERROR_IO;
  MtResult res = MT_SUCCESS;
  const struct dirent *ent = NULL;
  while ((ent = readdir(dir)) != NULL) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
      continue;
    if (!has_showcase_extension(ent->d_name))
      continue;
    char *sp = join_path((HubPathPair){.src = dirs.src, .dst = ent->d_name});
    char *dp = join_path((HubPathPair){.src = dirs.dst, .dst = ent->d_name});
    if (sp == NULL || dp == NULL) {
      free(sp);
      free(dp);
      res = MT_ERROR_OUT_OF_MEMORY;
      break;
    }
    if (path_exists_file(sp)) {
      res = copy_file_safe((HubPathPair){.src = sp, .dst = dp});
      if (res == MT_SUCCESS)
        ++copied;
    }
    free(sp);
    free(dp);
    if (res != MT_SUCCESS)
      break;
  }
  (void)closedir(dir);
  if (res != MT_SUCCESS)
    return res;
#endif
  *out_copied = copied;
  return copied > 0 ? MT_SUCCESS : MT_ERROR_INVALID_ARGUMENT;
}

size_t mt_editor_hub_template_count(void) { return MT_HUB_TEMPLATE_COUNT; }

const MtHubTemplateInfo *mt_editor_hub_template_at(size_t index) {
  if (index >= MT_HUB_TEMPLATE_COUNT)
    return NULL;
  return &kTemplates[index].info;
}

const MtHubTemplateInfo *mt_editor_hub_template_find(const char *template_id) {
  if (template_id == NULL || template_id[0] == '\0')
    return NULL;
  for (size_t i = 0; i < MT_HUB_TEMPLATE_COUNT; ++i) {
    if (strcmp(kTemplates[i].info.id, template_id) == 0)
      return &kTemplates[i].info;
  }
  return NULL;
}

MtResult mt_editor_hub_create_from_template(MtHubCreateFromTemplateSpec spec,
                                            MtEditorProject *out) {
  if (spec.directory == NULL || spec.directory[0] == '\0' ||
      spec.template_id == NULL || spec.template_id[0] == '\0' || out == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!path_str_valid(spec.directory) || path_is_symlink(spec.directory))
    return MT_ERROR_INVALID_ARGUMENT;
  const HubTemplateDef *tpl = NULL;
  for (size_t i = 0; i < MT_HUB_TEMPLATE_COUNT; ++i) {
    if (strcmp(kTemplates[i].info.id, spec.template_id) == 0) {
      tpl = &kTemplates[i];
      break;
    }
  }
  if (tpl == NULL)
    return MT_ERROR_INVALID_ARGUMENT;

  const char *proj_name = (spec.name != NULL && spec.name[0] != '\0')
                              ? spec.name
                              : path_basename(spec.directory);
  MtEditorProject created = {0};
  MtResult res = mt_editor_project_create(
      (MtProjectCreateSpec){.directory = spec.directory, .name = proj_name},
      &created);
  if (res != MT_SUCCESS)
    return res;

  char *inc_dir =
      join_path((HubPathPair){.src = spec.directory, .dst = "include"});
  char *src_dir = join_path((HubPathPair){.src = spec.directory, .dst = "src"});
  char *assets_dir =
      join_path((HubPathPair){.src = spec.directory, .dst = "assets"});
  char *scene_path = join_path(
      (HubPathPair){.src = spec.directory, .dst = created.main_scene});
  char *mod_path = join_path(
      (HubPathPair){.src = spec.directory, .dst = "src/game_module.c"});
  if (inc_dir == NULL || src_dir == NULL || assets_dir == NULL ||
      scene_path == NULL || mod_path == NULL) {
    res = MT_ERROR_OUT_OF_MEMORY;
  } else {
    res = ensure_subdir(inc_dir);
    if (res == MT_SUCCESS)
      res = ensure_subdir(src_dir);
    if (res == MT_SUCCESS)
      res = ensure_subdir(assets_dir);
  }

  if (res == MT_SUCCESS && spec.editor_data_dir != NULL &&
      spec.editor_data_dir[0] != '\0') {
    if (!path_exists_dir(spec.editor_data_dir)) {
      res = MT_ERROR_INVALID_ARGUMENT;
    } else {
      char *sdk_src = join_path(
          (HubPathPair){.src = spec.editor_data_dir, .dst = "mathot_sdk2d.h"});
      char *sdk_dst =
          join_path((HubPathPair){.src = inc_dir, .dst = "mathot_sdk2d.h"});
      if (sdk_src == NULL || sdk_dst == NULL)
        res = MT_ERROR_OUT_OF_MEMORY;
      else if (path_exists_file(sdk_src))
        res = copy_file_safe((HubPathPair){.src = sdk_src, .dst = sdk_dst});
      free(sdk_src);
      free(sdk_dst);
      for (size_t i = 0; res == MT_SUCCESS && i < tpl->asset_count; ++i) {
        char *asrc = join_path(
            (HubPathPair){.src = spec.editor_data_dir, .dst = tpl->assets[i]});
        char *adst =
            join_path((HubPathPair){.src = assets_dir, .dst = tpl->assets[i]});
        if (asrc == NULL || adst == NULL)
          res = MT_ERROR_OUT_OF_MEMORY;
        else if (path_exists_file(asrc))
          res = copy_file_safe((HubPathPair){.src = asrc, .dst = adst});
        free(asrc);
        free(adst);
      }
    }
  }

  if (res == MT_SUCCESS) {
    MtEditorScene scene = {0};
    mt_editor_scene_init(&scene);
    for (size_t i = 0; res == MT_SUCCESS && i < tpl->info.node_count; ++i) {
      const HubNodeDef *nd = &tpl->nodes[i];
      MtEditorNode node = {
          .id = nd->id,
          .parent_id = nd->parent_id,
          .visible = nd->visible,
          .transform =
              {
                  .translation = {nd->tx, nd->ty},
                  .radians = nd->rot,
                  .scale = {nd->sx, nd->sy},
              },
      };
      if (!copy_str((HubStrCopy){
              .dst = node.name, .cap = sizeof(node.name), .src = nd->name}) ||
          !copy_str((HubStrCopy){
              .dst = node.asset, .cap = sizeof(node.asset), .src = nd->asset}))
        res = MT_ERROR_INVALID_ARGUMENT;
      else
        res = mt_editor_scene_add(&scene, node);
    }
    if (res == MT_SUCCESS)
      res = mt_editor_scene_save(&scene, scene_path);
    mt_editor_scene_free(&scene);
  }

  if (res == MT_SUCCESS)
    res = write_game_module(mod_path, tpl);

  free(inc_dir);
  free(src_dir);
  free(assets_dir);
  free(scene_path);
  free(mod_path);
  if (res != MT_SUCCESS)
    return res;
  *out = created;
  return MT_SUCCESS;
}

MtResult mt_editor_hub_copy_showcase(MtHubCopyShowcaseSpec spec,
                                     MtEditorProject *out) {
  if (spec.showcase_dir == NULL || spec.showcase_dir[0] == '\0' ||
      spec.target_dir == NULL || spec.target_dir[0] == '\0' || out == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!path_str_valid(spec.showcase_dir) || !path_str_valid(spec.target_dir) ||
      path_is_symlink(spec.showcase_dir) || path_is_symlink(spec.target_dir) ||
      !path_exists_dir(spec.showcase_dir)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const char *proj_name =
      (spec.project_name != NULL && spec.project_name[0] != '\0')
          ? spec.project_name
          : path_basename(spec.target_dir);
  MtEditorProject created = {0};
  MtResult res = mt_editor_project_create(
      (MtProjectCreateSpec){.directory = spec.target_dir, .name = proj_name},
      &created);
  if (res != MT_SUCCESS)
    return res;

  char *dst_src =
      join_path((HubPathPair){.src = spec.target_dir, .dst = "showcase_src"});
  char *inc_dir =
      join_path((HubPathPair){.src = spec.target_dir, .dst = "include"});
  char *assets_dir =
      join_path((HubPathPair){.src = spec.target_dir, .dst = "assets"});
  char *scene_path = join_path(
      (HubPathPair){.src = spec.target_dir, .dst = created.main_scene});
  if (dst_src == NULL || inc_dir == NULL || assets_dir == NULL ||
      scene_path == NULL) {
    res = MT_ERROR_OUT_OF_MEMORY;
  } else {
    res = ensure_subdir(dst_src);
    if (res == MT_SUCCESS)
      res = ensure_subdir(inc_dir);
    if (res == MT_SUCCESS)
      res = ensure_subdir(assets_dir);
  }
  size_t copied = 0;
  if (res == MT_SUCCESS) {
    res = copy_showcase_sources(
        (HubPathPair){.src = spec.showcase_dir, .dst = dst_src}, &copied);
  }
  bool has_player_asset = false;
  if (res == MT_SUCCESS && spec.editor_data_dir != NULL &&
      spec.editor_data_dir[0] != '\0' &&
      path_exists_dir(spec.editor_data_dir)) {
    char *sdk_src = join_path(
        (HubPathPair){.src = spec.editor_data_dir, .dst = "mathot_sdk2d.h"});
    char *sdk_dst =
        join_path((HubPathPair){.src = inc_dir, .dst = "mathot_sdk2d.h"});
    if (sdk_src != NULL && sdk_dst != NULL && path_exists_file(sdk_src))
      (void)copy_file_safe((HubPathPair){.src = sdk_src, .dst = sdk_dst});
    free(sdk_src);
    free(sdk_dst);
    char *psrc = join_path(
        (HubPathPair){.src = spec.editor_data_dir, .dst = "player.png"});
    char *pdst =
        join_path((HubPathPair){.src = assets_dir, .dst = "player.png"});
    if (psrc != NULL && pdst != NULL && path_exists_file(psrc) &&
        copy_file_safe((HubPathPair){.src = psrc, .dst = pdst}) == MT_SUCCESS) {
      has_player_asset = true;
    }
    free(psrc);
    free(pdst);
  }
  if (res == MT_SUCCESS) {
    MtEditorScene scene = {0};
    mt_editor_scene_init(&scene);
    MtEditorNode node = {
        .id = 1,
        .visible = true,
        .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}},
    };
    (void)copy_str((HubStrCopy){
        .dst = node.name, .cap = sizeof(node.name), .src = "ShowcasePlayer"});
    if (has_player_asset)
      (void)copy_str((HubStrCopy){.dst = node.asset,
                                  .cap = sizeof(node.asset),
                                  .src = "assets/player.png"});
    res = mt_editor_scene_add(&scene, node);
    if (res == MT_SUCCESS)
      res = mt_editor_scene_save(&scene, scene_path);
    mt_editor_scene_free(&scene);
  }

  free(dst_src);
  free(inc_dir);
  free(assets_dir);
  free(scene_path);
  if (res != MT_SUCCESS)
    return res;
  *out = created;
  return MT_SUCCESS;
}

MtResult mt_editor_hub_inspect_project(const char *directory,
                                       MtHubRecentEntry *out) {
  if (directory == NULL || !path_str_valid(directory) || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;

  MtHubRecentEntry entry = {0};
  if (!copy_str((HubStrCopy){
          .dst = entry.path, .cap = sizeof(entry.path), .src = directory})) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  (void)copy_str((HubStrCopy){.dst = entry.name,
                              .cap = sizeof(entry.name),
                              .src = path_basename(directory)});

  if (path_is_symlink(directory) || !path_exists_dir(directory)) {
    entry.health_flags = MT_HUB_WARN_MISSING_PROJECT;
    *out = entry;
    return MT_SUCCESS;
  }

  MtEditorProject proj = {0};
  const MtResult pres = mt_editor_project_open(directory, &proj);
  if (pres == MT_ERROR_IO) {
    entry.health_flags |= MT_HUB_WARN_MISSING_PROJECT;
  } else if (pres == MT_ERROR_UNSUPPORTED) {
    entry.health_flags |= MT_HUB_WARN_VERSION_MISMATCH;
  } else if (pres != MT_SUCCESS) {
    entry.health_flags |= MT_HUB_WARN_CORRUPT_PROJECT;
  } else {
    (void)copy_str((HubStrCopy){
        .dst = entry.name, .cap = sizeof(entry.name), .src = proj.name});
    (void)copy_str((HubStrCopy){.dst = entry.engine_version,
                                .cap = sizeof(entry.engine_version),
                                .src = proj.engine_version});
    if (strcmp(proj.engine_version, mt_version()) != 0)
      entry.health_flags |= MT_HUB_WARN_VERSION_MISMATCH;
  }

  char *sdk_path = join_path(
      (HubPathPair){.src = directory, .dst = "include/mathot_sdk2d.h"});
  if (sdk_path == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  if (!path_exists_file(sdk_path))
    entry.health_flags |= MT_HUB_WARN_MISSING_SDK;
  free(sdk_path);

  if (pres == MT_SUCCESS) {
    char *scene_path =
        join_path((HubPathPair){.src = directory, .dst = proj.main_scene});
    if (scene_path == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
    MtEditorScene scene = {0};
    mt_editor_scene_init(&scene);
    if (!path_exists_file(scene_path) ||
        mt_editor_scene_load(scene_path, &scene) != MT_SUCCESS) {
      entry.health_flags |= MT_HUB_WARN_MISSING_SCENE;
    } else {
      for (size_t i = 0; i < scene.count; ++i) {
        const char *asset = scene.nodes[i].asset;
        if (asset[0] == '\0')
          continue;
        if (!rel_asset_safe(asset)) {
          entry.health_flags |= MT_HUB_WARN_MISSING_ASSETS;
          continue;
        }
        char *apath = join_path((HubPathPair){.src = directory, .dst = asset});
        if (apath != NULL) {
          if (!path_exists_file(apath))
            entry.health_flags |= MT_HUB_WARN_MISSING_ASSETS;
          free(apath);
        }
      }
      build_scene_preview(&scene, &entry);
    }
    mt_editor_scene_free(&scene);
    free(scene_path);
  }

  *out = entry;
  return MT_SUCCESS;
}

MtResult mt_editor_hub_recent_load(const char *file_path,
                                   MtHubRecentList *out) {
  if (file_path == NULL || file_path[0] == '\0' || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  if (path_is_symlink(file_path))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!path_exists_any(file_path)) {
    *out = (MtHubRecentList){0};
    return MT_SUCCESS;
  }

  char *raw = NULL;
  size_t raw_len = 0;
  const MtResult rres = read_text_file(file_path, &raw, &raw_len);
  if (rres != MT_SUCCESS)
    return rres;
  for (size_t i = 0; i < raw_len; ++i) {
    if (raw[i] == '\0') {
      free(raw);
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }

  static const char kHdrV1[] = "mathot-hub-v1\n";
  static const char kHdrPrefix[] = "mathot-hub-v";
  static const char kChkPrefix[] = "checksum=";
  if (raw_len < sizeof(kHdrPrefix) - 1U ||
      strncmp(raw, kHdrV1, sizeof(kHdrV1) - 1U) != 0) {
    const bool other_ver =
        raw_len >= sizeof(kHdrPrefix) - 1U &&
        strncmp(raw, kHdrPrefix, sizeof(kHdrPrefix) - 1U) == 0;
    free(raw);
    return other_ver ? MT_ERROR_UNSUPPORTED : MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t min_len =
      (sizeof(kHdrV1) - 1U) + (sizeof(kChkPrefix) - 1U) + 17U;
  if (raw_len < min_len) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const char *cur = raw + (sizeof(kHdrV1) - 1U);
  if (strncmp(cur, kChkPrefix, sizeof(kChkPrefix) - 1U) != 0) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  cur += (sizeof(kChkPrefix) - 1U);
  const char *chk_nl = strchr(cur, '\n');
  uint64_t expected_hash = 0;
  if (chk_nl == NULL || (size_t)(chk_nl - cur) != 16U ||
      !parse_hex64(cur, 16U, &expected_hash)) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const char *body = chk_nl + 1;
  const size_t body_len = raw_len - (size_t)(body - raw);
  if (fnv1a_64(body, body_len) != expected_hash) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtHubRecentList loaded = {0};
  const char *line = body;
  while (*line != '\0') {
    const char *nl = strchr(line, '\n');
    const size_t llen = nl != NULL ? (size_t)(nl - line) : strlen(line);
    if (llen > 0) {
      const char *sep = NULL;
      for (size_t k = 0; k < llen; ++k) {
        if (line[k] == '|') {
          sep = line + k;
          break;
        }
      }
      if (sep == NULL) {
        free(raw);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      uint64_t ts = 0;
      const size_t ts_len = (size_t)(sep - line);
      const size_t plen = llen - ts_len - 1U;
      char path_buf[MT_HUB_PATH_MAX] = {0};
      if (!parse_u64(line, ts_len, &ts) ||
          !copy_bounded((HubStrCopyN){.dst = path_buf,
                                      .cap = sizeof(path_buf),
                                      .src = sep + 1,
                                      .src_len = plen}) ||
          !path_str_valid(path_buf)) {
        free(raw);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      if (loaded.count < MT_HUB_RECENT_MAX) {
        MtHubRecentEntry entry = {0};
        if (mt_editor_hub_inspect_project(path_buf, &entry) == MT_SUCCESS) {
          entry.last_opened_sec = ts;
          loaded.entries[loaded.count++] = entry;
        }
      }
    }
    if (nl == NULL)
      break;
    line = nl + 1;
  }
  free(raw);
  *out = loaded;
  return MT_SUCCESS;
}

MtResult mt_editor_hub_recent_save(const char *file_path,
                                   const MtHubRecentList *list) {
  if (file_path == NULL || file_path[0] == '\0' || list == NULL ||
      list->count > MT_HUB_RECENT_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  HubStrBuf body = {0};
  MtResult res = MT_SUCCESS;
  for (size_t i = 0; res == MT_SUCCESS && i < list->count; ++i) {
    if (!path_str_valid(list->entries[i].path)) {
      res = MT_ERROR_INVALID_ARGUMENT;
      break;
    }
    res = buf_append_u64(&body, list->entries[i].last_opened_sec);
    if (res == MT_SUCCESS)
      res = buf_append_char(&body, '|');
    if (res == MT_SUCCESS)
      res = buf_append_str(&body, list->entries[i].path);
    if (res == MT_SUCCESS)
      res = buf_append_char(&body, '\n');
  }
  if (res != MT_SUCCESS) {
    free(body.data);
    return res;
  }
  const size_t body_len = body.len;
  const uint64_t hash = fnv1a_64(body.data != NULL ? body.data : "", body_len);
  HubStrBuf full = {0};
  res = buf_append_str(&full, "mathot-hub-v1\nchecksum=");
  if (res == MT_SUCCESS)
    res = buf_append_hex64(&full, hash);
  if (res == MT_SUCCESS)
    res = buf_append_char(&full, '\n');
  if (res == MT_SUCCESS && body.data != NULL)
    res = buf_append_str(&full, body.data);
  free(body.data);
  if (res == MT_SUCCESS)
    res = write_text_atomic(
        (HubWriteSpec){.path = file_path, .text = full.data, .len = full.len});
  free(full.data);
  return res;
}

MtResult mt_editor_hub_recent_record(MtHubRecentList *list,
                                     const char *directory,
                                     uint64_t timestamp_sec) {
  if (list == NULL || directory == NULL || !path_str_valid(directory) ||
      list->count > MT_HUB_RECENT_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtHubRecentEntry entry = {0};
  const MtResult ires = mt_editor_hub_inspect_project(directory, &entry);
  if (ires != MT_SUCCESS)
    return ires;
  entry.last_opened_sec = timestamp_sec;

  size_t found = MT_HUB_RECENT_MAX;
  for (size_t i = 0; i < list->count; ++i) {
    if (strcmp(list->entries[i].path, directory) == 0) {
      found = i;
      break;
    }
  }
  if (found < list->count) {
    for (size_t i = found; i > 0; --i)
      list->entries[i] = list->entries[i - 1];
    list->entries[0] = entry;
    return MT_SUCCESS;
  }
  const size_t new_count =
      list->count < MT_HUB_RECENT_MAX ? list->count + 1U : MT_HUB_RECENT_MAX;
  for (size_t i = new_count - 1U; i > 0; --i)
    list->entries[i] = list->entries[i - 1];
  list->entries[0] = entry;
  list->count = new_count;
  return MT_SUCCESS;
}

MtResult mt_editor_hub_recent_remove(MtHubRecentList *list,
                                     const char *directory) {
  if (list == NULL || directory == NULL || !path_str_valid(directory) ||
      list->count > MT_HUB_RECENT_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0; i < list->count; ++i) {
    if (strcmp(list->entries[i].path, directory) == 0) {
      for (size_t j = i; j + 1U < list->count; ++j)
        list->entries[j] = list->entries[j + 1U];
      list->entries[--list->count] = (MtHubRecentEntry){0};
      return MT_SUCCESS;
    }
  }
  return MT_SUCCESS;
}
