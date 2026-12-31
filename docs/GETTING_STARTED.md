# Getting Started with Mathot 2.0

> **Türkçe sürüm:** [Mathot 2.0 ile Başlangıç](BASLANGIC.md)

Mathot 2.0 is a pure-2D C23 game engine with a visual Studio (`mathot-editor`), standalone Player (`mathot-player`), starter project generator, and WebAssembly (Itch.io) export support.

> **New to Mathot?** Start with the step-by-step **[Your First 2D Game](FIRST_2D_GAME.md)** tutorial or the **[C23 SDK & VS Code Guide](C23_SDK_VSCODE.md)**.

## 1. Create a Starter Project (Fastest Path)

```bash
python3 tools/mathot_cli.py new --list
python3 tools/mathot_cli.py new platformer my-first-game --name "My First Game"
```

## 2. Prerequisites

- **Core CPU build:** C23 compiler (GCC 13+, Clang 18+, or MSVC 2022), CMake 3.25+, Ninja, Python 3.9+.
- **Studio & Vulkan build:** SDL 3.4.22 and Vulkan 1.3 SDK (`glslc`).
- **WebAssembly (Itch.io) build:** Emscripten SDK (`emcmake`, `emcc`).

## 2. Build Core Library & Run CPU Tests

```bash
cmake --preset debug -DMATHOT_GRAPHICS=OFF -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON
cmake --build build-debug -j1
ctest --test-dir build-debug -j1 --output-on-failure
```

## 3. Build Studio & Player (SDL3 + Vulkan 1.3)

```bash
cmake -S . -B build-gpu -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON
cmake --build build-gpu -j1

# Launch Studio
./build-gpu/mathot-editor

# Run a project with the standalone Player
./build-gpu/mathot-player --project /path/to/my-game
```

## 4. Unified CLI (`tools/mathot_cli.py`)

```bash
python3 tools/mathot_cli.py check docs
python3 tools/mathot_cli.py check quality
python3 tools/mathot_cli.py check licenses --repo
python3 tools/mathot_cli.py studio --list
python3 tools/mathot_cli.py studio keyboard build-gpu/mathot-editor
python3 tools/mathot_cli.py package apps build-gpu dist
python3 tools/mathot_cli.py package wasm --out dist/wasm
```

## 5. Cloud Verification via Google Colab

If you do not want to compile locally, run CPU profiles on Google Colab:

```bash
python3 tools/mathot_cli.py colab debug
```

See [`docs/COLAB.md`](COLAB.md) for setup details.
