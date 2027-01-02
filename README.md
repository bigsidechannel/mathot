# Mathot 2D Engine

**Mathot** is a pure-2D, C23 game engine and visual studio built on SDL3 and Vulkan 1.3, focused on taking a 2D game from an empty project to standalone Linux, Windows, macOS, and WebAssembly (Itch.io) builds.

[Getting Started](docs/GETTING_STARTED.md) · [First 2D Game](docs/FIRST_2D_GAME.md) · [C23 SDK & VS Code](docs/C23_SDK_VSCODE.md) · [Studio Guide](apps/studio/README.md) · [Roadmap & Future Vision](docs/GELECEK_HEDEFLERI.md) · [Contributing](CONTRIBUTING.md) · [Changelog](CHANGELOG.md) · [Internal Docs (TR)](docs/README.md)

[English documentation](https://melihbaha.github.io/mathot/) · [Türkçe belgeler](https://melihbaha.github.io/mathot/tr/) · [Script Playground](docs/PLAYGROUND.md) · [Oyun alanı](docs/OYUN_ALANI.md) · [Başlangıç](docs/BASLANGIC.md) · [İlk 2D oyununuz](docs/ILK_2D_OYUN.md)

## Studio and engine quality · 2.1 plan

[![Verified packages in the five development phases](docs/atlas/studio.svg)](docs/ROADMAP.md#current-focus)

[Linux development launcher](docs/GETTING_STARTED.md#linux-development-launcher) · [Roadmap](docs/ROADMAP.md) · [Yörünge Lab](https://github.com/bigsidechannel/yorunge-lab)

## Roadmap progress · 2.1 → 3.0+

[![Future goals covered by at least one delivered package, by engineering domain](docs/atlas/future.svg)](docs/atlas/HEDEFLER.md)

Each [roadmap goal](docs/GELECEK_HEDEFLERI.md) counts once, even across multiple [deliveries](docs/DALGA_KUYRUGU.md). Coverage measures delivery activity. Full acceptance requires separate evidence for every requirement.

[Goal-by-goal evidence](docs/atlas/HEDEFLER.md) · [Interactive atlas](docs/atlas/index.html) · [Update guide](docs/atlas/README.md)

<details>
<summary>2.0 acceptance criteria and development packages</summary>

[![Mathot 2.0 acceptance criteria](docs/atlas/progress.svg)](docs/atlas/kriterler.tsv)

</details>

## Build a 2D world

Use the [C23 world generation API](include/mathot/procgen2d.h) to generate
seeded caves, connected dungeons, tile patterns and spaced points. The
[SDK example](examples/consumer/main.c) shows the buffers for a small cave.

In Studio, drop an LDtk project, a Tiled JSON map or a TSX tileset onto a
scene. Search imported objects and their fields with `Ctrl+K` and `@`.
[Map import and live updates](apps/studio/README.md#import-an-ldtk-or-tiled-map)
explains how to keep changes linked and save a portable copy.

## Architecture Overview

| Directory | Purpose |
|---|---|
| `include/mathot/`, `src/` | 100% pure-C23 2D engine library (`math2`, `physics2`, `tilemap`, `particles2`, `graphics2`, `animation`, `audio`, `audio_dsp`, `ui`, `save`, `runtime2d`, `script_vm`, `renderer/vulkan` with pure-C23 allocator & GPU 2D lighting/SDF shaders) |
| `src/game_runtime/` | Single shared 2D game runtime (`mathot_studio_runtime`) linked by both editor play-mode and standalone player |
| `src/editor/` | Internal headless editor core (`mathot_editor_core`, headers isolated outside public SDK) |
| `apps/studio/` | Visual 2D editor UI (`mathot-editor`) built on top of `src/editor/` and `src/game_runtime/` |
| `apps/player/` | Standalone 2D game player (`mathot-player`) sharing `src/game_runtime/` |
| `assets/editor/` | Editor assets and [C23 gameplay SDK](docs/C23_SDK_VSCODE.md) with ABI v1 support, v2 state migration and Inspector fields |
| `showcase/` | [Star Courier](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/star_courier), [Sky Jumper](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/sky_jumper) and [Nova Swarm](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/nova_swarm) live in [Yörünge Lab](https://github.com/bigsidechannel/yorunge-lab) |
| `examples/` | Small focused C23 SDK examples (`version`, `log`, `sprites`, `arcade`, `consumer`) |
| `tests/` | Core C23 tests, Python tooling tests, and isolated studio tests (`tests/studio/`) |
| `tools/mathot_cli.py` | Unified English CLI (`check`, `studio`, `package`, `atlas`, `colab`, `task`) |

## Quick Start

```bash
# Core C23 library + CPU tests (no Vulkan/SDL required)
cmake --preset debug -DMATHOT_GRAPHICS=OFF -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON
cmake --build build-debug -j1
ctest --test-dir build-debug --output-on-failure

# Unified CLI
python3 tools/mathot_cli.py --help
python3 tools/mathot_cli.py check quality
python3 tools/mathot_cli.py studio --list
```

Studio and Player need SDL 3.4.0 or newer (CI and release builds use 3.4.22) and the Vulkan 1.3 SDK with `glslc`. On macOS there is no native Vulkan driver: install the LunarG Vulkan SDK, which provides MoltenVK and `glslc`. macOS CI currently builds and tests only the core library and SDK (`MATHOT_GRAPHICS=OFF`); the graphical Studio on macOS is not yet verified.

For SDL3 + Vulkan studio builds, WebAssembly (Itch.io) export, and Google Colab verification, see [`docs/GETTING_STARTED.md`](docs/GETTING_STARTED.md).

## License

The Mathot engine, Studio and Player are released under the [MIT License](LICENSE). Copyright (c) 2026 Melih Baha Uygun.

Third-party components keep their own licenses. Their notices are listed in [`third_party/README.md`](third_party/README.md) and in `LICENSES/` inside release packages. The MIT license above does not replace them.
