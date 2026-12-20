# rng modülü

`rng` modülü, tüm platformlarda bit düzeyinde özdeş sonuç üreten PCG32
tabanlı deterministik rastgele sayı üreteci (`MtRng`) ve oyun sistemleri için
temel örnekleme yardımcılarını sağlar.

## Kapsam

- `mt_rng_seed` / `mt_rng_u32` / `mt_rng_unit` — PCG32 akış kurulumu, 32-bit
  tam sayı ve `[0, 1)` düzgün kayan nokta üretimi.
- `mt_rng_range_i32` / `mt_rng_range_f32` — Yansız tam sayı ve kayan nokta
  aralık örneklemesi.
- `mt_rng_weighted_index` — Ağırlıklı tablo seçimi (ganimet/olay olasılıkları).
- `mt_rng_shuffle_u32` — Yerinde deterministik Fisher-Yates karıştırma.

## Doğrulama

- Birim testleri [tests/rng.c](../../tests/rng.c) içinde `rng.rng` olarak
  koşar.
