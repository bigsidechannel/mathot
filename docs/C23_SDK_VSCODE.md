# C23 Gameplay SDK & VS Code Setup

Mathot Studio focuses on visual scene editing and no-code Rules. When you want full programmatic control, write gameplay code in **pure C23** using your favorite external IDE (such as **VS Code**, **CLion**, or **Neovim**) and load it into Studio with hot-reload via [`mathot_sdk2d.h`](../assets/editor/mathot_sdk2d.h).

> **Türkçe özet:** Mathot Studio içinde ayrı bir kod editörü yerine harici IDE (ör. VS Code) + `mathot_sdk2d.h` C23 SDK'sı ve sıcak yeniden yükleme (`hot-reload`) kullanılır.

## 1. How `mathot_sdk2d.h` Works

Every gameplay module is a small shared library (`.so` on Linux, `.dll` on Windows, `.dylib` on macOS) that exports a single `MtHotModuleApi` table with four callbacks:

- `on_init(void *ctx)` — runs once when the module loads.
- `on_step(void *ctx, float dt)` — runs every fixed gameplay frame.
- `on_save_state(void *ctx, void *buf, size_t cap)` — serializes your module state right before hot-reload.
- `on_restore_state(void *ctx, const void *buf, size_t len)` — restores your state immediately after the new binary loads.

Because `mathot_sdk2d.h` is a single self-contained header, your gameplay module needs **zero internal engine headers** and compiles in milliseconds.

## 2. Minimal C23 Gameplay Module

When you run `python3 tools/mathot_cli.py new topdown my-game`, Mathot generates a ready-to-compile `src/game_module.c`:

```c
#include "mathot_sdk2d.h"
#include <stdint.h>
#include <string.h>

typedef struct {
  MtSdk2D *sdk;
  uint64_t player_id;
  float speed;
} GameState;

static bool game_on_init(void *user_ctx) {
  GameState *g = (GameState *)user_ctx;
  g->player_id = g->sdk->node_find(g->sdk, "Player");
  g->speed = 220.0F;
  g->sdk->log_info(g->sdk, "Game module initialized.");
  return g->player_id != 0U;
}

static void game_on_step(void *user_ctx, float dt) {
  GameState *g = (GameState *)user_ctx;
  const MtSdkVec2 axis =
      g->sdk->input_axis2d(g->sdk, "move_left", "move_right", "move_up", "move_down");
  MtSdkVec2 pos = g->sdk->node_get_pos(g->sdk, g->player_id);
  pos.x += axis.x * g->speed * dt;
  pos.y += axis.y * g->speed * dt;
  g->sdk->node_set_pos(g->sdk, g->player_id, pos);
}

static size_t game_on_save_state(void *user_ctx, void *buf, size_t cap) {
  const GameState *g = (const GameState *)user_ctx;
  if (cap < sizeof(g->speed)) {
    return 0U;
  }
  memcpy(buf, &g->speed, sizeof(g->speed));
  return sizeof(g->speed);
}

static bool game_on_restore_state(void *user_ctx, const void *buf, size_t len) {
  GameState *g = (GameState *)user_ctx;
  if (len != sizeof(g->speed)) {
    return false;
  }
  memcpy(&g->speed, buf, sizeof(g->speed));
  return true;
}

MtHotModuleApi mathot_game_api(void) {
  return (MtHotModuleApi){
      .abi_version = MT_SDK2D_ABI_V1,
      .on_init = game_on_init,
      .on_step = game_on_step,
      .on_save_state = game_on_save_state,
      .on_restore_state = game_on_restore_state,
  };
}
```

## 3. Compile Your Module

```bash
# Linux
cc -std=c23 -O2 -Wall -Wextra -Werror -shared -fPIC -Iinclude src/game_module.c -o build/game_module.so

# macOS
clang -std=c23 -O2 -Wall -Wextra -Werror -dynamiclib -Iinclude src/game_module.c -o build/game_module.dylib

# Windows (MSVC Developer Prompt)
cl /std:clatest /O2 /W4 /LD /Iinclude src\game_module.c /Fe:build\game_module.dll
```

## 4. VS Code Setup (Pre-Configured by `mathot_cli.py new`)

Every project created with `python3 tools/mathot_cli.py new` includes:

- **`.vscode/settings.json`**: Points `clangd` / C IntelliSense to `include/` with C23 mode.
- **`.vscode/tasks.json`**: Adds a **`Build Mathot C23 Module`** task bound to **`Ctrl+Shift+B`** so you can edit code in VS Code, press `Ctrl+Shift+B`, and watch Mathot Studio reload your module without losing scene state.

Recommended VS Code extensions:

1. **`llvm-vs-code-extensions.vscode-clangd`** (fast C23 completion, go-to-definition, diagnostics)
2. **`ms-vscode.cmake-tools`** (if you also build the full Mathot engine from source)

## 5. Available `MtSdk2D` Subsystems

| Category | Key Functions |
|---|---|
| **Scene & Nodes** | `node_count`, `node_find`, `node_get_pos`, `node_set_pos`, `node_set_rot`, `node_set_scale`, `node_set_visible` |
| **Input** | `input_held`, `input_pressed`, `input_released`, `input_axis2d` |
| **Tilemap & A\*** | `tile_is_solid`, `nav_step_towards` |
| **Camera & FX** | `camera_shake`, `camera_follow`, `particles_burst` |
| **Audio & FSM** | `audio_cue`, `fsm_trigger`, `fsm_state` |
| **UI, Score & Scenes** | `ui_set_text`, `ui_set_value`, `score_add`, `score_get`, `switch_scene`, `log_info` |
