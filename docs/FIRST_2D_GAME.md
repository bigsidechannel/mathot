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

## 4. Move the player and collect the crystal

Look for `Player` on the left and the `Goal` crystal at the top right. This is the new scene in the standalone Player.

![Robot and crate on the ground below a crystal on a ledge](first-game-start.png)

### Use visual rules without code

1. Select `Player` in the **Outliner** and open **Rules** in the bottom drawer.
2. Click **+ Move** once to enable movement on both axes with the arrow keys or WASD.
3. Click **+ Score**. Check the rule lists `Player` and `Goal`. Studio picks the last object other than the source as the target. In this template that is `Goal`.
4. Add **+ Collect** to hide the crystal on first contact. If you have imported a WAV file, add **+ Audio** to play it on contact.
5. Save with **Ctrl+S**. Press **F5** to play. Move right and up to the crystal. The score should reach `10`. Press **F5** again to edit. Starting a new preview resets the crystal and player.

### Jump with the starter C23 module

Try this second path in a fresh project before adding rules. Combining both methods moves your player twice. You need `cc`, `clang` or `gcc` on your path.

1. In **Systems → C23**, click **Build & Reload**. Studio compiles `src/game_module.c`.
2. Press **F5**. Walk toward the crate with **D** or the right arrow. As you pass the crate, hold right and press **Space** to jump.
3. Land on the ledge and touch the crystal. The score rises to `10` once. Use the [C23 SDK guide](C23_SDK_VSCODE.md) to customize movement.

![Robot on the upper platform with ten points after collecting the crystal](first-game-finish.png)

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
- **Study full showcase games:** Explore [Star Courier](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/star_courier) (top-down + WebAssembly), [Sky Jumper](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/sky_jumper) (platformer), and [Nova Swarm](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/nova_swarm) (bullet-hell) in Yörünge Lab.
- **Explore the full C23 API:** See [`docs/API.md`](en/API.md) or the online documentation site.
