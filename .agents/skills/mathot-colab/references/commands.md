# Mathot Colab Hızlı Komut Referansı (High-RAM Sıcak Oturum + `lld` + `ccache`)

## 0. Yerel 0,1 Saniyelik Ön-Kontrol (Push Öncesi — Ağır Build Yok)
Yalnızca değişen C23 dosyalarını kontrol et:
```bash
clang-format --dry-run --Werror <degisen_dosyalar>
clang -std=c23 -Wall -Wextra -Wpedantic -Werror -fsyntax-only \
  -Iinclude -Isrc -Isrc/editor/include -Isrc/renderer -Isrc/game_runtime <degisen_c_dosyalari>
```

## 1. Tek Sıcak High-RAM Oturum (`mathot-work`) Kurulumu / Yeniden Kullanımı
Önce mevcut oturumu kontrol et (`colab sessions`). Yoksa aç:
```bash
colab new -s mathot-work --high-mem || colab new -s mathot-work
```
- **Zaman aşımı kuralı:** `colab exec` varsayılan `--timeout` değeri 30 saniyedir; derleme/test çağrılarında mutlaka `colab exec -s mathot-work --timeout 300 -f <betik.py>` kullan.
İlk kurulum (oturum başına **yalnızca 1 kez**):
- `apt-get` ile `ccache`, `lld`, `ninja-build`, `clang-18`, `clang-tidy-18`, `clang-format-18`, `libclang-rt-18-dev`, Xvfb/Openbox/Mesa Vulkan/VVL/`glslc` kur.
- `SDL 3.4.22` kaynağını `-j$(nproc)` ile 1 kez derleyip `/opt/sdl3` altına kur ve `/tmp/sdl3-3.4.22-linux-x64.tar.zst` olarak arşivle.
- Repoyu `/content/mathot` içine klonla.

Sonraki her pakette (**saniyeler içinde güncelleme**):
```bash
cd /content/mathot && git fetch origin main && git checkout <TAM_SHA>
```

## 2. Artımlı CPU & Sanitizer Derlemesi (`ccache` + `lld` + `-j$(nproc)`)
İlk configure (oturumda 1 kez — `lld` + `ccache` etkin):
```bash
N=$(nproc)
cmake --preset debug -B build-debug \
  -DCMAKE_C_COMPILER=clang-18 -DCMAKE_C_COMPILER_LAUNCHER=ccache \
  -DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld" -DCMAKE_SHARED_LINKER_FLAGS="-fuse-ld=lld" \
  -DMATHOT_BUILD_EXAMPLES=OFF
cmake --preset asan -B build-asan \
  -DCMAKE_C_COMPILER=clang-18 -DCMAKE_C_COMPILER_LAUNCHER=ccache \
  -DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld" -DCMAKE_SHARED_LINKER_FLAGS="-fuse-ld=lld" \
  -DMATHOT_BUILD_EXAMPLES=OFF
```
Ara paketlerde yalnızca etkilenen hedefleri derle ve koş (yüksek vCPU'da `debug` ve `asan` paralel çalıştırılabilir):
```bash
cmake --build build-debug -j"$N" --target <etkilenen_hedefler>
ctest --test-dir build-debug -j"$N" -R '<test_regex>' --no-tests=error --output-on-failure

cmake --build build-asan -j"$N" --target <etkilenen_hedefler>
ctest --test-dir build-asan -j"$N" -R '<test_regex>' --no-tests=error --output-on-failure
```
*(Faz kapanışında `-DMATHOT_BUILD_EXAMPLES=ON` ile tüm 6 profil: `debug`, `asan`, `ubsan`, `release`, `gpu`, `gpu-asan` tam suite koşulur.)*

## 3. Artımlı Grafik / Vulkan (Xvfb + Openbox + llvmpipe)
```bash
export SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy LP_NUM_THREADS=2
cmake --build build-gpu -j"$(nproc)" --target mathot_editor_app mathot_player <etkilenen_gpu_testleri>
xvfb-run -a -s "-screen 0 1440x900x24" bash -c '
  openbox >/tmp/mathot-wm.log 2>&1 &
  wm=$!
  trap "kill $wm || true" EXIT
  ctest --test-dir build-gpu -j1 -R "<gpu_test_regex>" --no-tests=error --output-on-failure
'
```
- ASan/LSan grafik geçişinde `LSAN_OPTIONS=suppressions=$PWD/cmake/lsan.supp` ekle.

## 4. Oturum Kapatma (Faz Sonu / Tek Paket Sonu)
```bash
colab sessions
colab stop -s mathot-work   # hedef: 0 açık oturum
```
