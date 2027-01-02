---
name: mathot-colab
description: Ağır C23 derleme, ASan/UBSan/GCC Release, clang-tidy/format veya Vulkan/Xvfb/llvmpipe testlerini Google Colab üzerinde çalıştırırken kullan.
---

Ağır derleme ve sanitizer koşularını yerelde değil Google Colab üzerinde yap. Komut şablonları için [references/commands.md](references/commands.md) ve [docs/COLAB.md](../../../docs/COLAB.md) dosyalarına bak.

- **1. Push öncesi 0,1 sn yerel ön-kontrol (zorunlu):** Colab'a push etmeden önce yerelde **yalnızca değişen `.c`/`.h` dosyalarına** ağır build yapmadan `clang-format --dry-run --Werror` ve `clang -std=c23 -Wall -Wextra -Wpedantic -Werror -fsyntax-only` (gerekli `-I` bayraklarıyla) çalıştır. Böylece basit syntax, eksik başlık veya format hataları yüzünden boşa Colab turu harcama.
- **2. Tek sıcak High-RAM Colab oturumu (`mathot-work`) + `ccache` + `lld` + SDL3 önbelleği:** Her profil için `scripts/colab.sh` ile ayrı sıfır VM açma! `colab sessions` ile mevcut sıcak oturum (`mathot-work`) varsa onu yeniden kullan (`git fetch && git checkout <sha>` + artımlı `Ninja -j$(nproc)`). Yoksa tek bir `colab new -s mathot-work --high-mem` (yüksek vCPU/RAM CPU makinesi; `--high-mem` reddedilirse standart CPU'ya düş) açıp `ccache`, `lld`, `ninja-build`, `clang-18`, Xvfb/Openbox/Mesa Vulkan/VVL ve `SDL 3.4.22` (`/opt/sdl3`) ortamını **yalnızca 1 kez** kur; `/opt/sdl3`'ü `/tmp/sdl3-3.4.22-linux-x64.tar.zst` olarak arşivle.
- **3. Kademeli doğrulama matrisi + seçici `--target`:**
  - **Ara paketler / mini-gruplar:** Sıcak oturumda `-DCMAKE_C_COMPILER_LAUNCHER=ccache`, `-DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld"`, `-DMATHOT_BUILD_EXAMPLES=OFF` ile yalnızca etkilenen test hedefleri + `mathot_editor_app` + `mathot_player` derle (`--target`). Yüksek vCPU'da `debug` ve `asan` paralel koşulabilir; grafik/UI/renderer değiştiyse `build-gpu` (`VK_LAYER_KHRONOS_validation`, ilgili GPU/Studio CTest'leri) + değişen dosyalarda `clang-tidy-18` / `nm -u`.
  - **Faz kapanış paketleri veya tek-paketlik teslimler:** Tam 6 profil (`debug`, `asan`, `ubsan`, `release`, `gpu`, `gpu-asan`) + `MATHOT_BUILD_EXAMPLES=ON` + tam regresyon suite'i (`LP_NUM_THREADS=2`, Xvfb + Openbox + `llvmpipe`). Yalnızca gerçek GPU ölçümü istenen özel paketlerde (ör. `D16.7`) geçici `--gpu T4` kullanılabilir.
- **4. Zaman aşımı koruması:** Tek bir `colab exec` çağrısında 300 sn sessizlik sınırına takılmamak için uzun adımları ayrı kısa komutlara böl ve ilerleme çıktısı üret.
- **5. Oturum kapatma kuralı:** Brief'te `keep_colab_warm: true` belirtildiyse `mathot-work` oturumunu bir sonraki paket için açık bırak ve oturum adını raporda yaz. Aksi halde (faz kapanışı, son paket veya engel durumu) oturumu kapatıp `colab sessions == 0` doğrula.
- **6. Dürüst sınır:** Yazılım `llvmpipe` sonucunu fiziksel GPU gibi raporlama; giriş bağlantısı/onay kodunu asla sohbete veya depoya yazma.
