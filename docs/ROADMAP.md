# Mathot 2.0 Roadmap & Architecture

Mathot is a pure **C23 2D game engine** with an integrated visual Studio (`apps/studio/`), standalone Player (`apps/player/`), and multi-platform packaging (Linux, Windows, macOS, WebAssembly/Itch.io).

## Current Architecture (2.0.0)

| Layer | Location | Responsibility |
| --- | --- | --- |
| Core Engine (Pure C23) | `include/mathot/`, `src/` | 2D math, physics (AABB, circle, SAT polygons, raycast, swept CCD, spring & distance joints, one-way platforms), particles, tilemap, animation, audio/DSP, i18n, UI, save/migration, replay/netsim, Mathot Script compiler + VM (`script_vm.h`), core 2D runtime (`runtime2d.h`), and pure C23 software 2D renderer (`soft2d.h`). |
| Desktop GPU Renderer | `src/renderer/vulkan/` | Vulkan 1.3 + SDL3 desktop sprite/post2d renderer. |
| Web / CPU Renderer | `src/renderer/soft2d/` | Zero-dependency C23 RGBA8 software renderer (CPU headless + WebAssembly Canvas2D `putImageData`). |
| Headless Editor Core | `src/editor/` | Project, scene, tools, logic, and runtime data model. |
| Studio & Player Apps | `apps/studio/`, `apps/player/` | Visual 2D editor and standalone game runner. |
| Showcase Game | `showcase/star_courier/` | 3-sector playable 2D action-platformer built on Mathot 2.0 (native CTest + WebAssembly). |
| Unified CLI | `tools/mathot_cli.py` | Single entry point for checks, studio suites, packaging, atlas, and Colab workflows. |

## Milestones

- **2.0.0 (Completed):** Pure 2D core (3D modules removed), modularized `apps/studio/` and `tests/studio/`, unified `tools/mathot_cli.py`, `runtime2d` core, upgraded `physics2_ext` (CCD, raycast, SAT polygons, spring joints, one-way platforms), Mathot Script compiler + host C bindings, pure C23 `soft2d` renderer for CPU/WASM, 3-sector Star Courier showcase, macOS ARM64 & WebAssembly CI pipelines.
- **2.1.x (Next):** Hardware GPU verification on physical Windows/macOS/Linux drivers, live gamepad ergonomics, and mobile (Android/iOS) export templates.
