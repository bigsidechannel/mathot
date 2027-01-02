# Mathot 2.0 ile Başlangıç

Mathot 2.0, saf 2D bir C23 oyun motorudur. Görsel Studio (`mathot-editor`), bağımsız Player (`mathot-player`), başlangıç projesi üreticisi ve WebAssembly (Itch.io) dışa aktarımı içerir.

> **Mathot'a yeni misiniz?** Adım adım **[İlk 2D Oyununuz](ILK_2D_OYUN.md)** rehberiyle ya da **[C23 SDK ve VS Code Rehberi](C23_SDK_VSCODE_TR.md)** ile başlayın. İngilizce sürüm: [Getting Started](GETTING_STARTED.md).

Bu komutlar geliştirme dalındaki kaynak kodu kullanır. Git kuruluysa aşağıdaki iki komutla depoyu alıp kök klasöre geçin. Zaten bir kopyanız varsa bu adımı atlayın.

```bash
git clone https://github.com/melihbaha/mathot.git
cd mathot
```

## 1. Başlangıç Projesi Oluşturun (En Hızlı Yol)

```bash
python3 tools/mathot_cli.py new --list
python3 tools/mathot_cli.py new platformer my-first-game --name "My First Game"
```

Bu adım `my-first-game` klasörünü oluşturur. [İlk 2D oyununuz](ILK_2D_OYUN.md) rehberine geçtiğinizde aynı klasörü kullanın.

## 2. Gereksinimler

- **Çekirdek CPU derlemesi:** C23 derleyici (GCC 13+, Clang 18+ veya Windows Clang), CMake 3.25+, Ninja, Python 3.9+.
- **Studio ve Vulkan derlemesi:** SDL 3.4.0 veya daha yenisi (CI 3.4.22 kullanır) ve `glslc` içeren Vulkan 1.3 SDK. macOS'ta MoltenVK ve `glslc` Vulkan SDK ile gelir. Grafikli macOS derlemesi CI'da henüz doğrulanmadı.
- **WebAssembly (Itch.io) derlemesi:** Emscripten SDK (`emcmake`, `emcc`).

## 3. Çekirdek Kitaplığı Derleyin ve CPU Testlerini Çalıştırın

```bash
cmake --preset debug -DMATHOT_GRAPHICS=OFF -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON
cmake --build build-debug -j1
ctest --test-dir build-debug -j1 --output-on-failure
```

## 4. Studio ve Player’ı derleyin

Aşağıdaki Linux komutları için SDL 3.4.0+ (doğrulanan sürüm 3.4.22) ve Vulkan 1.3 geliştirme dosyaları ile `glslc` gerekir. Yalnızca motorun çekirdeğini kullanıyorsanız bu adımı atlayın.

```bash
cmake -S . -B build-gpu -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON
cmake --build build-gpu -j1

# Studio'yu açın
./build-gpu/mathot-editor my-first-game/project.mtproj

# Projeyi bağımsız Player ile çalıştırın
./build-gpu/mathot-player --project my-first-game
```

## 5. Komut satırı araçları

Aşağıdaki örnekleri depo kökünde ayrı ayrı çalıştırabilirsiniz. `studio keyboard` için çalışan bir grafik ortamı gerekir. Web paketleme adımı [Star Courier](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/star_courier) örneğiyle Yörünge Lab'da durur.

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

## 6. Google Colab ile Bulutta Doğrulama

GitHub’daki `main` dalıyla eşleşen temiz bir kopyada aşağıdaki komutu çalıştırın.

```bash
python3 tools/mathot_cli.py colab debug
```

Kurulum ayrıntıları için [`docs/COLAB.md`](COLAB.md) belgesine bakın.
