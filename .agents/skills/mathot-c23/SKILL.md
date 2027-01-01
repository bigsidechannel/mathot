---
name: mathot-c23
description: Mathot 2.x genel C23 API, başlık, ABI veya tüketici uyumluluğunu değiştirirken kullan.
---

Depo kökünden [rehberi](../../../docs/SURUMLER.md) ve ilgili başlığı (`include/mathot/*.h` veya `src/editor/include/mathot/*.h`) aç.

- Önce ilgili başlığı ve mevcut tüketicileri (`examples/consumer`, `tests/`) karşılaştır. Eski çağrıları, sahipliği, enum sayısal değerlerini ve açık yapı yerleşimini koru; yeni enum değerlerini sona ekle.
- Uygulama ayrıntılarını özel başlığa taşı.
- Tüm yeni public API adları, `include/mathot/*.h` yorumları ve Doxygen blokları **%100 İngilizce** olmalı (Türkçe yorum ekleme).
- Biçimlendirme ve adlandırmada repo `.clang-format` (2 boşluk girinti), `MtPascalCase` tür adları, `snake_case` işlev/alan adları ve `-std=c23 -Wall -Wextra -Wpedantic -Werror` sıfır uyarı kuralını izle.
- Public başlık değiştiyse `docs/sdk-manifest.json` ve `examples/consumer` uyumluluğunu aynı teslimde doğrula.

Tam Git geçmişi ve Debug yapılandırılmış derleme diziniyle (Google Colab üzerinde) eski tüketicileri doğrula:

```bash
CMAKE_BUILD_PARALLEL_LEVEL=1 CTEST_PARALLEL_LEVEL=1 python3 scripts/tuketici-kontrol.py build-gpu --cc cc --config Debug --migration
```

Sürümleri [betik](../../../scripts/tuketici-kontrol.py) seçer. Geçen Migration satırlarını say. Sonucu tek başına ikili uyumluluk kanıtı sayma.
