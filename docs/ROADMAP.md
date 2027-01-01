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

## Current focus

The [2.1 program](atlas/studio.svg) starts with an empty runtime and general gameplay variables, events and HUD bindings. Texture sampling and mipmaps can proceed independently. Studio then uses these systems for a standalone Project Hub and a consistent editing workflow. The final phase targets a single engine download per desktop platform, samples in [Yörünge Lab](https://github.com/bigsidechannel/yorunge-lab) and English documentation on Pages.

The [architecture decisions](kararlar/006-profesyonel-studio.md) describe the target design. The [delivery queue](DALGA_KUYRUGU.md) records implementation and verification separately.

## Milestones

- **2.0.0 (Released Stable):** Pure C23 2D core (3D & C++/VMA removed), pure C23 Vulkan allocator + 2D dynamic lighting shaders, single `src/game_runtime/`, isolated editor core & clean public SDK, unified `tools/mathot_cli.py`, hardened `runtime2d` / `soft2d` / `script_vm` / `physics2` (CCD, raycast, SAT polygons, spring joints, one-way platforms), 3-genre `showcase/` games, starter project templates (`mathot_cli.py new`), and Linux/Windows/macOS/WebAssembly CI pipelines.
- **2.1.x (Studio & Engine Professionalization):** Game-independent runtime, texture quality, unified desktop distribution, standalone Studio Project Hub, built-in lightweight Mathot Script editor & debugger/LSP, 16/47-bit Blob Auto-Tiling, hex/isometric grids, 12 genre starter kits, and live `.aseprite` / LDtk / Tiled bridges.
- **2.2.x (Next-Gen 2D Rendering, Animation & VFX):** Declarative 2D Render Graph, bindless indirect sprite batching (250k+ sprites @ 60 FPS), SDF + Jump-Flooding soft 2D shadows, PBR-2D normal/roughness maps, HDR post-processing, 2D skeletal/IK/skinned-mesh animation, and Vulkan Compute GPU particles.
- **2.3.x (Deep Mechanics, Interactive Audio & Typography):** Full sequential-impulse joint solver, destructible 2D terrain & fluids, cross-ISA deterministic physics, beat-synced interactive music & C23 DSP chain, branching narrative/dialogue engine, and MSDF rich-text UI with full accessibility/i18n 2.0.
- **2.4.x (Data-Oriented Scale & Observability):** Pure-C23 archetype/SoA 2D ECS, work-stealing fiber job graph, zero-hitch open-world chunk streaming, incremental asset cooker + `.pak v2` (LZ4/Zstd/mmap), and built-in CPU/GPU flamegraph profiler.
- **2.5.x (Universal Publishing & Modding):** One-click Studio export templates for WebGPU/WASM, Android, iOS, macOS Universal, Linux Flatpak/AppImage, Steam Deck / C-ABI store bridges, and sandboxed player modding.
- **3.0.x+ (Rollback Multiplayer, Time-Travel, Agent-Native & HD-2D):** GGPO-style deterministic rollback netcode + headless dedicated server, frame-by-frame time-travel debugger, built-in MCP automation server, and optional 2.5D depth/perspective (*HD-2D*) layer.

The [live goal inventory](atlas/HEDEFLER.md) tracks each unique goal with a delivered package. Regenerate the [README charts](atlas/README.md) whenever goals or delivery states change. For acceptance requirements, see [`docs/GELECEK_HEDEFLERI.md`](GELECEK_HEDEFLERI.md).
