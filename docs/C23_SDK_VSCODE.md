# C23 gameplay SDK and VS Code

Build a module that adds one point when you press a key. Studio and Player pass in the same [`mathot_sdk2d.h`](../assets/editor/mathot_sdk2d.h) interface. The module needs a C compiler and the project’s copy of that header.

[Türkçe rehber](C23_SDK_VSCODE_TR.md) · [Getting started](GETTING_STARTED.md) · [Studio and Player](../apps/studio/README.md)

## 1. Create a test project

Run the commands at the Mathot repository root. Use an empty destination.

```bash
python3 tools/mathot_cli.py new topdown my-game
cd my-game
```

Open the `my-game` folder in VS Code. The generated `.vscode/settings.json` and `compile_flags.txt` point completion tools such as clangd at `include/`. Use `Ctrl+Shift+B` for the **Build Mathot C23 Module** task.

## 2. Write the module

Replace the contents of `src/game_module.c` in the new test project with the following example. Save a copy of your code first if you are working in an existing project.

```c
#include "mathot_sdk2d.h"
#include <string.h>

static unsigned jumps;

static bool init(void *ctx) {
  const MtSdk2D *sdk = ctx;
  jumps = 0;
  return sdk && sdk->abi_version == MT_SDK2D_ABI_V1;
}

static void step(void *ctx, float dt) {
  (void)dt;
  MtSdk2D *sdk = ctx;
  if (sdk && sdk->input_pressed && sdk->input_pressed(sdk, "Jump")) {
    ++jumps;
    if (sdk->score_add)
      sdk->score_add(sdk, 1);
  }
}

static size_t save(void *ctx, void *data, size_t capacity) {
  (void)ctx;
  if (!data || capacity < sizeof jumps)
    return 0;
  memcpy(data, &jumps, sizeof jumps);
  return sizeof jumps;
}

static bool restore(void *ctx, const void *data, size_t size) {
  if (!ctx || !data || size != sizeof jumps)
    return false;
  memcpy(&jumps, data, size);
  return true;
}

#ifdef _WIN32
__declspec(dllexport)
#endif
const MtHotModuleApi *mathot_hot_module_api(void) {
  static const MtHotModuleApi api = {
      .abi_version = MT_SDK2D_ABI_V1,
      .on_init = init,
      .on_step = step,
      .on_save_state = save,
      .on_restore_state = restore,
  };
  return &api;
}
```

Press **Space** once to trigger `Jump` and add a point. Holding the key keeps the action down without adding more points. The `jumps` counter demonstrates how to carry module state across a reload.

| Callback | Purpose |
|---|---|
| `on_init` | Check the SDK version and initialize the game state. |
| `on_step` | Run one fixed step with `dt` in seconds. |
| `on_save_state` | Write state into the supplied buffer before a swap and return the byte count. |
| `on_restore_state` | Check the size and restore saved state in the replacement module. |

The host passes `MtSdk2D *` as `ctx`. Keep gameplay variables inside your module. Save values without pointers. The reload buffer holds at most 4096 bytes.

## 3. Compile and test

Run the following in the project directory on Linux. GCC 13 and some other compilers spell the C23 mode `-std=c2x`. On macOS replace `-shared -fPIC` with `-dynamiclib` and keep the `game_module.so` filename expected by Player.

```bash
mkdir -p scripts
cc -std=c2x -O2 -Wall -Wextra -Werror -shared -fPIC -Iinclude src/game_module.c -o scripts/game_module.so
```

On Windows use a Visual Studio Developer Command Prompt.

```bat
if not exist scripts mkdir scripts
cl /std:clatest /O2 /W4 /LD /Iinclude src\game_module.c /Fe:scripts\game_module.dll
```

On Linux this command runs 60 frames. Look for `PLAYER_PROJECT_OK`. Omit `--smoke-frames 60` to try the key yourself.

```bash
../build-gpu/mathot-player --project . --smoke-frames 60
```

## 4. Reload inside Studio

1. Choose **Init C23** under **Systems → C23**. The status shows the source path. New starters use `src/game_module.c` and `include/mathot_sdk2d.h`. An existing `scripts/game_module.c` takes precedence. Studio creates that file only when neither source exists.
2. Click **Build & Reload**. Studio runs `cc`, `clang` or `gcc` and publishes the library under `scripts/`. Start Play with **F5**. Press and release **Space** twice. The score should be `2`.
3. Turn on **Watch**. Change `score_add(sdk, 1)` to `score_add(sdk, 5)` and save. After the module reloads, press **Space** once more. The score should reach `7`.
4. If compilation, initialization or state transfer fails, the current module keeps running. After an intentional state format change use **Unload** before building again.

Use **Unload** to disconnect the module. If loading fails, check the library name in `scripts/`, its `mathot_hot_module_api` export, the ABI version and the compiler output. Only run native modules from projects you trust.

## 5. Explore the SDK

| Category | Examples |
|---|---|
| Nodes | `node_find`, `node_get_pos`, `node_set_pos`, `node_set_visible` |
| Input | `input_held`, `input_pressed`, `input_released`, `input_axis2d` |
| Tilemap and navigation | `tile_is_solid`, `nav_step_towards` |
| Camera and effects | `camera_shake`, `camera_follow`, `particles_burst` |
| Audio and state | `audio_cue`, `fsm_trigger`, `fsm_state` |
| UI and score | `ui_set_text`, `ui_set_value`, `score_add`, `score_get`, `switch_scene`, `log_info` |

Default action names are case sensitive. Use `MoveLeft` and `MoveRight` on the horizontal axis and `MoveDown` and `MoveUp` on the vertical axis.
