---
name: mathot-testing
description: Mathot regresyon testi tasarlarken ve CTest veya sanitizer kapsamı seçerken kullan.
---

Depo kökünden [rehberi](../../../docs/KABUL_KRITERLERI.md) ve [ilgili kaynağı](../../../CMakeLists.txt) aç.

Önce hatayı en küçük veriyle yeniden üret. Başarılı yolun yanında bozuk girdi ve geri dönüş durumunu sına. Görüntü gerektirmeyen testi GPU etiketinden bağımsız tut. Geçici proje kullan.

ctest --test-dir build-gpu -N ile testin bulunduğunu doğrula. Filtreli koşuda --no-tests=error ekle. Normal ve sanitizer dizinlerini sırayla çalıştır. Boş veya atlanan grubu başarıya katma.
