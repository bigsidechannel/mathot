# Göreve göre başlangıç

Önce [çalışma kuralları](../AGENTS.md) ve [güncel devir](DURUM.md).
Yalnız ilgili rehberleri aç. Otomatik keşif yoksa bağlantıdaki SKILL.md
metnini doğrudan oku. Kişisel kopyayla çakışırsa bu depodaki yolu kullan.
Her komutu depo kökünden çalıştır. Bir becerinin bulunması görev izni vermez.

- [mathot-architecture](../.agents/skills/mathot-architecture/SKILL.md) · Mathot modüllerini ayırırken, CMake hedefi veya bağımlılık eklerken kullan.
- [mathot-c23](../.agents/skills/mathot-c23/SKILL.md) · Mathot 2.x genel C23 API, başlık, ABI veya tüketici uyumluluğunu değiştirirken kullan.
- [mathot-vulkan](../.agents/skills/mathot-vulkan/SKILL.md) · Mathot Vulkan aygıtı, swapchain, sunum veya doku ömrünü değiştirirken kullan.
- [mathot-editor](../.agents/skills/mathot-editor/SKILL.md) · Mathot sahne ağacı, seçim, kayıt veya undo/redo davranışı değiştiğinde kullan.
- [mathot-ui-design](../.agents/skills/mathot-ui-design/SKILL.md) · Mathot Obsidian Dark panel, ikon, tipografi ve etkileşim tasarımı için kullan.
- [mathot-performance](../.agents/skills/mathot-performance/SKILL.md) · Mathot CPU, kare süresi veya sahne ölçeklenmesini ölçmek ve iyileştirmek için kullan.
- [mathot-memory](../.agents/skills/mathot-memory/SKILL.md) · Mathot bellek sahipliği, büyüyen diziler, geçmiş sayfaları ve sızıntı teşhisinde kullan.
- [mathot-testing](../.agents/skills/mathot-testing/SKILL.md) · Mathot regresyon testi tasarlarken ve CTest veya sanitizer kapsamı seçerken kullan.
- [mathot-review](../.agents/skills/mathot-review/SKILL.md) · Mathot değişikliklerinde salt okunur kod incelemesi ve risk sıralaması için kullan.
- [mathot-documentation](../.agents/skills/mathot-documentation/SKILL.md) · Mathot sürüm, mimari karar, devir ve teknik belge güncellemelerinde kullan.
- [mathot-conduct](../.agents/skills/mathot-conduct/SKILL.md) · Kullanıcının açıkça istediği çok ajanlı Mathot görevini koordine ederken kullan.
- [mathot-implement](../.agents/skills/mathot-implement/SKILL.md) · Sınırları belirli bir Mathot uygulama görevini üstlenen geliştirici veya işçi için kullan.
- [mathot-verify](../.agents/skills/mathot-verify/SKILL.md) · Mathot tesliminde uygulamayı kabul koşullarıyla karşılaştırıp kanıt toplarken kullan.
- [mathot-colab](../.agents/skills/mathot-colab/SKILL.md) · Ağır C23 derleme, ASan/UBSan/GCC Release, clang-tidy/format veya Vulkan/Xvfb/llvmpipe testlerini Google Colab üzerinde çalıştırırken kullan.
- [mathot-release](../.agents/skills/mathot-release/SKILL.md) · Mathot sürüm paketleme, lisans/bildirim denetimi ve dağıtım kontrolü sırasında kullan.

## Motor modülleri

Her bağlantı ilgili modülün yerel sözleşmesini açar.

- [accessibility](../src/accessibility/README.md)
- [ai_physics2](../src/ai_physics2/README.md)
- [animation](../src/animation/README.md)
- [audio](../src/audio/README.md)
- [audio_dsp](../src/audio_dsp/README.md)
- [behavior](../src/behavior/README.md)
- [core](../src/core/README.md)
- [debug](../src/debug/README.md)
- [editor](../src/editor/README.md)
- [events](../src/events/README.md)
- [filesystem](../src/filesystem/README.md)
- [graphics2_adv](../src/graphics2/README.md)
- [i18n](../src/i18n/README.md)
- [input](../src/input/README.md)
- [jobs](../src/jobs/README.md)
- [math](../src/math/README.md)
- [net](../src/net/README.md)
- [noise](../src/noise/README.md)
- [particles](../src/particles/README.md)
- [physics](../src/physics/README.md)
- [platform](../src/platform/README.md)
- [pool](../src/pool/README.md)
- [renderer](../src/renderer/README.md)
- [resources](../src/resources/README.md)
- [rng](../src/rng/README.md)
- [save](../src/save/README.md)
- [scene](../src/scene/README.md)
- [script](../src/script/README.md)
- [spatial](../src/spatial/README.md)
- [spline](../src/spline/README.md)
- [steering](../src/steering/README.md)
- [tilemap](../src/tilemap/README.md)
- [timers](../src/timers/README.md)
- [tween](../src/tween/README.md)
- [ui](../src/ui/README.md)
