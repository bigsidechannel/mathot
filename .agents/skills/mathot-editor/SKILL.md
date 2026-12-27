---
name: mathot-editor
description: Mathot sahne ağacı, seçim, kayıt veya undo/redo davranışı değiştiğinde kullan.
---

Depo kökünden [rehberi](../../../examples/studio/README.md) ve [ilgili kaynağı](../../../src/editor/scene.c) aç.

Kalıcı düğüm kimliğini sıralama sonrası değişen dizinden ayır. Komutu commands.c, girişi input_events.c ve kayıt işlemini persistence.c üzerinden izle. Önizlemeyi durdurduğunda düzenleme verisini karşılaştır.

Yeni süreçte yeniden aç, geri alıp yeni bir dal oluştur ve eski yinelemenin kapanmasını sına. Derin ağaç için editor.studio_scale çalıştır. Z sırası etkilenirse kabul listesindeki oyuncu piksel testini ekle.
