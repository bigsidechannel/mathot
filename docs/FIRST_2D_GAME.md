# Your First 2D Game with Mathot

Set up a platform scene, add points on contact and run the game from a separate folder. First build Studio and Player using [Getting started](GETTING_STARTED.md). [Türkçe rehber](ILK_2D_OYUN.md)

## 1. Create a starter project

If you already created `my-first-game` in Getting started, skip to step 2. Otherwise run this command from the repository root. Use `new --list` to see all 15 templates.

```bash
python3 tools/mathot_cli.py new platformer my-first-game --name "My First Game"
```

This creates a complete project folder:

```text
my-first-game/
  project.mtproj          # Checksum-verified project manifest
  scenes/main.mtscene     # Initial 2D scene with player, ground, ledge, and goal
  assets/                 # Ready-to-use PNG sprites
  include/mathot_sdk2d.h  # Single-header C23 gameplay SDK
  src/game_module.c       # Optional C23 hot-reload gameplay script
  .vscode/                # Pre-configured VS Code tasks & clangd settings
```

## 2. Open the Project in Mathot Studio

Launch the visual editor with your project file:

```bash
# Linux / macOS
./build-gpu/mathot-editor my-first-game/project.mtproj

# Windows (from the v2.0.0 Apps or Studio release ZIP)
mathot-editor.exe my-first-game\project.mtproj
```

![Mathot Studio Obsidian Dark workspace](editor.png)

Mathot Studio is organized into four areas:

| Area | What it does |
|---|---|
| **Outliner (Left)** | Lists every object (node) in the current scene (`Player`, `Ground`, `Ledge`, `Goal`). |
| **Viewport (Center)** | Interactive 2D canvas. Pan with middle-drag or `Space + Drag`; zoom with mouse wheel. |
| **Inspector (Right)** | Shows name, position, rotation, scale, visibility, and sprite asset of the selected node. |
| **Content Drawer & Rules (Bottom)** | Browse `assets/`, inspect diagnostics (`Shift+F7`), and define no-code gameplay rules. |

## 3. Edit the Scene

Try these core shortcuts in the Viewport:

- Select a node in the **Outliner** or click it directly in the **Viewport**.
- Press **`W`** (Move), **`E`** (Rotate), or **`R`** (Scale) to switch transform gizmos.
- Press **`F2`** to rename the selected node, **`F3`** to jump to its transform fields.
- Press **`Ctrl+Z`** / **`Ctrl+Y`** to undo or redo any change.
- Press **`Ctrl+S`** to save `scenes/main.mtscene`.

## 4. Add Gameplay Rules (No Code Required)

Open the **Rules** tab in the bottom drawer to add game behavior visually:

![Mathot Studio Rules counter](editor-kural-sayaci.png)

1. Click **Collide → Score** to award `+10` points when `Player` touches `Goal` or `Crate`.
2. Click **Collide → Audio** to trigger a sound cue on contact.
3. Click **Collide → Collect** to hide collected items automatically.

![Mathot Studio contact score rule](editor-temas-puani.png)

Press **`F5`** at any time to enter **Play Mode** directly inside Studio, and press **`F5`** again to return to editing.

## 5. Run Standalone & Package Your Game

Once your scene plays as expected, run it in the lightweight standalone player:

```bash
./build-gpu/mathot-player --project my-first-game
```

To package the game on Linux, run this from the repository root.

```bash
python3 tools/mathot_cli.py package game --target linux --project my-first-game \
  --player build-gpu/mathot-player --editor-data build-gpu/editor-data \
  --name my-first-game --out dist
```

Extract the `.tar.gz` archive from `dist/` into an empty directory. Enter the game folder and run `./oyna.sh --smoke-frames 60`. Look for `PLAYER_PROJECT_OK`, then play with `./oyna.sh`.

For Windows use `--target windows`, the Windows Player executable and `--sdl-dll` with the path to `SDL3.dll`. Extract the whole ZIP and launch `oyna.bat`.

## 6. Next Steps

- **Write custom C23 gameplay logic:** Follow the [C23 SDK & VS Code Guide](C23_SDK_VSCODE.md) to edit `src/game_module.c` with hot-reload.
- **Study full showcase games:** Explore [`showcase/star_courier/`](../showcase/star_courier/README.md) (top-down + WebAssembly), [`showcase/sky_jumper/`](../showcase/sky_jumper/README.md) (platformer), and [`showcase/nova_swarm/`](../showcase/nova_swarm/README.md) (bullet-hell).
- **Explore the full C23 API:** See [`docs/API.md`](en/API.md) or the online documentation site.
