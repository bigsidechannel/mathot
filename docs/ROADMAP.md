# Mathot 2.0 Roadmap & Architecture

Mathot is a pure **C23 2D game engine** with an integrated visual Studio (`apps/studio/`), standalone Player (`apps/player/`), and multi-platform packaging (Linux, Windows, macOS, WebAssembly/Itch.io).

## Current Architecture (2.0.0)

| Layer | Location | Responsibility |
| --- | --- | --- |
| Core Engine (Pure C23) | `include/mathot/`, `src/` | 2D math, physics (AABB, circle, SAT polygons, raycast, swept CCD, spring & distance joints, one-way platforms in `physics2.h`), particles, tilemap, animation, audio/DSP, i18n, UI, save/migration, replay/netsim, Mathot Script compiler + VM (`script_vm.h`), core 2D runtime (`runtime2d.h`), and pure C23 software 2D renderer (`soft2d.h`). |
| Shared Game Runtime | `src/game_runtime/` | Single shared runtime library (`mathot_studio_runtime`) used by both `mathot-editor` and `mathot-player`. |
| Desktop GPU Renderer | `src/renderer/vulkan/` | Pure C23 Vulkan 1.3 (`alloc.c`) + SDL3 desktop sprite, 2D dynamic lighting, and post2d renderer. |
| Web / CPU Renderer | `src/renderer/soft2d/` | Zero-dependency C23 RGBA8 software renderer (CPU headless + WebAssembly Canvas2D `putImageData`). |
| Headless Editor Core | `src/editor/` | Isolated project, scene, tools, logic, and runtime data model (`mathot_editor_core`). |
| Studio & Player Apps | `apps/studio/`, `apps/player/` | Visual 2D editor and standalone game runner. |
| Showcase Games | `showcase/` | 3 playable 2D genres: `star_courier` (top-down action + WASM), `sky_jumper` (platformer), and `nova_swarm` (bullet-hell arena). |
| Unified CLI | `tools/mathot_cli.py` | Single entry point for checks, studio suites, packaging, atlas, and Colab workflows. |

## Milestones

- **2.0.0 (Code Complete — Pending Final Physical Hardware/Human RC Sign-off):** Pure C23 2D core (3D & C++/VMA removed), pure C23 Vulkan allocator + 2D dynamic lighting shaders, single `src/game_runtime/`, isolated editor core & clean public SDK, unified `tools/mathot_cli.py`, hardened `runtime2d` / `soft2d` / `script_vm` / `physics2` (CCD, raycast, SAT polygons, spring joints, one-way platforms), 3-genre `showcase/` games, Linux/Windows/macOS/WebAssembly CI pipelines.
- **2.1.x (Next):** Mobile (Android/iOS) export templates and post-2.0 ecosystem expansions.
