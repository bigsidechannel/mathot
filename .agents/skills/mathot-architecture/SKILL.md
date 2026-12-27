---
name: mathot-architecture
description: Mathot modüllerini ayırırken, CMake hedefi veya bağımlılık eklerken kullan.
---

Depo kökünden [rehberi](../../../docs/MIMARI.md) ve [ilgili kaynağı](../../../CMakeLists.txt) aç.

Önce çağıranları ve hedefleri bul. Motor src altında kalır. Player ile editörün aynı sonucu üretmesi gereken çizim ve simülasyon kodu mathot_studio_runtime içinde kalır. Panel, dışa aktarma veya test girişini bu hedefe ekleme.

Yeni bağımlılığın nedenini ve reddedilen alternatifi docs/kararlar altında kaydet. İki yürütülebiliri de derle. python3 scripts/kalite-kontrol.py ile sınırları denetle.
