# mathot tasarımı

## Kararlar

- Motor ve oyun bağımsız Git depolarında tutulacak.
- C23 ve CMake ile önce statik kütüphane üretilecek. Linux için .a,
  Windows için MSVC ile .lib hedefleniyor. Bu karar bütün bağımlılıkların
  statik bağlanmasını gerektirmez.
- SDL3 pencere ve girdiyi yönetir. Çizim doğrudan Vulkan ve GLSL kullanır.
- Önce 2D geliştirilecek. Platform ve girdi kodu ilerideki 3D çizimden bağımsız kalmalı.
- Temel sistemleri kendimiz yazacağız. Yardımcı kütüphanelerde lisansı,
  Linux ve Windows desteğini ve derleme maliyetini değerlendireceğiz.
- Görsel editör ileride geliştirilecek. İlk sürümde sahneler kodla tanımlanacak.

## Önerilen dizinler

| Hedef dizin | İçerik |
|---|---|
| `engine/core/` | Motorun başlatılması, kapatılması ve ortak hata yönetimi |
| `engine/platform/` | SDL3 penceresi ve işletim sistemi olayları |
| `engine/input/` | Aygıt olaylarından üretilen girdi durumu |
| `engine/renderer/` | Vulkan kaynakları ve ilk aşamada 2D çizim |
| `engine/math/` | Oyunlar arasında paylaşılabilen matematik işlemleri |
| `engine/audio/` | Ses oynatma |
| `engine/resources/` | Varlık yükleme ve kaynak ömrü |
| `examples/` | Oyundan bağımsız motor örnekleri |
| `tests/`, `tools/`, `docs/` | Testler, geliştirme araçları ve belgeler |

## Açık kararlar

Girdi olaylarının biçimi, çizim komutlarının sahipliği ve oyunların hangi
motor sürümünü nasıl seçeceği henüz belirlenmedi. Motorun bir oyuna özel
atış, görev veya istatistik verilerini bilmemesi hedefleniyor.
