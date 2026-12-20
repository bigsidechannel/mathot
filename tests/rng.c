#include <mathot/mathot.h>
#include <stdio.h>

int main(void) {
  /* Ayni tohumla bit duzeyinde ozdes dizi */
  MtRng a = {0};
  MtRng b = {0};
  mt_rng_seed(&a, (MtRngSeed){12345ULL, 67ULL});
  mt_rng_seed(&b, (MtRngSeed){12345ULL, 67ULL});
  for (int i = 0; i < 64; ++i) {
    if (mt_rng_u32(&a) != mt_rng_u32(&b)) {
      fputs("rng: determinizm bozuldu\n", stderr);
      return 1;
    }
  }

  /* Aralik ve birim ornekleme sinirlari */
  for (int i = 0; i < 128; ++i) {
    const float u = mt_rng_unit(&a);
    const int32_t k = mt_rng_range_i32(&a, (MtRangeI32){-5, 5});
    const float f = mt_rng_range_f32(&a, (MtRangeF32){2.0F, 4.0F});
    if (!(u >= 0.0F && u < 1.0F && k >= -5 && k <= 5 && f >= 2.0F &&
          f <= 4.0F)) {
      fputs("rng: aralik disi deger\n", stderr);
      return 2;
    }
  }

  /* Agirlikli secim: 0 agirlikli oge asla secilmemeli */
  const float weights[3] = {0.0F, 10.0F, 0.0F};
  size_t picked = 0U;
  for (int i = 0; i < 32; ++i) {
    if (mt_rng_weighted_index(&a, (MtWeightedTable){weights, 3U}, &picked) !=
            MT_SUCCESS ||
        picked != 1U) {
      fputs("rng: agirlikli secim hatasi\n", stderr);
      return 3;
    }
  }
  const float bad_weights[2] = {-1.0F, 2.0F};
  if (mt_rng_weighted_index(&a, (MtWeightedTable){bad_weights, 2U}, &picked) !=
      MT_ERROR_INVALID_ARGUMENT) {
    return 4;
  }

  /* Fisher-Yates karistirma: tum elemanlar korunmali */
  uint32_t deck[8] = {0U, 1U, 2U, 3U, 4U, 5U, 6U, 7U};
  if (mt_rng_shuffle_u32(&a, (MtShuffleSlice){deck, 8U}) != MT_SUCCESS) {
    return 5;
  }
  uint32_t mask = 0U;
  for (size_t i = 0U; i < 8U; ++i) {
    if (deck[i] >= 8U) {
      return 6;
    }
    mask |= (1U << deck[i]);
  }
  if (mask != 0xFFU) {
    fputs("rng: karistirma eleman kaybi\n", stderr);
    return 7;
  }
  return 0;
}
