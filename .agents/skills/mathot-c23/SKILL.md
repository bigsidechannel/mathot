---
name: mathot-c23
description: Mathot 1.x genel C23 API, başlık veya tüketici uyumluluğunu değiştirirken kullan.
---

Depo kökünden [rehberi](../../../docs/SURUMLER.md) ve [ilgili kaynağı](../../../include/mathot/editor_scene.h) aç.

Önce ilgili başlığı ve mevcut tüketiciyi karşılaştır. Eski çağrıları, sahipliği, enum değerlerini ve açık yapı yerleşimini koru. Uygulama ayrıntılarını özel başlığa taşı. Yeni API için İngilizce ad ve Türkçe Doxygen kullan.

Debug yapılandırmasında CMAKE_BUILD_PARALLEL_LEVEL=1 CTEST_PARALLEL_LEVEL=1 python3 scripts/tuketici-kontrol.py build-gpu --cc cc --config Debug --migration 40 ile eski tüketicileri doğrula. Sonucu tek başına ikili uyumluluk kanıtı sayma.
