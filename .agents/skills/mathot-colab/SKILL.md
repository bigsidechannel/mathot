---
name: mathot-colab
description: Ağır C23 derleme, ASan/UBSan/GCC Release, clang-tidy/format veya Vulkan/Xvfb/llvmpipe testlerini Google Colab üzerinde çalıştırırken kullan.
---

Ağır derleme ve sanitizer koşularını yerelde değil yalnızca Google Colab üzerinde yap. Komut şablonları için [references/commands.md](references/commands.md) ve [docs/COLAB.md](../../../docs/COLAB.md) dosyalarına bak.

- **Ön kontrol:** `git status -sb` temiz ve `HEAD == origin/main` olmalı; `colab usage` bağlı olmalı. Giriş bağlantısı/onay kodunu asla sohbete veya depoya yazma.
- **CPU profilleri:** `debug`, `asan`, `ubsan`, `release` — çıkış kodu `0`, CTest hata `0`, `MATHOT_CPU_OK` işareti, `clang-format-18`, `clang-tidy-18` (0 uyarı) ve sıfır-heap hedeflerde `nm -u` (0 heap sembolü).
- **Grafik / Vulkan:** Yalnız UI/renderer/Player eşliği değiştiğinde derlemeyi `-j2` (standart Colab 2 vCPU / ~12.7 GB RAM için güvenli), testleri tek işçi (`ctest -j1`, `LP_NUM_THREADS=2`, Xvfb + Openbox + `llvmpipe`) ile koş. Yazılım `llvmpipe` sonucunu fiziksel GPU gibi raporlama.
- **Kapanış (zorunlu):** İş bitince `colab sessions` ile bu işin oturumunu kapat (`0` açık oturum bırak); yerelde yalnız `scripts/studio-dev.sh --update` ve `bash scripts/senkron-kontrol.sh` çalıştır.
