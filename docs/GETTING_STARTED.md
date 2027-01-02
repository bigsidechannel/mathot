# Getting Started with Mathot 2.0

> **Türkçe sürüm:** [Mathot 2.0 ile Başlangıç](BASLANGIC.md)

Mathot 2.0 is a pure-2D C23 game engine with a visual Studio (`mathot-editor`), standalone Player (`mathot-player`), starter project generator, and WebAssembly (Itch.io) export support.

> **New to Mathot?** Start with the step-by-step **[Your First 2D Game](FIRST_2D_GAME.md)** tutorial or the **[C23 SDK & VS Code Guide](C23_SDK_VSCODE.md)**.

These examples use the development branch. With Git installed, get the source and enter the repository root. Skip this step if you already have a checkout.

```bash
git clone https://github.com/melihbaha/mathot.git
cd mathot
```

## 1. Create a Starter Project (Fastest Path)

```bash
python3 tools/mathot_cli.py new --list
python3 tools/mathot_cli.py new platformer my-first-game --name "My First Game"
```

Use the same `my-first-game` folder in [Your first 2D game](FIRST_2D_GAME.md).

## 2. Prerequisites

- **Core CPU build:** C23 compiler (GCC 13+, Clang 18+, or Windows Clang), CMake 3.25+, Ninja, Python 3.9+.
- **Studio & Vulkan build:** SDL 3.4.0 or newer (CI uses 3.4.22) and Vulkan 1.3 SDK with `glslc`. On macOS the Vulkan SDK supplies MoltenVK and `glslc`; graphical macOS builds are not yet verified in CI.
- **WebAssembly (Itch.io) build:** Emscripten SDK (`emcmake`, `emcc`).

## 3. Build Core Library & Run CPU Tests

```bash
cmake --preset debug -DMATHOT_GRAPHICS=OFF -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON
cmake --build build-debug -j1
ctest --test-dir build-debug -j1 --output-on-failure
```

## 4. Build Studio & Player (SDL3 + Vulkan 1.3)

```bash
cmake -S . -B build-gpu -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON
cmake --build build-gpu -j1

# Launch Studio
./build-gpu/mathot-editor my-first-game/project.mtproj

# Run a project with the standalone Player
./build-gpu/mathot-player --project my-first-game
```

### Linux development launcher

In a local Git checkout with the Studio prerequisites, Bash and `flock`, run
`./scripts/studio-dev.sh` to build and open Studio. This also works on Fedora
Workstation. The Hub creates new template projects under
`~/Projects/MathotGames/`. Keep your own projects outside the build directory.

- Run `./scripts/studio-dev.sh --update` after each feature commit to refresh
  Studio, Player and editor data together. A normal launch checks local HEAD
  and attempts the same update on demand. The launcher never pulls from GitHub.
- Run `./scripts/studio-dev.sh --status` to compare the checkout and active
  build. The stable executable is `build-studio-dev/current/mathot-editor`.
  Use the launcher for automatic updates. Restart Studio to pick up a new build.
- Run `./scripts/studio-dev.sh --project /absolute/path/to/game` to open an
  existing project. The launcher forwards Studio arguments.
- Pending tracked edits block a refresh. If the build or foundation check fails,
  the launcher reports the error and opens the previous build when available.
  Automatic updates log to `build-studio-dev/update.log`. Each successful build
  keeps its own `run.*` directory for sessions already using it.

## 5. Unified CLI (`tools/mathot_cli.py`)

Run these examples separately from the repository root. The keyboard suite needs a graphical session. Web packaging of [Star Courier](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/star_courier) now lives in Yörünge Lab.

```bash
python3 tools/mathot_cli.py check docs
python3 tools/mathot_cli.py check quality
python3 tools/mathot_cli.py check licenses --repo
python3 tools/mathot_cli.py studio --list
python3 tools/mathot_cli.py studio keyboard build-gpu/mathot-editor
python3 tools/mathot_cli.py package apps build-gpu dist
python3 tools/mathot_cli.py package wasm --build-dir build-wasm/showcase/star_courier --app star_courier --out dist/wasm
python3 tools/mathot_cli.py llms --check
```

## 6. Cloud Verification via Google Colab

Use a clean checkout matching the remote main branch to run a CPU profile on Google Colab.

```bash
python3 tools/mathot_cli.py colab debug
```

See [`docs/COLAB.md`](en/COLAB.md) for setup details.
