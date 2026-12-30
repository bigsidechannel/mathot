# Mathot Güncel Durum ve Devir (`2.0.0`)

1.x dönemine ait tüm ayrıntılı devir ve dalga kayıtları
[`docs/archive/DURUM_1X.md`](archive/DURUM_1X.md) içine arşivlenmiştir.

## Mevcut Sürüm ve Mimari (`2.0.0`)

- **Saf 2D motor (`2.0.0`):** `math3`, `physics3`, `scene3`, `render3`,
  `gltf_mesh`, 3B Vulkan ağ yolu ve `cube3d` kaldırıldı; `audio_dsp` ve
  `spline` saf `MtVec2` ile sadeleştirildi.
- **Ürün dizinleri:** Stüdyo `apps/studio/`, oyuncu `apps/player/`, 39+
  stüdyo testi `tests/studio/` altına taşındı; `mathot_sdk2d.h` yalnızca
  `assets/editor/mathot_sdk2d.h` konumunda tek kaynak olarak tutuluyor.
- **Modüler stüdyo:** `studio.h`, `sim.c`, `gizmo.c`, `drawer.c`,
  `commands.c`, `input_events.c` ve `foundation_test.c` sorumluluklarına
  göre alt modüllere bölündü.
- **Birleşik CLI:** 36 mikro wrapper betiği kaldırılıp
  [`tools/mathot_cli.py`](../tools/mathot_cli.py) altında toplandı.
- **Hibrit dil:** Kök `README.md`, `CONTRIBUTING.md`,
  `docs/GETTING_STARTED.md`, CLI ve GitHub issue şablonları İngilizce; iç
  devir ve ders belgeleri Türkçe.

## Sıradaki iş

[#96 gerçek dış kullanıcı ve 2.0.0 doğrulaması](https://github.com/bigsidechannel/mathot/issues/96) — WebAssembly (Itch.io), macOS CI ve `showcase/` vitrin oyunu tamamlanıyor; canlı akış [dalga kuyruğunda](DALGA_KUYRUGU.md) izlenir.

## Kullanıcıda Bekleyenler (`BLOCKED_HUMAN`)

- `#96` gerçek dış kullanıcıyla iki sahneli oyun akışı gözlemi.
- Fiziksel Windows GPU / hoparlör ve fiziksel oyun kumandası doğrulaması.
