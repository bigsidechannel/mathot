# spatial modülü

`spatial` modülü, 2D fizik ve oyun dünyalarında geniş fazlı (broad-phase)
komşuluk ve alan sorguları için sabit kapasiteli, dinamik bellek ayırmayan
bir uzamsal hash ızgarası (`MtSpatialGrid2`) sunar.

## Kapsam

- `mt_spatial2_init` / `mt_spatial2_clear` — Hücre boyutuyla ızgara kurulumu
  ve kare başında hızlı sıfırlama.
- `mt_spatial2_insert` — AABB sınırına göre öğeyi kapsadığı tüm hücrelere
  deterministik olarak yerleştirir.
- `mt_spatial2_query` — Verilen AABB alanıyla kesişen benzersiz öğe
  kimliklerini döndürür; çoklu hücreye yayılan öğeler tekilleştirilir.

## Doğrulama

- Birim testleri [tests/spatial2.c](../../tests/spatial2.c) içinde
  `spatial.spatial2` olarak koşar.
