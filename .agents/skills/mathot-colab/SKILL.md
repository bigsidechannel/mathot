---
name: mathot-colab
description: Ağır C23 derleme, ASan/UBSan/GCC Release, clang-tidy/format veya Vulkan/Xvfb/llvmpipe testlerini Google Colab üzerinde çalıştırırken kullan.
---

Depo kökünden [Colab rehberini](../../../docs/COLAB.md) referans al. Ağır derleme ve sanitizer koşularını yerelde değil yalnızca Google Colab üzerinde yap.

## 1. Başlangıç Kontrolü
- `git status -sb` ile ağacın temiz olduğunu ve `HEAD`'in `origin/main` ile eşleştiğini doğrula (Colab çalıştırıcısı açık depodan tam commit kimliğini çeker).
- `colab usage` ile bağlantıyı kontrol et; uyarı dönüyorsa bağlı sayma. Giriş bağlantısı veya onay kodunu asla sohbete/günlüğe kopyalama.

## 2. CPU Profilleri (Başsız Çekirdek & Sanitizer)
Tek profil seçip çalıştır (`debug`, `release`, `asan`, `ubsan`):

```bash
bash scripts/colab.sh debug
bash scripts/colab.sh asan
bash scripts/colab.sh ubsan
bash scripts/colab.sh release
```

- Başarı ölçütü: çıkış kodu `0`, CTest hata sayısı `0` ve `MATHOT_CPU_OK <commit> <profil>`.
- Değişen C23 dosyalarında `clang-format-18 --dry-run --Werror`, `clang-tidy-18` (0 uyarı) ve sıfır-heap hedeflerinde `nm -u <obj>` (0 `malloc`/`calloc`/`realloc`/`free`) kanıtı topla.

## 3. Grafik / Vulkan (Xvfb + Openbox + llvmpipe)
Yalnız grafik, Studio UI, renderer veya Player eşliği değiştiğinde çalıştır. Tek işçi (`-j1`) ve `LP_NUM_THREADS=2` kullan:

```bash
export SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy LP_NUM_THREADS=2
cmake --build build-night-normal -j1
xvfb-run -a -s "-screen 0 1440x900x24" bash -c '
  openbox >/tmp/mathot-wm.log 2>&1 &
  wm=$!
  trap "kill $wm || true" EXIT
  ctest --test-dir build-night-normal -j1 --no-tests=error --output-on-failure
'
```

- ASan/LSan grafik geçişinde `LSAN_OPTIONS=suppressions=$PWD/cmake/lsan.supp` ekle.
- Yazılım `llvmpipe` sonucunu asla fiziksel GPU kanıtı gibi raporlama; sınanmayan sınırı açıkça yaz.

## 4. Kapanış ve Yerel Senkron (Zorunlu)
- İş bitince `colab sessions` ile kontrol et ve bu iş için açılan oturumu kapat (`colab stop -s <oturum>`), sonuçta `0` açık oturum bırak.
- Yerelde yalnızca `scripts/studio-dev.sh --update` / `--status` ve `bash scripts/senkron-kontrol.sh` ile eşitle.
