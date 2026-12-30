# Mathot Studio & Player

`apps/studio/` contains the visual 2D editor (`mathot-editor`) and shared gameplay runtime (`mathot_studio_runtime`), while `apps/player/` contains the standalone runner (`mathot-player`). Headless editor data models and serialization live in [`src/editor/`](../../src/editor/README.md).

## Module Structure

- **Headers:** `studio.h` (umbrella), `studio_types.h` (data types), `studio_api.h` (declarations), `engine_systems.h` (gameplay systems), `editor_internal.h` (editor-only internals).
- **Shared Runtime (`mathot_studio_runtime`):** `sim.c`, `sim_anim.c`, `sim_timeline.c`, `sim_lighting.c`, `world.c`, `library.c`, `atlas.c`, `input_actions.c`, `gamepad.c`, `game_ui.c`, `audio_mixer.c`, `camera2d.c`, `tile_phys_adv.c`, `particles_mat.c`, `fsm_save.c`, `nav_anim_adv.c`, `hot_reload.c`, `ai_script.c`, `asset_pipeline.c`, `live_debug.c`, `export_pak.c`.
- **Editor UI (`mathot-editor` only):** `editor.c`, `hub_ui.c`, `script_ui.c`, `palette_ui.c`, `workspace.c`, `commands.c`, `commands_selection.c`, `input_events.c`, `input_activate.c`, `panels.c`, `hierarchy_panel.c`, `inspector_panel.c`, `drawer.c`, `drawer_tabs.c`, `gizmo.c`, `gizmo_draw.c`, `view.c`, `outliner.c`, `widgets.c`, `persistence.c`, `package.c`.
- **Tests:** Isolated in `tests/studio/` (`39+` suites, runnable via `python3 tools/mathot_cli.py studio <suite> <mathot-editor>`).
- **C23 Gameplay SDK:** Canonical single-source header at [`assets/editor/mathot_sdk2d.h`](../../assets/editor/mathot_sdk2d.h).

## Core Shortcuts

- **Project Hub:** Opens on launch without arguments (or `--hub` / `Ctrl+Shift+H` / `File -> Project Hub...`); lists recent projects with mini scene previews and SDK/version warnings, 15 genre starter templates, and 3 showcase quick-clones.
- **Viewport:** Middle-drag / Space+drag to pan, scroll to zoom, `W/E/R` for Move/Rotate/Scale gizmos, `Ctrl+Z` / `Ctrl+Y` for Undo/Redo, `F5` to Play/Stop.
- **Script 2.0 Editor & Debugger:** `Ctrl+Shift+S` (or `Tools -> Script Editor` / `--script-editor` / `Systems -> C23 -> Script 2.0`); Piece-Table UTF-8 editor with syntax highlighting, Find/Replace, atomic save (`Ctrl+S`), incremental compile, breakpoints (`F9` or gutter click), Run (`F5`), Step Over/Into/Out (`F10`/`F11`/`Shift+F11`), live Call Stack/Locals watch, and clickable Console/Diagnostics jump-to-line.
- **Command Palette:** `Ctrl+K` (or `Edit -> Command Palette...`) fuzzy-searches across Commands (`>`), Scene Nodes (`@`), Assets (`#`), Settings (`,`), and Help (`?`).
- **Diagnostics & Keyboard:** `Shift+F7` opens Diagnostics, `Enter` jumps to the offending node, `F2`/`F3` edit name/transform, `Shift+F3` repairs missing assets.
- **Player CLI:** `mathot-player --project <dir> [--load-save <slot>] [--replay <file>]`.

## Historical Notes

Detailed 1.x milestone logs and acceptance transcripts are archived in [`docs/archive/SUMMARY_1X.md`](../../docs/archive/SUMMARY_1X.md).
