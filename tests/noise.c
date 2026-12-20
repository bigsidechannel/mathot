#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

int main(void) {
  /* Deterministik deger gurultusu ve [0..1] araligi */
  const MtNoise2Spec s1 = {.seed = 42U, .pos = {3.25F, -1.75F}};
  const float a = mt_noise_value2(s1);
  const float b = mt_noise_value2(s1);
  if (!(a >= 0.0F && a <= 1.0F && fabsf(a - b) < 1e-6F)) {
    fputs("noise: determinizm veya aralik hatasi\n", stderr);
    return 1;
  }

  /* fBm dogrulamasi */
  const MtFbm2Spec f1 = {
      .seed = 7U,
      .pos = {1.5F, 2.5F},
      .octaves = 4U,
      .lacunarity = 2.0F,
      .gain = 0.5F,
  };
  const float fv = mt_noise_fbm2(f1);
  if (!(fv >= 0.0F && fv <= 1.0F)) {
    fputs("noise: fbm aralik hatasi\n", stderr);
    return 2;
  }
  if (mt_noise_fbm2((MtFbm2Spec){0U, {0.0F, 0.0F}, 0U, 2.0F, 0.5F}) != 0.0F) {
    return 3;
  }

  /* Dama tahtasi RGBA8 dokusu */
  uint8_t buf[16U * 16U * 4U] = {0};
  const MtProcTexDesc desc = {
      .width = 16U,
      .height = 16U,
      .rgba_out = buf,
      .rgba_size = sizeof(buf),
  };
  const MtCheckerSpec chk = {
      .cell_size = 4U,
      .color_a = {10U, 20U, 30U, 255U},
      .color_b = {200U, 210U, 220U, 255U},
  };
  if (mt_proc_tex_checker(desc, chk) != MT_SUCCESS) {
    return 4;
  }
  /* (0,0) -> color_a, (4,0) -> color_b, (4,4) -> color_a */
  if (buf[0] != 10U || buf[(4U * 4U) + 0U] != 200U ||
      buf[(((4U * 16U) + 4U) * 4U) + 0U] != 10U) {
    fputs("noise: checker desen hatasi\n", stderr);
    return 5;
  }

  /* Prosedurel fBm dokusu */
  const MtNoiseTexSpec nspec = {
      .seed = 99U,
      .scale = 4.0F,
      .octaves = 3U,
      .low = {20U, 30U, 40U, 255U},
      .high = {220U, 230U, 240U, 255U},
  };
  if (mt_proc_tex_noise(desc, nspec) != MT_SUCCESS) {
    return 6;
  }
  for (size_t i = 0U; i < ((size_t)16U * 16U); ++i) {
    if (buf[(i * 4U) + 0U] < 20U || buf[(i * 4U) + 0U] > 220U ||
        buf[(i * 4U) + 3U] != 255U) {
      fputs("noise: fbm doku piksel araligi hatasi\n", stderr);
      return 7;
    }
  }

  /* Yetersiz tampon reddi */
  const MtProcTexDesc small_desc = {
      .width = 16U,
      .height = 16U,
      .rgba_out = buf,
      .rgba_size = 32U,
  };
  if (mt_proc_tex_checker(small_desc, chk) != MT_ERROR_INVALID_ARGUMENT) {
    return 8;
  }
  return 0;
}
