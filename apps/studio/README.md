# Mathot Studio & Player

[Türkçe rehber](../../docs/STUDYO.md) · [Getting started](../../docs/GETTING_STARTED.md) · [C23 SDK](../../docs/C23_SDK_VSCODE.md)

`apps/studio/` contains the visual 2D editor (`mathot-editor`) and shared gameplay runtime (`mathot_studio_runtime`), while `apps/player/` contains the standalone runner (`mathot-player`). Headless editor data models and serialization live in [`src/editor/`](../../src/editor/README.md).

## Module Structure

- **Headers:** `studio.h` (umbrella), `studio_types.h` (data types), `studio_api.h` (declarations), `engine_systems.h` (gameplay systems), `editor_internal.h` (editor-only internals).
- **Shared Runtime (`mathot_studio_runtime`):** `sim.c`, `sim_anim.c`, `sim_timeline.c`, `sim_lighting.c`, `world.c`, `library.c`, `atlas.c`, `input_actions.c`, `gamepad.c`, `game_ui.c`, `audio_mixer.c`, `camera2d.c`, `tile_phys_adv.c`, `particles_mat.c`, `fsm_save.c`, `nav_anim_adv.c`, `hot_reload.c`, `ai_script.c`, `asset_pipeline.c`, `live_debug.c`, `export_pak.c`.
- **Editor UI (`mathot-editor` only):** `editor.c`, `hub_ui.c`, `script_ui.c`, `palette_ui.c`, `workspace.c`, `commands.c`, `commands_selection.c`, `input_events.c`, `input_activate.c`, `panels.c`, `hierarchy_panel.c`, `inspector_panel.c`, `drawer.c`, `drawer_tabs.c`, `gizmo.c`, `gizmo_draw.c`, `view.c`, `outliner.c`, `widgets.c`, `persistence.c`, `package.c`.
- **Tests:** Isolated in `tests/studio/` (`39+` suites, runnable via `python3 tools/mathot_cli.py studio <suite> <mathot-editor>`).
- **C23 Gameplay SDK:** Canonical single-source header at [`assets/editor/mathot_sdk2d.h`](../../assets/editor/mathot_sdk2d.h).

## Core Shortcuts

- **Project Hub:** Opens on launch without arguments (or `--hub` / `Ctrl+Shift+H` / `File -> Project Hub...`); lists recent projects with mini scene previews and SDK/version warnings, 15 genre starter templates, and 3 showcase quick-clones.
- **Viewport:** Middle-drag / Space+drag to pan, scroll to zoom, `W/E/R` for Move/Rotate/Scale gizmos, `Ctrl+Z` / `Ctrl+Y` for Undo/Redo, `Space` to Play/Stop.
- **Script 2.0 Editor & Debugger:** `Ctrl+Shift+S` (or `Tools -> Script Editor` / `--script-editor` / `Systems -> C23 -> Script 2.0`); Piece-Table UTF-8 editor with syntax highlighting, Find/Replace, atomic save (`Ctrl+S`), incremental compile, breakpoints (`F9` or gutter click), Run (`F5`), Step Over/Into/Out (`F10`/`F11`/`Shift+F11`), live Call Stack/Locals watch, and clickable Console/Diagnostics jump-to-line.
- **Rules ↔ Script 2.0 Bridge:** In the Rules tab, **+ Script** adds a `mathot-rules-v2` script-call rule (`SR_ACT_CALL_SCRIPT`), and **-> Script** converts the current rules into Script 2.0 (`scripts/rules_generated.mt2`) and opens it in the Script Editor.
- **Command Palette:** `Ctrl+K` (or `Edit -> Command Palette...`) fuzzy-searches across Commands (`>`), Scene Nodes (`@`), Assets (`#`), Settings (`,`), and Help (`?`).
- **Keyboard navigation.** Press `Ctrl+Tab` to enter the visible controls. Use `Tab` and `Shift+Tab` to move in either direction, `Enter` to activate and `Esc` to leave. In the Hub, an empty scene or a dialog, `Tab` enters controls directly. In a populated scene, plain `Tab` follows the Outliner. A double outline marks focus. Disabled controls have a diagonal notch and cannot be activated. Press `Enter` on a sprite to place it at the center of the viewport.
- **Diagnostics & Keyboard:** `Shift+F7` opens Diagnostics, `Enter` jumps to the offending node, `F2`/`F3` edit name/transform, `Shift+F3` repairs missing assets.
- **Player CLI:** `mathot-player --project <dir> [--load-save <slot>] [--replay <file>]`.

## Import an LDtk or Tiled map

1. Open a scene and stop Play. Drop an `.ldtk`, `.tmj` or `.tsx` file on Studio,
   or press `Ctrl+K` and choose **Import Map...**. Keep dependencies under
   the main file's folder. A standalone TSX opens as a sheet of tiles.
2. Keep editing in LDtk or Tiled. The scene watches the source and its
   referenced level, tileset and PNG files. Studio keeps your painted tiles
   and native nodes on top. A partial save or a missing image leaves the
   previous map intact.
3. Search `@Lantern` or `@Lantern coins` in the command palette. Rows marked
   **MAP** show the imported entity and its typed fields. Press Enter to
   center the camera on it. Edit these fields in the source editor.
4. Use **Pause Map Watch**, **Resume Map Watch**, **Remove Imported Map** or
   **Restore Previous Map** in the command palette. Restore keeps one previous
   revision and pauses the live link so a new disk change cannot overwrite it.
5. Save the scene to write a `.mtmap` companion file. Copy it with the scene.
   The standalone player and `.pak` exports use the embedded map and images.
   After reopening, import the original file again to resume watching it.

Use orthogonal Tiled maps with a regular PNG sheet, or LDtk levels with
tiles, IntGrid and entities. Use **Walls**, **Collision** or **Solid** for a
collision layer. An LDtk IntGrid value of zero is empty. Tiled tileset
collision rectangles inherit tile flips. Solid shapes must be axis-aligned
rectangles. Export Tiled data as a JSON array or Base64 with optional zlib or
gzip compression. The [headless importer](../../src/editor/README.md) lists
the limits and supported formats.

Run the end-to-end check on a Vulkan display with both executables.

```bash
python3 tools/mathot_cli.py studio map-import \
  build-night-normal/mathot-editor build-night-normal/mathot-player \
  --shots-dir build-night-normal/map-shots
```

## Historical Notes

Detailed 1.x milestone logs and acceptance transcripts are archived in [`docs/archive/SUMMARY_1X.md`](../../docs/archive/SUMMARY_1X.md).
