---
name: mathot-c23
description: Mathot 1.x genel C23 API, başlık veya tüketici uyumluluğunu değiştirirken kullan.
---

Depo kökünden [rehberi](../../../docs/SURUMLER.md) ve [ilgili kaynağı](../../../src/editor/include/mathot/editor_scene.h) aç.

Önce ilgili başlığı ve mevcut tüketiciyi karşılaştır. Eski çağrıları, sahipliği, enum değerlerini ve açık yapı yerleşimini koru. Uygulama ayrıntılarını özel başlığa taşı. Yeni API için İngilizce ad ve Türkçe Doxygen kullan.

Tam Git geçmişi ve Debug yapılandırılmış build-gpu diziniyle eski tüketicileri doğrula.

```bash
CMAKE_BUILD_PARALLEL_LEVEL=1 CTEST_PARALLEL_LEVEL=1 python3 scripts/tuketici-kontrol.py build-gpu --cc cc --config Debug --migration
```

Sürümleri [betik](../../../scripts/tuketici-kontrol.py) seçer. Geçen Migration satırlarını say. Sonucu tek başına ikili uyumluluk kanıtı sayma.
