# Mathot Güncel Durum ve Devir (`2.0.0`)

1.x dönemine ait tüm ayrıntılı devir ve dalga kayıtları
[`docs/archive/SUMMARY_1X.md`](archive/SUMMARY_1X.md) içine arşivlenmiştir.

## Mevcut Sürüm ve Mimari (`2.0.0`)

- **%100 Saf C23 + Gerçek 2D Vulkan:** `vma.cpp` ve C++ derleyici bağımlılığı
  kaldırıldı; Vulkan bellek yönetimi saf C23 `src/renderer/vulkan/alloc.c` ile
  sağlanır. `shaders/sprite.vert` ve `sprite.frag` 128 baytlık push-constant
  ile GPU 2D çoklu nokta ışıklandırma, ortam ışığı ve SDF kenar yumuşatma
  (`mt_renderer_set_lighting2d`) destekler.
- **Tek Runtime Kuralı ve Temiz Public SDK:** `include/mathot/editor_*.h`
  başlıkları public SDK'dan sökülüp dahili `mathot_editor_core`
  (`src/editor/include/mathot/`) altına izole edildi; `physics2_ext.h` ->
  `physics2.h`, `graphics2_adv.h` -> `graphics2.h` olarak birleştirildi. Tüm
  ortak oyun/simülasyon runtime kaynakları `src/game_runtime/` altında
  toplanarak `apps/studio` ve `apps/player` tarafından paylaşılır.
- **3 Türde 2D Vitrin Oyunu:** `showcase/star_courier/` (top-down + WASM),
  `showcase/sky_jumper/` (2D platformer: CCD + tek yönlü platform + coyote/jump
  buffer) ve `showcase/nova_swarm/` (2D bullet-hell: spatial hash + steering +
  parçacık).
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

[#96 İlk kullanıcı, ses ve kumanda doğrulaması](https://github.com/bigsidechannel/mathot/issues/96)
için aynı `083c850` Studio paketinde altı gözlem bekleniyor.
[Hedef haritası](atlas/README.md) **111/117 (%94,9)**. Fiziksel Windows GPU
[15/15 geçti](WINDOWS_RC_TEST.md).

## Kullanıcıda Bekleyenler (`BLOCKED_HUMAN`)

- `12.09`, `12.10`, `13.10` · İlk kullanıcı kendi görsel ve sesiyle iki sahne kursun, ilk takıldığı adımı kaydetsin ve paketi başka bilgisayarda çalıştırsın.
- `08.07`, `08.08`, `09.07` · Windows hoparlörü, canlı çıkış değişimi ve fiziksel kumanda menüsü.
