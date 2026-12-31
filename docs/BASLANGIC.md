# Mathot 2.0 ile Başlangıç

Mathot 2.0, saf 2D bir C23 oyun motorudur. Görsel Studio (`mathot-editor`), bağımsız Player (`mathot-player`), başlangıç projesi üreticisi ve WebAssembly (Itch.io) dışa aktarımı içerir.

> **Mathot'a yeni misiniz?** Adım adım **[İlk 2D Oyununuz](ILK_2D_OYUN.md)** rehberiyle ya da **[C23 SDK ve VS Code Rehberi](C23_SDK_VSCODE.md)** ile başlayın. İngilizce sürüm: [Getting Started](GETTING_STARTED.md).

## 1. Başlangıç Projesi Oluşturun (En Hızlı Yol)

```bash
python3 tools/mathot_cli.py new --list
python3 tools/mathot_cli.py new platformer my-first-game --name "My First Game"
```

## 2. Gereksinimler

- **Çekirdek CPU derlemesi:** C23 derleyici (GCC 13+, Clang 18+ veya MSVC 2022), CMake 3.25+, Ninja, Python 3.9+.
- **Studio ve Vulkan derlemesi:** SDL 3.4.22 ve Vulkan 1.3 SDK (`glslc`).
- **WebAssembly (Itch.io) derlemesi:** Emscripten SDK (`emcmake`, `emcc`).

## 3. Çekirdek Kitaplığı Derleyin ve CPU Testlerini Çalıştırın

```bash
cmake --preset debug -DMATHOT_GRAPHICS=OFF -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON
cmake --build build-debug -j1
ctest --test-dir build-debug -j1 --output-on-failure
```

## 4. Studio ve Player Derleyin (SDL3 + Vulkan 1.3)

```bash
cmake -S . -B build-gpu -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON
cmake --build build-gpu -j1

# Studio'yu açın
./build-gpu/mathot-editor

# Projeyi bağımsız Player ile çalıştırın
./build-gpu/mathot-player --project /path/to/my-game
```

## 5. Birleşik CLI (`tools/mathot_cli.py`)

```bash
python3 tools/mathot_cli.py check docs
python3 tools/mathot_cli.py check quality
python3 tools/mathot_cli.py check licenses --repo
python3 tools/mathot_cli.py studio --list
python3 tools/mathot_cli.py studio keyboard build-gpu/mathot-editor
python3 tools/mathot_cli.py package apps build-gpu dist
python3 tools/mathot_cli.py package wasm --out dist/wasm
python3 tools/mathot_cli.py scene apply scenes/main.mtscene patch.json --dry-run
python3 tools/mathot_cli.py llms --check
```

## 6. Google Colab ile Bulutta Doğrulama

Yerelde derlemek istemezseniz CPU profillerini Google Colab'da çalıştırın:

```bash
python3 tools/mathot_cli.py colab debug
```

Kurulum ayrıntıları için [`docs/COLAB.md`](COLAB.md) belgesine bakın.
