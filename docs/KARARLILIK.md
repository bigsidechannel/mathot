# mathot 1.x kararlılık matrisi

Bu belge, [#37](https://github.com/bigsidechannel/mathot/issues/37)
kapsamında 1.0.0–1.9.0 dönemi için doğrulanan kurulum, geriye uyumluluk,
uzun süreli kararlılık (soak) ve gerçek oyun senaryolarını özetler.

## 1.x uzun süreli kararlılık (soak)

[tests/soak.c](../tests/soak.c) (`stability.soak`) tek bir kesintisiz
oturumda **10.000 kare** (~167 saniye oyun zamanı) boyunca tüm 1.x
modüllerini birlikte çalıştırır:

- `input` + oyun kumandası bağlama/ayırma döngüsü (her 500 karede) ve
  16.666 sabit 10 ms adım.
- `animation` (tek seferlik klip + 500+ yeniden başlatma ve döngüsel klip).
- `physics2` (16.666 sabit adımda çarpışma çözümü).
- `tilemap` (kayan kamera görünürlük kırpması).
- `particles2` (128 kapasiteli havuzda sürekli yayım, sabit `current_bytes == peak_bytes`, kapanışta `mt_particles2_live_bytes() == 0`).
- `ui` (devre dışı denetimli odak geçişi) ve `save` (her 2.500 karede diske
  yazma ve bütünlük doğrulamalı okuma).

## 1.x uyumluluk ve geçiş matrisi

`scripts/tuketici-kontrol.py --migration` her sürümde temiz kurulum
arşivini ayrı bir dizine açarak:

- `find_package(mathot 1.0 CONFIG REQUIRED)` kabulünü ve `0.9` reddini,
- `0.5.0`, `0.7.0`, `0.8.0`, `0.9.0`, `1.0.0`, `1.1.0`, `1.2.0`, `1.3.0`,
  `1.4.0`, `1.5.0`, `1.6.0`, `1.7.0`, `1.8.0` tüketici kaynaklarının kaynak
  değişikliği olmadan `1.9.0` ile derlenip çalıştığını doğrular.

## Gerçek oyun ve platform sınırları

- **Yörünge Lab** (`bigsidechannel/yorunge-lab`, `32db2ef`): Fedora 45
  üzerinde bağımsız prototip (`1/1` + offscreen llvmpipe `--smoke`) ve
  motorlu Release hedefi (`game`, `engine.controls`, `engine.version`,
  `engine.audio` `4/4`) doğrulandı.
- **Linux CI (Ubuntu 24.04):** GCC Debug/Release, Clang ASan, Clang UBSan,
  `clang-tidy-18`, `clang-format-18`, Doxygen ve ses kapalı dosya paketi.
- **Windows CI (Windows Server 2022):** Clang Debug/Release, SDL3 3.4.22
  ve bağımsız tüketici geçiş testleri.
- **Donanım ve sürücü sınırları:** Fiziksel GPU sonuçları (Fedora 45
  NVIDIA RTX 5070 Laptop, Windows x64 Intel Graphics `13/13` `#27`, AMD
  RADV X11/Wayland tanısı `#23`) [GRAFIK.md](GRAFIK.md) belgesinde
  kayıtlıdır. Bilinen açık çekirdek hatası yoktur.
