---
name: mathot-implement
description: Sınırları belirli bir Mathot uygulama görevini üstlenen geliştirici veya işçi için kullan.
---

Depo kökünden [rehberi](../../../AGENTS.md) ve [ilgili kaynağı](../../../docs/KABUL_KRITERLERI.md) aç.

İzinli dosyaları ve önceden var olan farkları ayır. Önce mevcut işlevi ve çağıranları bul. Görevin ilgili uzmanlık rehberini aç. Kapsam dışına çıkma ve alt işçi çağırma. Engeli ve etkisini görevi verene bildir.

- **Güncel API doğrulaması (Context7):** `SDL 3.4.22`, `Vulkan`, `CMake` veya harici kütüphane API'si yazmadan önce ezbere güvenme; `context7` MCP (`resolve-library-id` → `query-docs`) ile güncel imza, bayrak ve yaşam döngüsü kurallarını doğrula.

Değişiklik, dosya, çalıştırılan test ve açık riski bildir. İşçi olarak commit veya push yapma.
