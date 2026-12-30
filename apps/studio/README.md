# Mathot Studio & Player

`apps/studio/` contains the visual 2D editor (`mathot-editor`) and shared gameplay runtime (`mathot_studio_runtime`), while `apps/player/` contains the standalone runner (`mathot-player`). Headless editor data models and serialization live in [`src/editor/`](../../src/editor/README.md).

## Module Structure

- **Headers:** `studio.h` (umbrella), `studio_types.h` (data types), `studio_api.h` (declarations), `engine_systems.h` (gameplay systems), `editor_internal.h` (editor-only internals).
- **Shared Runtime (`mathot_studio_runtime`):** `sim.c`, `sim_anim.c`, `sim_timeline.c`, `sim_lighting.c`, `world.c`, `library.c`, `atlas.c`, `input_actions.c`, `gamepad.c`, `game_ui.c`, `audio_mixer.c`, `camera2d.c`, `tile_phys_adv.c`, `particles_mat.c`, `fsm_save.c`, `nav_anim_adv.c`, `hot_reload.c`, `ai_script.c`, `asset_pipeline.c`, `live_debug.c`, `export_pak.c`.
- **Editor UI (`mathot-editor` only):** `editor.c`, `workspace.c`, `commands.c`, `commands_selection.c`, `input_events.c`, `input_activate.c`, `panels.c`, `hierarchy_panel.c`, `inspector_panel.c`, `drawer.c`, `drawer_tabs.c`, `gizmo.c`, `gizmo_draw.c`, `view.c`, `outliner.c`, `widgets.c`, `persistence.c`, `package.c`.
- **Tests:** Isolated in `tests/studio/` (`39+` suites, runnable via `python3 tools/mathot_cli.py studio <suite> <mathot-editor>`).
- **C23 Gameplay SDK:** Canonical single-source header at [`assets/editor/mathot_sdk2d.h`](../../assets/editor/mathot_sdk2d.h).

## Core Shortcuts

- **Viewport:** Middle-drag / Space+drag to pan, scroll to zoom, `W/E/R` for Move/Rotate/Scale gizmos, `Ctrl+Z` / `Ctrl+Y` for Undo/Redo, `F5` to Play/Stop.
- **Diagnostics & Keyboard:** `Shift+F7` opens Diagnostics, `Enter` jumps to the offending node, `F2`/`F3` edit name/transform, `Shift+F3` repairs missing assets.
- **Player CLI:** `mathot-player --project <dir> [--load-save <slot>] [--replay <file>]`.

## Historical Notes

Detailed 1.x milestone logs and acceptance transcripts are archived in [`docs/archive/STUDIO_1X_NOTES.md`](../../docs/archive/STUDIO_1X_NOTES.md).
